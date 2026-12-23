#include "MsfMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInterface.h"
#include "StaticMeshResources.h"

int32 FMsfMesh::AddC(const FVector& P, const FVector& N, const FLinearColor& C)
{
	const FVector NN = Xf.TransformVectorNoScale(N).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	return V.Add({ FVector3f(Xf.TransformPosition(P)), FVector3f(NN), C, FVector2f(Wind, Glow), FVector2f(Kind, 0) });
}

void FMsfMesh::Push(int32 A, int32 B, int32 C, const FVector& Out)
{
	const FVector3f G = FVector3f::CrossProduct(V[C].P - V[A].P, V[B].P - V[A].P);
	if ((G | FVector3f(Xf.TransformVectorNoScale(Out))) < 0) Swap(B, C);
	T.Add(A); T.Add(B); T.Add(C);
}

void FMsfMesh::Face(const FVector& A, const FVector& B, const FVector& C, const FVector& Out)
{
	FVector N = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
	if (N.IsNearlyZero()) return;
	if ((N | Out) < 0) N = -N;
	const int32 I = Add(A, N), J = Add(B, N), K = Add(C, N);
	Push(I, J, K, N);
}

void FMsfMesh::Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out)
{
	FVector N = FVector::CrossProduct(C - A, B - D).GetSafeNormal();
	if (N.IsNearlyZero()) return;
	if ((N | Out) < 0) N = -N;
	const int32 I = Add(A, N), J = Add(B, N), K = Add(C, N), L = Add(D, N);
	Push(I, J, K, N);
	Push(I, K, L, N);
}

void FMsfMesh::Box(const FVector& C, const FVector& S)
{
	const FVector H = S * 0.5;
	for (int32 Ax = 0; Ax < 3; ++Ax)
		for (int32 Sg = -1; Sg <= 1; Sg += 2)
		{
			FVector N(0), U(0), W(0);
			N[Ax] = Sg; U[(Ax + 1) % 3] = 1; W[(Ax + 2) % 3] = 1;
			const FVector P = C + N * H;
			Quad(P - U * H - W * H, P + U * H - W * H, P + U * H + W * H, P - U * H + W * H, N);
		}
}

void FMsfMesh::Beam(const FVector& A, const FVector& B, double W, double H, const FVector& Up)
{
	const FVector D = (B - A).GetSafeNormal();
	FVector S = FVector::CrossProduct(FMath::Abs(D | Up) > 0.98 ? FVector::ForwardVector : Up, D).GetSafeNormal();
	const FVector Z = FVector::CrossProduct(D, S);
	S *= W * 0.5;
	const FVector T2 = Z * H * 0.5;
	const FVector Q[4] = { -S - T2, S - T2, S + T2, -S + T2 };
	for (int32 I = 0; I < 4; ++I) Quad(A + Q[I], A + Q[(I + 1) % 4], B + Q[(I + 1) % 4], B + Q[I], Q[I] + Q[(I + 1) % 4]);
	Quad(A + Q[0], A + Q[1], A + Q[2], A + Q[3], -D);
	Quad(B + Q[0], B + Q[1], B + Q[2], B + Q[3], D);
}

namespace
{
	struct FIco { TArray<FVector> P; TArray<FIntVector> F; };

	const FIco& Ico(int32 Sub)
	{
		static TMap<int32, FIco> Cache;
		if (const FIco* Found = Cache.Find(Sub)) return *Found;
		FIco R;
		if (Sub == 0)
		{
			const double G = (1 + FMath::Sqrt(5.0)) / 2;
			R.P = { {-1,G,0},{1,G,0},{-1,-G,0},{1,-G,0},{0,-1,G},{0,1,G},{0,-1,-G},{0,1,-G},{G,0,-1},{G,0,1},{-G,0,-1},{-G,0,1} };
			for (FVector& P : R.P) P.Normalize();
			R.F = { {0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1} };
		}
		else
		{
			R.P = Ico(Sub - 1).P;
			const TArray<FIntVector> Old = Ico(Sub - 1).F;
			TMap<TPair<int32, int32>, int32> Mid;
			auto M = [&](int32 A, int32 B)
			{
				const TPair<int32, int32> Key(FMath::Min(A, B), FMath::Max(A, B));
				if (const int32* I = Mid.Find(Key)) return *I;
				return Mid.Add(Key, R.P.Add((R.P[A] + R.P[B]).GetSafeNormal()));
			};
			for (const FIntVector& F : Old)
			{
				const int32 A = M(F.X, F.Y), B = M(F.Y, F.Z), C = M(F.Z, F.X);
				R.F.Append({ {F.X, A, C}, {F.Y, B, A}, {F.Z, C, B}, {A, B, C} });
			}
		}
		return Cache.Add(Sub, MoveTemp(R));
	}

	// Lettres au trait, sur une grille de 4 x 6.
	const TCHAR* Glyph(TCHAR C)
	{
		switch (C)
		{
		case 'A': return TEXT("0026 2640 1232"); case 'B': return TEXT("0006 0636 3633 0343 4340 4000"); case 'C': return TEXT("4606 0600 0040");
		case 'D': return TEXT("0006 0636 3645 4541 4130 3000"); case 'E': return TEXT("4606 0600 0040 0333"); case 'F': return TEXT("4606 0600 0333");
		case 'G': return TEXT("4606 0600 0040 4043 4323"); case 'H': return TEXT("0006 4046 0343"); case 'I': return TEXT("0006");
		case 'J': return TEXT("4640 4000 0002"); case 'L': return TEXT("0600 0040"); case 'M': return TEXT("0006 0622 2246 4640");
		case 'N': return TEXT("0006 0640 4046"); case 'O': case '0': return TEXT("0006 0646 4640 4000"); case 'P': return TEXT("0006 0646 4643 4303");
		case 'R': return TEXT("0006 0646 4643 4303 2340"); case 'S': case '5': return TEXT("4606 0603 0343 4340 4000"); case 'T': return TEXT("0646 2620");
		case 'U': return TEXT("0600 0040 4046"); case 'V': return TEXT("0620 2046"); case 'X': return TEXT("0046 0640");
		case 'K': return TEXT("0006 0346 0340"); case 'Q': return TEXT("0006 0646 4640 4000 2240"); case 'W': return TEXT("0610 1024 2430 3046");
		case 'Y': return TEXT("0623 4623 2320"); case 'Z': return TEXT("0646 4600 0040"); case '\'': return TEXT("0604");
		case 0x00C9: case 0x00E9: return TEXT("4606 0600 0040 0333 2738"); case 0x00C8: case 0x00E8: return TEXT("4606 0600 0040 0333 3728");
		case 0x00CA: case 0x00EA: return TEXT("4606 0600 0040 0333 1728 2837");
		case '1': return TEXT("0006"); case '2': return TEXT("0646 4643 4303 0300 0040"); case '3': return TEXT("0646 4640 4000 0343");
		case '4': return TEXT("0603 0343 4640"); case '6': return TEXT("4606 0600 0040 4043 4303"); case '7': return TEXT("0646 4610");
		case '8': return TEXT("0006 0646 4640 4000 0343"); case '9': return TEXT("4303 0306 0646 4640");
		default: return TEXT("");
		}
	}
	double GlyphWidth(TCHAR C) { return C == 'I' || C == '1' || C == '\'' ? 0 : (C == ' ' ? 1.5 : 4); }
}

void FMsfMesh::Text(const FString& S, const FVector& Center, const FVector& U, const FVector& W, double Height, double Thick, double Depth)
{
	const double K = Height / 6, Gap = 2.2, Sq = 0.86; // lettres un peu etroites, mais bien separees
	double Len = -Gap;
	for (TCHAR C : S) Len += GlyphWidth(C) * Sq + Gap;
	double X = -Len / 2;
	const FVector Out = FVector::CrossProduct(U, W);
	for (TCHAR C : S)
	{
		const FString G = Glyph(C);
		for (int32 I = 0; I + 3 < G.Len(); I += 5)
		{
			auto At = [&](int32 J) { return Center + U * ((X + (G[I + J] - '0') * Sq) * K) + W * ((G[I + J + 1] - '0' - 3) * K); };
			const FVector A = At(0), B = At(2), D = (B - A).GetSafeNormal() * Thick * 0.5;
			Beam(A - D, B + D, Depth, Thick, FVector::CrossProduct(Out, B - A).GetSafeNormal());
		}
		X += GlyphWidth(C) * Sq + Gap;
	}
}

void FMsfMesh::Blob(const FVector& C, const FVector& R, int32 Sub, double Rough, int32 Seed, bool bFlat)
{
	const FIco& I = Ico(Sub);
	TArray<FVector> Q;
	Q.Reserve(I.P.Num());
	for (const FVector& D : I.P)
	{
		const double N = Rough > 0 ? FMath::PerlinNoise3D(D * 1.9 + FVector(Seed * 7.31, Seed * 3.17, Seed * 1.73)) : 0;
		Q.Add(C + D * R * (1 + Rough * 1.6 * N));
	}
	if (bFlat)
	{
		for (const FIntVector& A : I.F) Face(Q[A.X], Q[A.Y], Q[A.Z], I.P[A.X] + I.P[A.Y] + I.P[A.Z]);
		return;
	}
	const int32 Base = V.Num(), FromT = T.Num();
	for (int32 K = 0; K < Q.Num(); ++K) Add(Q[K], I.P[K] / R);
	for (const FIntVector& A : I.F) Push(Base + A.X, Base + A.Y, Base + A.Z, I.P[A.X] + I.P[A.Y] + I.P[A.Z]);
	if (Rough > 0) Soften(Base, FromT);
}

void FMsfMesh::Spindle(const FVector& A, const FVector& B, double R, int32 Sides)
{
	const FVector D = (B - A).GetSafeNormal();
	const FVector S = FVector::CrossProduct(FMath::Abs(D.Z) > 0.9 ? FVector::ForwardVector : FVector::UpVector, D).GetSafeNormal(), W = FVector::CrossProduct(D, S);
	const FVector M = FMath::Lerp(A, B, 0.45);
	for (int32 I = 0; I < Sides; ++I)
	{
		const double U = UE_DOUBLE_TWO_PI * I / Sides, U2 = UE_DOUBLE_TWO_PI * (I + 1) / Sides;
		const FVector P = S * FMath::Cos(U) + W * FMath::Sin(U), P2 = S * FMath::Cos(U2) + W * FMath::Sin(U2);
		Face(A, M + P * R, M + P2 * R, P + P2 - D * 0.3);
		Face(B, M + P * R, M + P2 * R, P + P2 + D * 0.3);
	}
}

void FMsfMesh::Loft(const TArray<TArray<FVector>>& R, bool bFlat, bool bCapA, bool bCapB, const TArray<TArray<FLinearColor>>* Cols)
{
	const int32 NR = R.Num(), NS = R[0].Num();
	TArray<FVector> Mid;
	for (const TArray<FVector>& Ring : R)
	{
		FVector C(0);
		for (const FVector& P : Ring) C += P;
		Mid.Add(C / NS);
	}
	auto Col = [&](int32 I, int32 J) { return Cols ? (*Cols)[I][J] : Color; };
	auto OutOf = [&](int32 I, int32 J) { const int32 J1 = (J + 1) % NS; return (R[I][J] + R[I][J1] + R[I + 1][J] + R[I + 1][J1]) * 0.25 - (Mid[I] + Mid[I + 1]) * 0.5; };
	const FLinearColor Keep = Color;
	if (bFlat)
	{
		for (int32 I = 0; I + 1 < NR; ++I)
			for (int32 J = 0; J < NS; ++J)
			{
				const int32 J1 = (J + 1) % NS;
				Color = Col(I, J);
				Quad(R[I][J], R[I][J1], R[I + 1][J1], R[I + 1][J], OutOf(I, J));
			}
	}
	else
	{
		TArray<FVector> N;
		N.SetNumZeroed(NR * NS);
		for (int32 I = 0; I + 1 < NR; ++I)
			for (int32 J = 0; J < NS; ++J)
			{
				const int32 J1 = (J + 1) % NS;
				FVector G = FVector::CrossProduct(R[I + 1][J1] - R[I][J], R[I][J1] - R[I + 1][J]);
				if ((G | OutOf(I, J)) < 0) G = -G;
				N[I * NS + J] += G; N[I * NS + J1] += G; N[(I + 1) * NS + J] += G; N[(I + 1) * NS + J1] += G;
			}
		const int32 Base = V.Num();
		for (int32 I = 0; I < NR; ++I)
			for (int32 J = 0; J < NS; ++J) AddC(R[I][J], N[I * NS + J], Col(I, J));
		for (int32 I = 0; I + 1 < NR; ++I)
			for (int32 J = 0; J < NS; ++J)
			{
				const int32 J1 = (J + 1) % NS;
				const FVector O = OutOf(I, J);
				Push(Base + I * NS + J, Base + I * NS + J1, Base + (I + 1) * NS + J1, O);
				Push(Base + I * NS + J, Base + (I + 1) * NS + J1, Base + (I + 1) * NS + J, O);
			}
	}
	auto Cap = [&](int32 I, const FVector& O)
	{
		for (int32 J = 0; J < NS; ++J) { Color = Col(I, J); Face(Mid[I], R[I][J], R[I][(J + 1) % NS], O); }
	};
	if (bCapA) Cap(0, Mid[0] - Mid[1]);
	if (bCapB) Cap(NR - 1, Mid[NR - 1] - Mid[NR - 2]);
	Color = Keep;
}

void FMsfMesh::Lathe(TConstArrayView<FVector2D> Profile, int32 Sides, bool bFlat, const FVector& Base)
{
	TArray<TArray<FVector>> R;
	for (const FVector2D& P : Profile)
	{
		TArray<FVector>& Ring = R.AddDefaulted_GetRef();
		for (int32 J = 0; J < Sides; ++J)
		{
			const double U = UE_DOUBLE_TWO_PI * J / Sides;
			Ring.Add(Base + FVector(P.X * FMath::Cos(U), P.X * FMath::Sin(U), P.Y));
		}
	}
	Loft(R, bFlat, Profile[0].X > 0.5, Profile.Last().X > 0.5);
}

void FMsfMesh::Tube(TConstArrayView<FVector> Path, TConstArrayView<double> Radii, int32 Sides, bool bFlat)
{
	TArray<TArray<FVector>> R;
	FVector S = FVector::ZeroVector;
	for (int32 I = 0; I < Path.Num(); ++I)
	{
		const FVector D = (Path[FMath::Min(I + 1, Path.Num() - 1)] - Path[FMath::Max(I - 1, 0)]).GetSafeNormal();
		if (I == 0) S = FVector::CrossProduct(FMath::Abs(D.Z) > 0.9 ? FVector::ForwardVector : FVector::UpVector, D).GetSafeNormal();
		S = (S - D * (S | D)).GetSafeNormal();
		const FVector W = FVector::CrossProduct(D, S);
		TArray<FVector>& Ring = R.AddDefaulted_GetRef();
		for (int32 J = 0; J < Sides; ++J)
		{
			const double U = UE_DOUBLE_TWO_PI * J / Sides;
			Ring.Add(Path[I] + (S * FMath::Cos(U) + W * FMath::Sin(U)) * Radii[I]);
		}
	}
	Loft(R, bFlat, true, true);
}

void FMsfMesh::Card(const FVector& Base, FVector D, FVector S, const FVector& Out, const FLinearColor& Tint, const FCard& C)
{
	// Colonne, rangee, hauteur de chaque case (planche de 4 x 4)
	static const int32 Cell[14][3] = { {0,0,1}, {1,0,1}, {2,0,1}, {3,0,1}, {0,1,1}, {1,1,1}, {2,1,1}, {3,1,1}, {0,2,1}, {1,2,1}, {3,2,2}, {2,2,2}, {0,3,1}, {1,3,1} };
	const int32* Q = Cell[int32(C.Cell)];
	constexpr float Eps = 1.5f / 2048;
	float U0 = Q[0] * 0.25f + Eps, U1 = (Q[0] + 1) * 0.25f - Eps;
	const float V0 = Q[1] * 0.25f + Eps, V1 = (Q[1] + Q[2]) * 0.25f - Eps;
	if (C.bMirror) Swap(U0, U1);
	D = D.GetSafeNormal(); S = (S - D * (S | D)).GetSafeNormal();
	const int32 Cols = C.Fold != 0 ? 3 : 2, From = V.Num();
	const FVector O = Out.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	FVector P = Base;
	for (int32 I = 0; I <= C.N; ++I)
	{
		const double Along = double(I) / C.N;
		if (I) { D = D.RotateAngleAxisRad(C.Bend / C.N, S); P += D * (C.L / C.N); }
		FVector Up = FVector::CrossProduct(D, S);
		// La face tournee vers l'exterieur recoit la lumiere.
		const double Sg = (Up | O) < 0 ? -1 : 1;
		for (int32 J = 0; J < Cols; ++J)
		{
			const double K = double(J) / (Cols - 1) * 2 - 1;
			const FVector A = P + S * (K * C.W * 0.5) - Up * (FMath::Abs(K) * C.Fold * C.W * 0.5);
			const FVector Nf = (Up * Sg + S * (K * C.Fold * 0.8)).GetSafeNormal();
			FVert X;
			X.P = FVector3f(Xf.TransformPosition(A));
			X.N = FVector3f(Xf.TransformVectorNoScale(FMath::Lerp(Nf, O, C.Soft).GetSafeNormal(UE_SMALL_NUMBER, O)));
			X.X = FVector3f(Xf.TransformVectorNoScale(C.bMirror ? -S : S));
			X.Hand = (Sg > 0) != C.bMirror ? 1.f : -1.f;
			X.C = Tint; X.C.A = Tint.A * FMath::Lerp(1.0, C.Tip, Along);
			X.UV = FVector2f(Wind, Glow);
			X.UW = FVector2f(FMath::Lerp(U0, U1, float(K * 0.5 + 0.5)), FMath::Lerp(V1, V0, float(Along)));
			V.Add(X);
		}
	}
	for (int32 I = 0; I < C.N; ++I)
		for (int32 J = 0; J + 1 < Cols; ++J)
		{
			const int32 A = From + I * Cols + J;
			F.Append({ A, A + 1, A + Cols, A + 1, A + Cols + 1, A + Cols });
		}
}

void FMsfMesh::Append(const FMsfMesh& O, const FTransform& X)
{
	const int32 Base = V.Num();
	const FTransform Y = X * Xf;
	for (FVert W : O.V)
	{
		W.P = FVector3f(Y.TransformPosition(FVector(W.P)));
		W.N = FVector3f(Y.TransformVectorNoScale(FVector(W.N)));
		W.X = FVector3f(Y.TransformVectorNoScale(FVector(W.X)));
		V.Add(W);
	}
	for (int32 I : O.T) T.Add(Base + I);
	for (int32 I : O.F) F.Add(Base + I);
}

void FMsfMesh::Soften(int32 FromV, int32 FromT)
{
	for (int32 I = FromV; I < V.Num(); ++I) V[I].X = FVector3f::ZeroVector;
	for (int32 I = FromT; I + 2 < T.Num(); I += 3)
	{
		const FVector3f G = FVector3f::CrossProduct(V[T[I + 2]].P - V[T[I]].P, V[T[I + 1]].P - V[T[I]].P);
		for (int32 K = 0; K < 3; ++K) V[T[I + K]].X += G;
	}
	for (int32 I = FromV; I < V.Num(); ++I) { V[I].N = V[I].X.GetSafeNormal(UE_SMALL_NUMBER, V[I].N); V[I].X = FVector3f::ZeroVector; }
}

void FMsfMesh::Shade(int32 From, double Z0, double Z1, FLinearColor Low, FLinearColor High)
{
	for (int32 I = From; I < V.Num(); ++I)
	{
		const float K = FMath::Clamp((V[I].P.Z - Z0) / (Z1 - Z0), 0.0, 1.0);
		const float A = V[I].C.A;
		V[I].C = FMath::Lerp(Low, High, K);
		V[I].C.A = A;
	}
}

void FMsfMesh::Sway(int32 From, double Z0, double Z1, double Amp)
{
	for (int32 I = From; I < V.Num(); ++I) V[I].UV.X = Amp * FMath::Square(FMath::Clamp((V[I].P.Z - Z0) / (Z1 - Z0), 0.0, 1.5));
}

static void FillLod(FStaticMeshLODResources& R, const FMsfMesh& M)
{
	const int32 N = M.V.Num(), NT = M.T.Num(), NF = M.F.Num();
	TArray<FVector3f> P; TArray<FColor> C; TArray<uint32> T;
	P.SetNumUninitialized(N); C.SetNumUninitialized(N); T.SetNumUninitialized(NT + NF);
	FStaticMeshVertexBuffer& B = R.VertexBuffers.StaticMeshVertexBuffer;
	B.Init(N, M.bMoves ? 3 : 2, false);
	for (int32 I = 0; I < N; ++I)
	{
		const FMsfMesh::FVert& W = M.V[I];
		const FVector3f X = W.X.IsZero() ? FVector3f::CrossProduct(FMath::Abs(W.N.Z) > 0.9f ? FVector3f::ForwardVector : FVector3f::UpVector, W.N).GetSafeNormal() : (W.X - W.N * (W.X | W.N)).GetSafeNormal(UE_SMALL_NUMBER, FVector3f::ForwardVector);
		P[I] = W.P;
		C[I] = W.C.ToFColor(true);
		B.SetVertexTangents(I, X, FVector3f::CrossProduct(W.N, X) * W.Hand, W.N);
		B.SetVertexUV(I, 0, W.UV);
		B.SetVertexUV(I, 1, W.UW);
		if (M.bMoves) B.SetVertexUV(I, 2, W.UX);
	}
	for (int32 I = 0; I < NT; ++I) T[I] = uint32(M.T[I]);
	for (int32 I = 0; I < NF; ++I) T[NT + I] = uint32(M.F[I]);
	R.VertexBuffers.PositionVertexBuffer.Init(P, false);
	R.VertexBuffers.ColorVertexBuffer.InitFromColorArray(C.GetData(), uint32(N), sizeof(FColor), false);
	R.bHasColorVertexData = true;
	auto Section = [&](int32 From, int32 Num, int32 Slot)
	{
		FStaticMeshSection& S = R.Sections.AddDefaulted_GetRef();
		S.MaterialIndex = Slot;
		S.FirstIndex = uint32(From);
		S.NumTriangles = uint32(Num / 3);
		S.MaxVertexIndex = uint32(FMath::Max(N - 1, 0));
		S.bCastShadow = true;
	};
	if (NT || !NF) Section(0, NT, 0);
	if (NF) Section(NT, NF, 1);
	R.IndexBuffer.SetIndices(T, EIndexBufferStride::AutoDetect);
}

TUniquePtr<FStaticMeshRenderData> FMsfMesh::Bake(const FMsfMesh* Far, float FarScreen) const
{
	TUniquePtr<FStaticMeshRenderData> D = MakeUnique<FStaticMeshRenderData>();
	D->AllocateLODResources(Far ? 2 : 1);
	FillLod(D->LODResources[0], *this);
	D->ScreenSize[0].Default = 1;
	if (Far) { FillLod(D->LODResources[1], *Far); D->ScreenSize[1].Default = FarScreen; }
	FBox3f Bx(ForceInit);
	for (const FVert& W : V) Bx += W.P;
	const FVector3f O = Bx.GetCenter();
	float Rr = 0;
	for (const FVert& W : V) Rr = FMath::Max(Rr, FVector3f::DistSquared(W.P, O));
	D->Bounds = FBoxSphereBounds(FVector(O), FVector(Bx.GetExtent()), FMath::Sqrt(Rr));
	return D;
}

UStaticMesh* FMsfMesh::Mount(UObject* Outer, UMaterialInterface* Mat, TUniquePtr<FStaticMeshRenderData> Data, UMaterialInterface* Leaves)
{
	static const FName Slot(TEXT("M")), Second(TEXT("F"));
	UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer, NAME_None, RF_Transient);
	FStaticMaterial SM(Mat, Slot);
	SM.UVChannelData = FMeshUVChannelInfo(1.f);
	Mesh->GetStaticMaterials().Add(SM);
	if (Leaves)
	{
		FStaticMaterial SF(Leaves, Second);
		SF.UVChannelData = FMeshUVChannelInfo(1.f);
		Mesh->GetStaticMaterials().Add(SF);
	}
	Mesh->NeverStream = true;
	Mesh->bSupportRayTracing = false;
	Mesh->bDoFastBuild = true;
	TArray<TPair<int32, int32>> Parts;
	for (int32 I = 0; I < Data->LODResources.Num(); ++I) for (int32 K = 0; K < Data->LODResources[I].Sections.Num(); ++K) Parts.Emplace(K, Data->LODResources[I].Sections[K].MaterialIndex + I * 16);
	const float Far = Data->LODResources.Num() > 1 ? Data->ScreenSize[1].Default : 0;
	Mesh->SetRenderData(MoveTemp(Data));
#if WITH_EDITOR
	// En editeur, InitResources relit la table des materiaux et recalcule la distance du modele allege : l'une se remplit avant, l'autre se remet apres.
	for (const TPair<int32, int32>& K : Parts) { FMeshSectionInfo S(K.Value % 16); S.bEnableCollision = false; Mesh->GetSectionInfoMap().Set(K.Value / 16, K.Key, S); }
#endif
	Mesh->InitResources();
	Mesh->GetRenderData()->ScreenSize[0].Default = 1;
	Mesh->GetRenderData()->ScreenSize[1].Default = Far;
	Mesh->CalculateExtendedBounds();
	Mesh->CreateBodySetup();
	return Mesh;
}

void FMsfMesh::Store(FArchive& A)
{
	struct FTight { FVector3f P; FPackedNormal N; FColor C; FVector2DHalf UV, UW, UX; };
	int32 N[3] = { V.Num(), T.Num(), bMoves };
	A.Serialize(N, sizeof(N));
	bMoves = N[2] != 0;
	TArray<FTight> B; TArray<uint16> S;
	const bool bShort = N[0] < 65536;
	B.SetNumUninitialized(N[0]);
	if (bShort) S.SetNumUninitialized(N[1]);
	if (A.IsSaving())
	{
		for (int32 I = 0; I < N[0]; ++I) B[I] = { V[I].P, FPackedNormal(V[I].N), V[I].C.ToFColor(true), FVector2DHalf(V[I].UV), FVector2DHalf(V[I].UW), FVector2DHalf(V[I].UX) };
		if (bShort) for (int32 I = 0; I < N[1]; ++I) S[I] = uint16(T[I]);
	}
	else T.SetNumUninitialized(N[1]);
	A.Serialize(B.GetData(), int64(N[0]) * sizeof(FTight));
	if (bShort) A.Serialize(S.GetData(), int64(N[1]) * 2); else A.Serialize(T.GetData(), int64(N[1]) * 4);
	if (A.IsSaving()) return;
	V.SetNumUninitialized(N[0]);
	for (int32 I = 0; I < N[0]; ++I) V[I] = { B[I].P, B[I].N.ToFVector3f(), FLinearColor(B[I].C), FVector2f(B[I].UV), FVector2f(B[I].UW), FVector3f::ZeroVector, 1.f, FVector2f(B[I].UX) };
	if (bShort) for (int32 I = 0; I < N[1]; ++I) T[I] = S[I];
}
