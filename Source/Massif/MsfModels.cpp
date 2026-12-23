#include "MsfModels.h"
using namespace MsfCol;

namespace
{
	FORCEINLINE FLinearColor White() { return FLinearColor(1, 1, 1, 0.5f); }
	constexpr double Golden = 2.39996;
	FVector Pol(double A, double R, double Z = 0) { return FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, Z); }
	FLinearColor Mix(const FLinearColor& A, const FLinearColor& B, double K) { return FMath::Lerp(A, B, float(K)); }
	double Rad(double D) { return FMath::DegreesToRadians(D); }

	/** Le bout des feuilles bouge plus que leur base. */
	void Flutter(FMsfMesh& M, int32 From, const FVector& Base, double L, double W0, double W1)
	{
		const FVector3f B(M.Xf.TransformPosition(Base));
		for (int32 I = From; I < M.V.Num(); ++I) M.V[I].UV.X = W0 + W1 * FMath::Square(FMath::Min(1.2f, (M.V[I].P - B).Size() / float(L)));
	}

	struct FBlade { double L, W, Bend; int32 N; double Fold = 0.25; bool bTorn = false; bool bRib = false; double Power = 0.6; };

	/** Limbe plein : part de Base vers D et se courbe vers le bas autour de l'axe S. */
	void Leaf(FMsfMesh& M, const FVector& Base, FVector D, const FVector& S, const FBlade& B, const FLinearColor& C0, const FLinearColor& C1, FRandomStream& R)
	{
		FVector P0 = Base, L0 = Base, R0 = Base;
		for (int32 I = 1; I <= B.N; ++I)
		{
			const double T = double(I) / B.N;
			D = D.RotateAngleAxisRad(B.Bend / B.N, S);
			const FVector P = P0 + D * (B.L / B.N), Up = FVector::CrossProduct(D, S);
			const double W = B.W * FMath::Pow(FMath::Max(0.0, FMath::Sin(UE_DOUBLE_PI * FMath::Pow(T, 0.8))), B.Power);
			const double WL = W * (B.bTorn ? R.FRandRange(0.7f, 1.1f) : 1), WR = W * (B.bTorn ? R.FRandRange(0.7f, 1.1f) : 1);
			const FVector QL = P - S * WL - Up * B.Fold * WL, QR = P + S * WR - Up * B.Fold * WR;
			const FLinearColor C = Mix(C0, C1, T);
			M.Paint(C * R.FRandRange(0.92f, 1.08f), 0.5f, 0.6f);
			M.Quad(P0, P, QL, L0, Up - S * 0.2);
			M.Paint(C * R.FRandRange(0.80f, 0.95f), 0.5f, 0.6f);
			M.Quad(P0, P, QR, R0, Up + S * 0.2);
			if (B.bRib)
			{
				const double K = 0.05 * B.W * (1.2 - T);
				M.Paint(Hex(0xD9DE8A), 0.5f, 0.3f);
				M.Quad(P0 - S * K + Up, P0 + S * K + Up, P + S * K + Up, P - S * K + Up, Up);
			}
			P0 = P; L0 = QL; R0 = QR;
		}
	}

	/** Teinte d'une feuille de la planche : 0,5 = telle quelle. A : lumiere recue a la base du rameau. */
	FLinearColor Teinte(double R, double G, double B, double A = 1) { return FLinearColor(float(R), float(G), float(B), float(A)); }

	struct FCrown { EFeuille Cell; FLinearColor Lo, Hi; double Size; int32 N; double Out = 0.45, Drop = 0.25; EFeuille Top = EFeuille::Herbe; double Low = -0.55, Heart = 0.60; };

	/** Couronne : des rameaux poses comme des tuiles sur une boule, autour d'un coeur sombre qui bouche les trous. */
	void Crown(FMsfMesh& M, const FVector& C, const FVector& R, const FCrown& K, FRandomStream& Rs, bool bFar, double Wind)
	{
		const int32 From = M.V.Num();
		M.Paint(FLinearColor(0.030f, 0.066f, 0.017f), 0.95f);
		if (K.Heart > 0) M.Blob(C - FVector(0, 0, R.Z * 0.06), R * (bFar ? K.Heart + 0.10 : K.Heart), bFar ? 0 : 1, 0.25, Rs.RandRange(0, 999), false);
		M.Glow = 0.75f;
		const double Turn = Rs.FRandRange(0.f, 6.28f);
		for (int32 I = 0; I < K.N; ++I)
		{
			const double Z = FMath::Lerp(0.97, K.Low, (I + 0.5) / K.N), Rr = FMath::Sqrt(FMath::Max(0.0, 1 - Z * Z)), A = I * Golden + Turn;
			const FVector U(FMath::Cos(A) * Rr, FMath::Sin(A) * Rr, Z), N = (U / R).GetSafeNormal();
			const FVector T0 = FVector::CrossProduct(N, FMath::Abs(N.Z) > 0.9 ? FVector::ForwardVector : FVector::UpVector).GetSafeNormal(), T1 = FVector::CrossProduct(N, T0);
			const double B = Rs.FRandRange(0.f, 6.28f), L = K.Size * Rs.FRandRange(0.82f, 1.22f);
			const FVector D = (T0 * FMath::Cos(B) + T1 * FMath::Sin(B) + N * K.Out * Rs.FRandRange(0.6f, 1.7f) - FVector(0, 0, K.Drop)).GetSafeNormal();
			const FVector S = FVector::CrossProduct(D, N).GetSafeNormal(UE_SMALL_NUMBER, T0).RotateAngleAxis(Rs.FRandRange(-38.f, 38.f), D);
			const FVector P = C + U * R * Rs.FRandRange(0.80f, 0.98f) - D * L * 0.52;
			const double H = FMath::Clamp(Z * 0.5 + 0.5, 0.0, 1.0), Sh = FMath::Lerp(0.42, 0.72, H), V = Rs.FRandRange(0.82f, 1.16f);
			FLinearColor Tc = Mix(K.Lo, K.Hi, H) * float(V);
			Tc.A = float(Sh);
			const EFeuille Cell = K.Top != EFeuille::Herbe && Z > 0.05 && I % 5 != 4 ? K.Top : K.Cell;
			if (Cell == K.Top) Tc = Teinte(0.52 * V, 0.50 * V, 0.48 * V, Sh);
			const FMsfMesh::FCard Cd{ Cell, L * 1.08, L, bFar ? 1 : 2, bFar ? 0.0 : Rad(Rs.FRandRange(10.f, 34.f)), 0.0, 0.62, 1.42, Rs.FRand() < 0.5f };
			M.Card(P, D, S, N, Tc, Cd);
		}
		for (int32 I = From; I < M.V.Num(); ++I) M.V[I].UV.X = Wind;
		M.Glow = 0;
	}

	/** Grande feuille d'un seul tenant : palme, fougere, bananier. */
	void Blade(FMsfMesh& M, EFeuille Cell, const FVector& Base, const FVector& D, const FVector& S, double W, double L, int32 N, double Bend, double Fold, const FLinearColor& Tint, double W0, double W1)
	{
		const int32 From = M.V.Num();
		M.Glow = 0.8f;
		M.Card(Base, D, S, FVector::UpVector + D * 0.3, Tint, { Cell, W, L, N, Bend, Fold, 0.28, 1.35 });
		M.Glow = 0;
		const FVector3f B(M.Xf.TransformPosition(Base));
		for (int32 I = From; I < M.V.Num(); ++I) M.V[I].UV.X = W0 + W1 * FMath::Square(FMath::Min(1.2f, (M.V[I].P - B).Size() / float(L)));
	}

	/** Branche ronde, qui s'affine. */
	void Limb(FMsfMesh& M, const FVector& A, const FVector& B, double R0, double R1, int32 Sides = 6)
	{
		const FVector P[3] = { A, FMath::Lerp(A, B, 0.5) + FVector(0, 0, (B - A).Size() * 0.05), B };
		const double Q[3] = { R0, (R0 + R1) * 0.5, R1 };
		M.Tube(P, Q, Sides, false);
	}

	void Star(FMsfMesh& M, const FVector& C, const FVector& N, double R, const FLinearColor& Col)
	{
		const FGrain Gr(M, Lisse);
		const FVector S = FVector::CrossProduct(FMath::Abs(N.Z) > 0.9 ? FVector::ForwardVector : FVector::UpVector, N).GetSafeNormal(), W = FVector::CrossProduct(N, S);
		for (int32 I = 0; I < 5; ++I)
		{
			auto At = [&](double A, double Q) { return C + (S * FMath::Cos(A) + W * FMath::Sin(A)) * Q + N * Q * 0.3; };
			const double A = UE_DOUBLE_TWO_PI * I / 5;
			M.Paint(Col * (I % 2 ? 0.85f : 1.f), 0.6f, 0.6f);
			M.Quad(C, At(A - 0.5, R * 0.75), At(A, R), At(A + 0.5, R * 0.75), N);
		}
		M.Paint(Hex(0xF6D34A), 0.6f);
		M.Face(C + N * R * 0.4, C + S * R * 0.18 + N, C - S * R * 0.18 + N, W);
	}

	void PineFruit(FMsfMesh& M, const FVector& B, double K, bool bFar)
	{
		static const FVector2D Prof[] = { {3,0},{7,4},{8.4,10},{8,17},{6,22},{2.5,25} };
		const int32 Sides = bFar ? 5 : 9, N = UE_ARRAY_COUNT(Prof);
		for (int32 I = 0; I + 1 < N; ++I)
			for (int32 J = 0; J < Sides; ++J)
			{
				const double A = UE_DOUBLE_TWO_PI * (J + 0.5 * (I % 2)) / Sides, A1 = A + UE_DOUBLE_TWO_PI / Sides;
				M.Paint((I + J) % 2 ? Hex(0xE9A02A) : Hex(0xC8741C), 0.7f);
				M.Quad(B + Pol(A, Prof[I].X, Prof[I].Y) * K, B + Pol(A1, Prof[I].X, Prof[I].Y) * K, B + Pol(A1, Prof[I + 1].X, Prof[I + 1].Y) * K, B + Pol(A, Prof[I + 1].X, Prof[I + 1].Y) * K, Pol(A + 0.3, 1));
			}
		const int32 NC = bFar ? 5 : 11;
		for (int32 I = 0; I < NC; ++I)
		{
			const double A = I * Golden, U = Rad(82 - 45.0 * I / NC), L = (17 - 6.0 * I / NC) * K;
			const FVector D = Pol(A, FMath::Cos(U), FMath::Sin(U)), S = Pol(A + UE_DOUBLE_HALF_PI, 1), O = B + FVector(0, 0, 24 * K);
			M.Paint(I % 2 ? Hex(0x5E8A3A) : Hex(0x7DA34E), 0.6f, 0.4f);
			M.Face(O - S * 1.8 * K, O + S * 1.8 * K, O + D * L, D + FVector(0, 0, 0.4));
		}
	}

	enum EFruit { Mangue, Papaye, Coco, Pasteque, Letchi, Passion, Pitaya, Orange_, Ananas_ };
	void Fruit(FMsfMesh& M, int32 F, const FVector& C, FRandomStream& R)
	{
		const FGrain Gr(M, Lisse);
		const int32 From = M.V.Num();
		switch (F)
		{
		case Mangue: M.Paint(White(), 0.45f); M.Blob(C, FVector(8.5, 6.4, 6.6), 1, 0.05, R.RandRange(0, 99), false); M.Shade(From, C.Z - 6, C.Z + 6, Hex(0xF0A21E), R.FRand() < 0.5f ? Hex(0xD9331A) : Hex(0x8FA52E)); break;
		case Papaye: M.Paint(White(), 0.5f); M.Blob(C, FVector(13, 7.6, 7.6), 1, 0.05, R.RandRange(0, 99), false); M.Shade(From, C.Z - 7, C.Z + 7, Hex(0xF2B21C), Hex(0xE88B22)); break;
		case Coco: M.Paint(R.FRand() < 0.55f ? Hex(0x7FA02E) : Hex(0x7A4C2A), 0.8f); M.Blob(C, FVector(11, 11, 12), 1, 0.05, R.RandRange(0, 99), false); break;
		case Pasteque: M.Paint(Hex(0x2F6B2C), 0.4f); M.Blob(C, FVector(19, 14.5, 14.5), 2, 0, 0, false); for (int32 I = From; I < M.V.Num(); ++I) { const FVector L(FVector(M.V[I].P) - M.Xf.TransformPosition(C)); if (FMath::Sin(FMath::Atan2(L.Y, L.Z) * 7 + 0.5 * FMath::Sin(L.X * 0.4)) > 0.15) M.V[I].C = Hex(0x74A548) * FLinearColor(1, 1, 1, 0.4f); } break;
		case Letchi: M.Paint(R.FRand() < 0.7f ? Hex(0xC92A45) : Hex(0xE0566A), 0.7f); M.Blob(C, FVector(4.6), 1, 0.08, R.RandRange(0, 99)); break;
		case Passion: M.Paint(R.FRand() < 0.6f ? Hex(0x5A2350) : Hex(0xE8892A), 0.4f); M.Blob(C, FVector(5.8), 1, 0, 0, false); break;
		case Pitaya:
			M.Paint(Hex(0xDB1E73), 0.5f); M.Blob(C, FVector(9.5, 7, 7), 1, 0.06, R.RandRange(0, 99), false);
			for (int32 I = 0; I < 6; ++I) { const double A = I * Golden; M.Paint(Hex(0x9BC23C), 0.6f); M.Face(C + Pol(A, 6, 2), C + Pol(A + 0.6, 6, 3), C + Pol(A + 0.3, 11, 9), FVector::UpVector + Pol(A, 1)); }
			break;
		case Ananas_: PineFruit(M, C - FVector(0, 0, 9), 0.95, false); break;
		default: M.Paint(Hex(0xF08A1E), 0.6f); M.Blob(C, FVector(6.6), 1, 0, 0, false); break;
		}
	}

	void BananaBunch(FMsfMesh& M, const FVector& Top, double K, int32 Tiers, bool bFar)
	{
		const FGrain Gr(M, Lisse);
		for (int32 I = 0; I < Tiers; ++I)
			for (int32 J = 0; J < (bFar ? 4 : 8); ++J)
			{
				const double A = J * UE_DOUBLE_TWO_PI / (bFar ? 4 : 8) + I * 0.4, Rr = (1 - 0.09 * I) * K;
				const FVector O = Top - FVector(0, 0, I * 9.5 * K);
				const FVector P0 = O + Pol(A, 3 * Rr), P1 = O + Pol(A, 12 * Rr, 1.5 * K), P2 = O + Pol(A, 15 * Rr, 11 * K);
				M.Paint((I + J) % 5 == 0 ? Hex(0xC9CC3A) : Hex(0xF4C81E), 0.5f);
				M.Beam(P0, P1, 3.4 * K, 3.4 * K);
				M.Beam(P1, P2, 3.4 * K, 3.4 * K, Pol(A, 1));
			}
	}

	/** Pan de toit en bandes : A-B le long de la gouttiere, D-C le long du faite. */
	void Slope(FMsfMesh& M, const FVector& A, const FVector& B, const FVector& C, const FVector& D, int32 N, TConstArrayView<FLinearColor> Cols, const FVector& Out, float Rough = 0.6f, int32 Kind = GTole)
	{
		for (int32 I = 0; I < N; ++I)
		{
			const double T = double(I) / N, T1 = double(I + 1) / N;
			M.Paint(Cols[I % Cols.Num()], Rough, 0, Kind);
			M.Quad(FMath::Lerp(A, B, T), FMath::Lerp(A, B, T1), FMath::Lerp(D, C, T1), FMath::Lerp(D, C, T), Out);
		}
	}
	void Pole(FMsfMesh& M, const FVector& A, const FVector& B, double R, int32 Sides = 6)
	{
		const FVector P[2] = { A, B };
		const double Q[2] = { R, R };
		M.Tube(P, Q, Sides, false);
	}
}

void MsfModel::Palm(FMsfMesh& M, int32 Seed, double H, bool bFar)
{
	FRandomStream R(Seed);
	const double Lean = R.FRandRange(0.10f, 0.36f) * H;
	const int32 N = bFar ? 3 : 24;
	TArray<FVector> Path;
	TArray<double> Rr;
	for (int32 I = 0; I <= N; ++I)
	{
		const double T = double(I) / N;
		Path.Add(FVector(Lean * FMath::Pow(T, 1.7), 14 * FMath::Sin(T * 4 + Seed), H * T - 20 * (I == 0)));
		Rr.Add((FMath::Lerp(17.0, 10.5, T) + 15 * FMath::Exp(-T * 15)) * (bFar || I % 2 ? 1 : 0.91));
	}
	M.Paint(Hex(0xA48B6C), 0.9f, 0, GStipe);
	M.Tube(Path, Rr, bFar ? 5 : 10, false);
	if (!bFar) for (FMsfMesh::FVert& V : M.V) if (int32(V.P.Z / H * N + 0.5) % 2 == 0) V.C = V.C * FLinearColor(0.62f, 0.58f, 0.54f, 1);
	M.Sway(0, 0, H, 17);
	const FVector Top = Path.Last() + FVector(0, 0, 4);
	const int32 NF = bFar ? 11 : 22;
	for (int32 I = 0; I < NF; ++I)
	{
		// Les jeunes palmes se dressent, les vieilles retombent le long du tronc
		const double K = double(I) / (NF - 1), A = I * Golden + Seed, U = Rad(FMath::Lerp(80.0, -34.0, FMath::Pow(K, 0.85)) + R.FRandRange(-7, 7));
		const FVector D = Pol(A, FMath::Cos(U), FMath::Sin(U)), S = Pol(A + UE_DOUBLE_HALF_PI, 1);
		const double L = R.FRandRange(350, 440) * (K < 0.12 ? 0.72 : 1), Bend = Rad(FMath::Lerp(42.0, 76.0, K) * R.FRandRange(0.8f, 1.2f)), V = R.FRandRange(0.86f, 1.14f);
		const bool bDry = I >= NF - (bFar ? 1 : 2) && Seed % 2;
		const FLinearColor C = bDry ? Teinte(1.05, 0.52, 0.42, 0.62) : Teinte(FMath::Lerp(0.52, 0.42, K) * V, FMath::Lerp(0.62, 0.49, K) * V, 0.40 * V, FMath::Lerp(0.74, 0.50, K));
		Blade(M, EFeuille::Palme, Top + D * 5, D, S.RotateAngleAxis(R.FRandRange(-24, 24), D), R.FRandRange(150, 185), L, bFar ? 3 : 7, Bend, bFar ? 0.35 : R.FRandRange(0.30f, 0.72f), C, 17, 30);
	}
	const int32 From = M.V.Num();
	for (int32 I = 0; I < (bFar ? 2 : 8); ++I)
	{
		M.Paint(I % 3 == 0 ? Hex(0xD0882A) : Hex(0x86A033), 0.6f);
		M.Blob(Top + Pol(I * Golden, 19, -17 - (I % 3) * 9), FVector(12, 12, 14), bFar ? 0 : 1, 0.05, I, false);
	}
	for (int32 I = From; I < M.V.Num(); ++I) M.V[I].UV.X = 17;
}

void MsfModel::Fern(FMsfMesh& M, int32 Seed, bool bFar)
{
	FRandomStream R(Seed);
	const double H = R.FRandRange(240, 460);
	const FVector Path[3] = { FVector(0, 0, -20), FVector(10, 4, H * 0.5), FVector(24, 0, H) };
	const double Rr[3] = { 17, 11, 10 };
	M.Paint(Hex(0x4A362A), 0.95f, 0, GEcorce);
	M.Tube(Path, Rr, bFar ? 4 : 9, false);
	M.Sway(0, 0, H, 7);
	const int32 NF = bFar ? 9 : 19;
	for (int32 I = 0; I < NF; ++I)
	{
		const double K = double(I) / (NF - 1), A = I * Golden, U = Rad(FMath::Lerp(66.0, 12.0, K));
		const FVector D = Pol(A, FMath::Cos(U), FMath::Sin(U)), S = Pol(A + UE_DOUBLE_HALF_PI, 1);
		const double L = R.FRandRange(240, 310), V = R.FRandRange(0.84f, 1.14f);
		Blade(M, EFeuille::Fougere, Path[2], D, S.RotateAngleAxis(R.FRandRange(-16, 16), D), R.FRandRange(104, 128), L, bFar ? 3 : 6, Rad(FMath::Lerp(62.0, 96.0, K)), 0.22, Teinte(0.52 * V, 0.54 * V, 0.40 * V, FMath::Lerp(0.74, 0.54, K)), 7, 16);
	}
}

void MsfModel::Banana(FMsfMesh& M, int32 Seed, bool bFar)
{
	FRandomStream R(Seed);
	const double H = R.FRandRange(210, 270);
	const FVector Path[3] = { FVector(0, 0, -15), FVector(3, 2, H * 0.6), FVector(8, 0, H) };
	const double Rr[3] = { 17, 13, 9 };
	M.Paint(Hex(0xA2AE52), 0.6f, 0, GPaille);
	M.Tube(Path, Rr, bFar ? 4 : 10, false);
	M.Shade(0, 0, H, Hex(0x8A7A4A), Hex(0xAEBB5C));
	M.Sway(0, 0, H, 5);
	const int32 NF = bFar ? 7 : 11;
	for (int32 I = 0; I < NF; ++I)
	{
		const double K = double(I) / (NF - 1), A = I * Golden + Seed, U = Rad(FMath::Lerp(82.0, 20.0, K));
		const FVector D = Pol(A, FMath::Cos(U), FMath::Sin(U)), S = Pol(A + UE_DOUBLE_HALF_PI, 1);
		const double L = R.FRandRange(215, 290), V = R.FRandRange(0.86f, 1.14f);
		const FLinearColor C = K > 0.92 ? Teinte(0.98, 0.56, 0.40, 0.66) : Teinte(FMath::Lerp(0.62, 0.50, K) * V, FMath::Lerp(0.58, 0.48, K) * V, 0.42 * V, 0.72);
		if (!bFar) { M.Paint(Hex(0xA9B45C), 0.6f); M.Beam(Path[2] - FVector(0, 0, 8), Path[2] + D * 34, 6, 5); }
		Blade(M, EFeuille::Bananier, Path[2] + D * 26, D, S.RotateAngleAxis(R.FRandRange(-22, 22), D), R.FRandRange(66, 82), L, bFar ? 3 : 7, Rad(FMath::Lerp(34.0, 104.0, K)), R.FRandRange(0.22f, 0.5f), C, 5, 18);
	}
	const int32 From = M.V.Num();
	const FVector Q[4] = { Path[2], FVector(38, 0, H + 14), FVector(64, 0, H - 12), FVector(68, 0, H - 84) };
	const double Qr[4] = { 4, 3.5, 3, 2.4 };
	M.Paint(Hex(0x8FA03A), 0.6f);
	M.Tube(Q, Qr, 4, true);
	BananaBunch(M, FVector(66, 0, H - 22), 1.35, bFar ? 2 : 4, bFar);
	M.Paint(Hex(0x7E1F45), 0.4f);
	M.Blob(FVector(68, 0, H - 98), FVector(8, 8, 15), bFar ? 0 : 1);
	for (int32 I = From; I < M.V.Num(); ++I) M.V[I].UV.X = 6;
}

void MsfModel::Pineapple(FMsfMesh& M, int32 Seed, bool bFar)
{
	FRandomStream R(Seed);
	const int32 NF = bFar ? 7 : 18;
	for (int32 I = 0; I < NF; ++I)
	{
		const double K = double(I) / NF, A = I * Golden, U = Rad(FMath::Lerp(74.0, 24.0, K));
		const FVector D = Pol(A, FMath::Cos(U), FMath::Sin(U)), S = Pol(A + UE_DOUBLE_HALF_PI, 1);
		Leaf(M, Pol(A, 4), D, S, { R.FRandRange(48, 66), 4.4, Rad(38), bFar ? 1 : 3, 0.5, false, false, 0.35 }, Hex(0x5C8648), I % 3 ? Hex(0x9DB86A) : Hex(0xC2603E), R);
	}
	M.Paint(Hex(0x8A9A4A), 0.7f);
	M.Beam(FVector::ZeroVector, FVector(0, 0, 30), 4, 4);
	PineFruit(M, FVector(0, 0, 29), 1.25, bFar);
}

void MsfModel::FruitTree(FMsfMesh& M, int32 Seed, int32 Kind, bool bFar)
{
	FRandomStream R(Seed);
	static const uint32 Bark[3] = { 0x7A5C49, 0x86695A, 0x7C6449 };
	M.Paint(Hex(Bark[Kind]), 0.95f, 0, GEcorce);
	const FVector P[4] = { FVector(0, 0, -20), FVector(6, 0, 90), FVector(-4, 8, 190), FVector(0, 0, 330) };
	const double Q[4] = { 40, 26, 23, 16 };
	M.Tube(P, Q, bFar ? 5 : 11, false);
	static const EFeuille Cell[3] = { EFeuille::Mangue, EFeuille::Letchi, EFeuille::Jacquier };
	const FLinearColor Lo[3] = { Teinte(0.36, 0.42, 0.30), Teinte(0.34, 0.42, 0.30), Teinte(0.36, 0.40, 0.28) }, Hi[3] = { Teinte(0.62, 0.60, 0.40), Teinte(0.56, 0.58, 0.38), Teinte(0.66, 0.60, 0.38) };
	struct FBall { FVector C; double R; };
	TArray<FBall> Balls;
	const int32 NB = bFar ? 4 : 9;
	for (int32 I = 0; I < NB; ++I)
	{
		const double A = I * Golden + Seed, D = I == 0 ? 0 : R.FRandRange(150, 235), Z = I == 0 ? 520 : R.FRandRange(350, 470), Rb = R.FRandRange(140, 195) * (bFar ? 1.30 : 1);
		if (!bFar && I && I < 7) { M.Paint(Hex(Bark[Kind]), 0.95f, 0, GEcorce); Limb(M, FVector(0, 0, 190), Pol(A, D * 0.8, Z - 30), 11, 5); }
		Crown(M, Pol(A, D, Z), FVector(Rb, Rb, Rb * 0.80), { Cell[Kind], Lo[Kind], Hi[Kind], bFar ? 235.0 : 132.0, bFar ? 11 : 27 }, R, bFar, 9);
		Balls.Add({ Pol(A, D, Z), Rb });
	}
	// Les fruits pendent au bord du feuillage, la ou on les voit.
	const int32 Fruits = M.V.Num();
	static const int32 Near[3] = { 100, 76, 16 }, Away[3] = { 20, 22, 6 };
	for (int32 I = 0; I < (bFar ? Away[Kind] : Near[Kind]); ++I)
	{
		const int32 F0 = M.V.Num();
		if (Kind == 2)
		{
			// Jacques : gros fruits poses contre le tronc et les charpentieres
			const double A = I * Golden + Seed, Z = 78 + 230.0 * FMath::Frac(I * 0.618), K = R.FRandRange(0.8f, 1.25f);
			const FVector C = Pol(A, 34 + 0.10 * Z, Z);
			M.Paint(White(), 0.85f);
			M.Blob(C, FVector(19, 19, 29) * K, bFar ? 0 : 2, 0.10, Seed + I);
			M.Shade(F0, Z - 28, Z + 28, Hex(0xC2AC3C), Hex(0x8A9A34));
			if (!bFar) { M.Paint(Hex(0x7E8F3A), 0.8f); M.Beam(C + FVector(0, 0, 26 * K), Pol(A, 12, Z + 52), 4, 4); }
			continue;
		}
		const FBall& B = Balls[I % NB];
		const double A = FMath::Atan2(B.C.Y, B.C.X) + (I % NB == 0 ? I * Golden : R.FRandRange(-1.35f, 1.35f)), El = Kind == 0 ? R.FRandRange(-0.75f, 0.10f) : R.FRandRange(-0.50f, 0.95f);
		const FVector N = Pol(A, FMath::Cos(El), FMath::Sin(El)), O = B.C + N * FVector(B.R, B.R, B.R * 0.80) * (bFar ? 1.0 : 1.12);
		if (Kind == 0)
		{
			const FVector C = O - FVector(0, 0, bFar ? 10 : R.FRandRange(14, 46));
			M.Paint(White(), 0.4f);
			M.Blob(C, FVector(13, 12, 17) * (bFar ? 1.9 : R.FRandRange(0.9f, 1.2f)), bFar ? 0 : 1);
			M.Shade(F0, C.Z - 14, C.Z + 14, Hex(0xF7AE1E), I % 3 ? Hex(0xDB3A1A) : Hex(0xA8B436));
			if (!bFar) { M.Paint(Hex(0x7E8F3A), 0.7f); M.Beam(C + FVector(0, 0, 14), C - Pol(A, 34) + FVector(0, 0, 78), 1.8, 1.8); }
		}
		else if (bFar) { M.Paint(I % 2 ? Hex(0xD22C48) : Hex(0xE4566C), 0.7f); M.Blob(O, FVector(27, 27, 24), 0); }
		else
		{
			// Letchis : en grappes rouges
			for (int32 K = 0; K < 10; ++K)
			{
				M.Paint(K % 4 == 0 ? Hex(0xEE7A86) : K % 3 ? Hex(0xD22C48) : Hex(0xB81F3E), 0.7f);
				M.Blob(O + FVector(R.FRandRange(-15, 15), R.FRandRange(-15, 15), R.FRandRange(-18, 9)), FVector(R.FRandRange(6.2f, 7.8f)), 1, 0.06, I * 10 + K);
			}
		}
	}
	for (int32 J = Fruits; J < M.V.Num(); ++J) M.V[J].UV.X = Kind == 2 ? 1.5 : 10;
}

void MsfModel::Papaya(FMsfMesh& M, int32 Seed, bool bFar)
{
	FRandomStream R(Seed);
	const double H = R.FRandRange(330, 430);
	const FVector P[3] = { FVector(0, 0, -15), FVector(5, 0, H * 0.5), FVector(0, 0, H) };
	const double Q[3] = { 13, 10, 8 };
	M.Paint(Hex(0xA59A78), 0.85f, 0, GStipe);
	M.Tube(P, Q, bFar ? 4 : 9, false);
	M.Sway(0, 0, H, 8);
	for (int32 I = 0; I < (bFar ? 6 : 14); ++I)
	{
		const double A = I * Golden, U = Rad(R.FRandRange(-8, 62)), L = R.FRandRange(75, 115);
		const FVector D = Pol(A, FMath::Cos(U), FMath::Sin(U)), O = P[2] + D * L, S = Pol(A + UE_DOUBLE_HALF_PI, 1), F = (Pol(A, 1) - FVector(0, 0, 0.35)).GetSafeNormal(), Up = FVector::CrossProduct(F, S);
		const int32 From = M.V.Num();
		M.Paint(Hex(0xB5BE62), 0.6f, 0.2f);
		M.Beam(P[2], O, 2.4, 2.4);
		for (int32 J = -3; J <= 3; ++J)
		{
			const double B = J * 0.62, Lb = (62 - 6 * FMath::Abs(J));
			const FVector T = F * FMath::Cos(B) + S * FMath::Sin(B), W = S * FMath::Cos(B) - F * FMath::Sin(B);
			M.Paint(Mix(Hex(0x5E9430), Hex(0x8DB845), R.FRand()), 0.55f, 0.6f);
			M.Quad(O, O + T * Lb * 0.55 - W * 11 - Up * 3, O + T * Lb - Up * 13, O + T * Lb * 0.55 + W * 11 - Up * 3, Up);
		}
		Flutter(M, From, P[2], L + 60, 8, 12);
	}
	const int32 F0 = M.V.Num();
	for (int32 I = 0; I < (bFar ? 4 : 13); ++I)
	{
		const double Z = H - 14 - I * 7.5;
		const int32 From = M.V.Num();
		M.Paint(White(), 0.5f);
		M.Blob(Pol(I * Golden, 16, Z), FVector(11, 11, 19), bFar ? 0 : 1, 0.05, I, false);
		M.Shade(From, Z - 16, Z + 16, I > 5 ? Hex(0xF2A01E) : Hex(0xC9B833), I > 5 ? Hex(0xE8C22E) : Hex(0x7FA035));
	}
	for (int32 J = F0; J < M.V.Num(); ++J) M.V[J].UV.X = 8;
}

void MsfModel::Flamboyant(FMsfMesh& M, int32 Seed, bool bFar)
{
	FRandomStream R(Seed);
	M.Paint(Hex(0x94796A), 0.95f, 0, GEcorce);
	const FVector P[3] = { FVector(0, 0, -20), FVector(-8, 6, 110), FVector(4, 0, 220) };
	const double Q[3] = { 42, 27, 24 };
	M.Tube(P, Q, bFar ? 5 : 11, false);
	const int32 NB = bFar ? 5 : 13;
	for (int32 I = 0; I < NB; ++I)
	{
		const double A = I * Golden + Seed, D = I == 0 ? 0 : (bFar ? 300 : 150 + 300 * FMath::Sqrt(double(I) / NB)), Z = 520 - 95 * FMath::Square(D / 450) + R.FRandRange(-20, 20), Rb = R.FRandRange(140, 190) * (bFar ? 1.4 : 1);
		if (!bFar && I < 10) { M.Paint(Hex(0x94796A), 0.95f, 0, GEcorce); Limb(M, FVector(0, 0, 200), Pol(A, D * 0.9, Z - 22), 13, 4.5); }
		// Ombrelle plate : feuilles de fougere dessous, fleurs rouges dessus
		Crown(M, Pol(A, D, Z), FVector(Rb, Rb, Rb * 0.34), { EFeuille::Flamboyant, Teinte(0.50, 0.52, 0.40), Teinte(0.60, 0.60, 0.44), bFar ? 170.0 : 104.0, bFar ? 20 : 42, 0.16, 0.06, EFeuille::FlamboyantFleur, -0.70, 0 }, R, bFar, 11);
	}
}

void MsfModel::Ravenala(FMsfMesh& M, int32 Seed, bool bFar)
{
	FRandomStream R(Seed);
	const double H = R.FRandRange(120, 330);
	M.Paint(Hex(0x9C8A6E), 0.9f, 0, GEcorce);
	const FVector P[2] = { FVector(0, 0, -15), FVector(0, 0, H) };
	const double Q[2] = { 19, 15 };
	M.Tube(P, Q, bFar ? 4 : 9, false);
	const int32 NF = bFar ? 9 : 17;
	for (int32 I = 0; I < NF; ++I)
	{
		const double B = Rad(FMath::Lerp(-80.0, 80.0, double(I) / (NF - 1)));
		const FVector D(0, FMath::Sin(B), FMath::Cos(B)), S(0, FMath::Cos(B), -FMath::Sin(B)), O = P[1] + D * R.FRandRange(205, 245) + FVector(R.FRandRange(-6, 6), 0, 0);
		const int32 From = M.V.Num();
		M.Paint(I % 2 ? Hex(0xB2BC62) : Hex(0x9AAA50), 0.6f);
		M.Beam(P[1] - FVector(0, 0, 20), O, 8, 6, FVector::ForwardVector);
		const double V = R.FRandRange(0.84f, 1.12f);
		Flutter(M, From, P[1], 430, 0, 22);
		// L'eventail est plat : chaque limbe pivote un peu sur sa tige
		Blade(M, EFeuille::Bananier, O - D * 6, D, S.RotateAngleAxis(R.FRandRange(-34, 34), D), R.FRandRange(64, 80), R.FRandRange(185, 225), bFar ? 2 : 5, Rad(R.FRandRange(14, 40)), 0.26, Teinte(0.46 * V, 0.50 * V, 0.38 * V, 0.72), 9, 14);
	}
}

void MsfModel::Jungle(FMsfMesh& M, int32 Seed, bool bFar)
{
	static const EFeuille Cell[4] = { EFeuille::Jungle, EFeuille::Grande, EFeuille::Letchi, EFeuille::Jacquier };
	static const FLinearColor Lo[4] = { Teinte(0.34, 0.40, 0.28), Teinte(0.34, 0.42, 0.34), Teinte(0.36, 0.40, 0.24), Teinte(0.40, 0.40, 0.24) }, Hi[4] = { Teinte(0.60, 0.60, 0.42), Teinte(0.52, 0.60, 0.46), Teinte(0.72, 0.62, 0.36), Teinte(0.78, 0.62, 0.32) };
	FRandomStream R(Seed);
	const double H = R.FRandRange(560, 980);
	M.Paint(Hex(0x8A7262), 0.95f, 0, GEcorce);
	const FVector P[3] = { FVector(0, 0, -40), FVector(12, 0, H * 0.5), FVector(0, 10, H * 0.85) };
	const double Q[3] = { 27, 17, 10 };
	M.Tube(P, Q, bFar ? 3 : 8, false);
	const int32 NB = bFar ? 2 : 6;
	for (int32 I = 0; I < NB; ++I)
	{
		const double A = I * Golden + Seed, D = I ? R.FRandRange(90, 200) : 0, Z = H * (I ? R.FRandRange(0.66f, 0.95f) : 1.02f), Rb = R.FRandRange(150, 235) * (bFar ? 1.42 : 1);
		if (!bFar && I) { M.Paint(Hex(0x8A7262), 0.95f, 0, GEcorce); Limb(M, FVector(6, 4, H * 0.55), Pol(A, D * 0.8, Z - 20), 9, 4, 5); }
		Crown(M, Pol(A, bFar ? D * 0.6 : D, Z), FVector(Rb, Rb, Rb * R.FRandRange(0.66f, 0.9f)), { Cell[Seed % 4], Lo[Seed % 4], Hi[Seed % 4], bFar ? 330.0 : 178.0, bFar ? 9 : 24 }, R, bFar, 12);
	}
}

void MsfModel::Bush(FMsfMesh& M, int32 Kind, bool bFar)
{
	static const EFeuille Cell[4] = { EFeuille::Buisson, EFeuille::Buisson, EFeuille::Bougainvillee, EFeuille::Jungle };
	static const FLinearColor Lo[4] = { Teinte(0.38, 0.42, 0.30), Teinte(0.36, 0.42, 0.30), Teinte(0.42, 0.40, 0.40), Teinte(0.56, 0.42, 0.20) }, Hi[4] = { Teinte(0.62, 0.60, 0.40), Teinte(0.54, 0.58, 0.40), Teinte(0.54, 0.50, 0.50), Teinte(1.05, 0.66, 0.26) };
	static const uint32 Fl[4] = { 0xF3E6C8, 0xE8281E, 0xF26AAE, 0xE8641E };
	FRandomStream R(Kind * 77 + 5);
	const int32 NB = bFar ? 1 : 4;
	for (int32 I = 0; I < NB; ++I)
	{
		const double Rb = bFar ? 88 : R.FRandRange(50, 74), Z = Rb * 0.62 + (I == 0 ? 22 : 0);
		const FVector C = Pol(I * Golden, I ? 48 : 0, Z);
		Crown(M, C, FVector(Rb, Rb, Rb * 0.84), { Cell[Kind], Lo[Kind], Hi[Kind], bFar ? 118.0 : 74.0, bFar ? 10 : 17, 0.6, 0.0, EFeuille::Herbe, -0.35 }, R, bFar, 0);
		if (!bFar && Kind < 2) for (int32 J = 0; J < 7; ++J)
		{
			const double U = Rad(R.FRandRange(8, 80));
			const FVector N = Pol(J * Golden + I, FMath::Cos(U), FMath::Sin(U));
			Star(M, C + N * FVector(Rb, Rb, Rb * 0.84) * 1.16, N, Kind == 0 ? 6 : 10, Hex(Fl[Kind]));
		}
	}
	for (FMsfMesh::FVert& V : M.V) V.UV.X = 0.05f * V.P.Z;
}

void MsfModel::Cane(FMsfMesh& M, int32 Seed, bool bFar)
{
	FRandomStream R(Seed);
	for (int32 I = 0; I < (bFar ? 0 : 8); ++I)
	{
		const FVector B = Pol(I * Golden, R.FRandRange(6, 46)), T = B + FVector(R.FRandRange(-28, 28), R.FRandRange(-28, 28), R.FRandRange(190, 260));
		M.Paint(I % 3 ? Hex(0xB9B24C) : Hex(0x9A5E52), 0.6f, 0.1f, GPaille);
		M.Beam(B, T, 3.6, 3.6);
		if (I % 2 == 0) { M.Paint(Hex(0xEBDCC0), 0.8f, 0.7f); M.Spindle(T + FVector(0, 0, 40), T + FVector(R.FRandRange(-12, 12), 6, 122), 8, 4); }
	}
	for (int32 I = 0; I < (bFar ? 2 : 5); ++I)
	{
		const double A = I * (bFar ? 1.57 : 0.63) + Seed, V = R.FRandRange(0.86f, 1.12f);
		const FVector S = Pol(A, 1), O = Pol(A + UE_DOUBLE_HALF_PI, bFar ? 0 : R.FRandRange(-26, 26), I % 2 ? 60 : -8);
		M.Glow = 0.8f;
		M.Card(O, FVector(0, 0, 1), S, FVector(0, 0, 1) + Pol(A + 1.5, 0.4), Teinte(0.66 * V, 0.58 * V, 0.44 * V, 0.55), { EFeuille::Herbe, 210, R.FRandRange(250, 300), bFar ? 1 : 3, Rad(R.FRandRange(-14, 14)), 0, 0.6, 1.7, I % 2 == 0 });
	}
	M.Sway(0, 0, 320, 26);
}

void MsfModel::Agave(FMsfMesh& M, int32 Seed)
{
	FRandomStream R(Seed);
	for (int32 I = 0; I < 18; ++I)
	{
		const double K = I / 18.0, A = I * Golden, U = Rad(FMath::Lerp(78.0, 16.0, K));
		Leaf(M, Pol(A, 6), Pol(A, FMath::Cos(U), FMath::Sin(U)), Pol(A + UE_DOUBLE_HALF_PI, 1), { R.FRandRange(82, 112), 10, Rad(20), 4, -0.35, false, false, 0.35 }, Hex(0x6E9A86), Hex(0xB9C98A), R);
	}
	if (Seed % 2)
	{
		M.Paint(Hex(0x9CA65A), 0.7f);
		M.Beam(FVector::ZeroVector, FVector(6, 0, 390), 7, 7);
		for (int32 I = 0; I < 9; ++I)
		{
			const FVector O(6, 0, 250 + I * 16), T = O + Pol(I * Golden, 58 - I * 4.5, 14);
			M.Paint(Hex(0x9CA65A), 0.7f); M.Beam(O, T, 2.5, 2.5);
			M.Paint(Hex(0xF2B12A), 0.7f, 0.2f); M.Blob(T, FVector(13, 13, 7), 0);
		}
		M.Sway(0, 100, 390, 6);
	}
}

void MsfModel::Grass(FMsfMesh& M, int32 Seed)
{
	FRandomStream R(Seed);
	// Seed 1 a 3 : herbe verte ; 4 : herbe seche a epis
	const bool bDry = Seed > 3;
	for (int32 I = 0; I < 3; ++I)
	{
		const double A = I * 1.05 + Seed, W = R.FRandRange(62, 92), V = R.FRandRange(0.86f, 1.14f);
		M.Glow = 0.85f;
		M.Card(Pol(A + UE_DOUBLE_HALF_PI, R.FRandRange(-9, 9), -5), FVector(Pol(A + UE_DOUBLE_HALF_PI, R.FRandRange(-0.22f, 0.22f), 1)), Pol(A, 1), FVector::UpVector, bDry ? Teinte(0.50 * V, 0.48 * V, 0.44 * V, 0.50) : Teinte(0.60 * V, 0.56 * V, 0.34 * V, 0.45), { bDry ? EFeuille::HerbeSeche : EFeuille::Herbe, W, R.FRandRange(40, 64) * (bDry ? 1.35 : 1.0), 1, 0, 0, 0.92, 2.1, I % 2 == 0 });
	}
	M.Sway(0, 0, 60, 9);
}

void MsfModel::Boulder(FMsfMesh& M, int32 Seed, bool bGranite, bool bFar)
{
	FRandomStream R(Seed);
	const int32 NB = bGranite ? 3 : 1;
	for (int32 I = 0; I < NB; ++I)
	{
		const double S = I ? R.FRandRange(0.5f, 0.8f) : 1;
		const FVector C = I ? Pol(I * Golden + Seed, 95, 25) : FVector(0, 0, 40), Q = bGranite ? FVector(95, 75, 120) * S : FVector(100, 85, 72);
		const int32 From = M.V.Num(), FromT = M.T.Num();
		M.Paint(White(), 0.86f, 0, GPierre);
		M.Blob(C, Q, bFar ? 1 : 3, bGranite ? 0.26 : 0.46, Seed * 5 + I, false);
		// Pans casses et creux : la pierre n'est pas une boule
		for (int32 J = From; J < M.V.Num(); ++J)
		{
			FVector3f& V = M.V[J].P;
			FVector D = FVector(V) - C;
			for (int32 K = 0; K < 5; ++K)
			{
				const FVector N = FVector(FMath::Sin(K * 2.1 + Seed), FMath::Cos(K * 3.7 + Seed * 2), 0.3 + 0.7 * FMath::Sin(K * 1.3 + Seed)).GetSafeNormal();
				const double Lim = (bGranite ? 0.86 : 0.70) * Q.GetMin(), E = (D | N) - Lim;
				if (E > 0) D -= N * E * (bGranite ? 0.55 : 0.85);
			}
			D *= 1 + 0.10 * FMath::PerlinNoise3D(D * 0.045 + FVector(Seed * 3.1, I * 7.7, 0));
			V = FVector3f(C + D);
		}
		M.Soften(From, FromT);
		if (bGranite) M.Shade(From, -20, 150, Hex(0xA88474), Hex(0xEBC9B0));
		else M.Shade(From, -20, 110, Hex(0x3A302C), Hex(0x8A766A));
	}
}

void MsfModel::House(FMsfMesh& M, int32 Variant)
{
	const FGrain Gr(M, GPlanche);
	static const uint32 Wall[5] = { 0x3FB8AE, 0xF0BE4A, 0xE8785A, 0xF3E4C4, 0x5FA3B5 }, Trim[5] = { 0xF7EFDC, 0xF7EFDC, 0xF7EFDC, 0x2A8C94, 0xF7EFDC }, Shut[5] = { 0xE0672A, 0x2A7F86, 0x2E6A72, 0xD9582A, 0xF0B53A }, Roof[5] = { 0xB4442C, 0x9C3F2C, 0x7FA5A0, 0xB4442C, 0xC75B36 };
	const FLinearColor W = Hex(Wall[Variant % 5]), T = Hex(Trim[Variant % 5]), S = Hex(Shut[Variant % 5]), Rf = Hex(Roof[Variant % 5]);
	const double HX = 260, HY = 390, Z0 = 48, Z1 = Z0 + 275, Ver = 185;
	M.Paint(Hex(0xA89684), 0.9f, 0, GPierre);
	for (int32 I = -1; I <= 1; ++I) for (int32 J = -2; J <= 2; ++J) M.Box(FVector(I * 240 + 90, J * 185, 14), FVector(34, 34, 76));
	M.Paint(Hex(0x9A7048), 0.8f);
	M.Box(FVector(Ver / 2, 0, Z0), FVector(2 * HX + Ver + 20, 2 * HY + 20, 12));
	M.Paint(W, 0.8f);
	for (int32 I = 0; I < 26; ++I)
	{
		// Bardage de planches : deux nuances alternees.
		const double Z = Z0 + 6 + I * 10.4;
		M.Paint(W * (I % 2 ? 1.f : 0.86f), 0.8f);
		M.Box(FVector(0, 0, Z + 5), FVector(2 * HX, 2 * HY, 10.4));
	}
	auto Opening = [&](double Y, double Wd, double Ht, double Zb, bool bDoor)
	{
		M.Paint(T, 0.7f); M.Box(FVector(HX + 2, Y, Zb + Ht / 2), FVector(8, Wd + 20, Ht + 18));
		M.Paint(bDoor ? S : Hex(0x3A2A24), 0.6f); M.Box(FVector(HX + 5, Y, Zb + Ht / 2), FVector(8, Wd, Ht));
		if (bDoor) return;
		for (int32 Sd = -1; Sd <= 1; Sd += 2)
			for (int32 I = 0; I < 8; ++I) { M.Paint(S * (I % 2 ? 1.f : 0.82f), 0.7f); M.Box(FVector(HX + 9, Y + Sd * (Wd * 0.75 + 12), Zb + (I + 0.5) * Ht / 8), FVector(7, Wd * 0.5, Ht / 8)); }
	};
	Opening(0, 95, 205, Z0 + 8, true);
	Opening(-235, 92, 120, Z0 + 92, false);
	Opening(235, 92, 120, Z0 + 92, false);
	// Toit a quatre pans, puis toit de la varangue
	const double Ex = HX + 45, Ey = HY + 50, Zr = Z1 + 205, Ry = HY - 210;
	const FLinearColor RC[2] = { Rf, Rf * 0.80f };
	Slope(M, FVector(Ex, -Ey, Z1), FVector(Ex, Ey, Z1), FVector(0, Ry, Zr), FVector(0, -Ry, Zr), 28, RC, FVector(1, 0, 1), 0.45f);
	Slope(M, FVector(-Ex, -Ey, Z1), FVector(-Ex, Ey, Z1), FVector(0, Ry, Zr), FVector(0, -Ry, Zr), 28, RC, FVector(-1, 0, 1), 0.45f);
	Slope(M, FVector(-Ex, Ey, Z1), FVector(Ex, Ey, Z1), FVector(0, Ry, Zr), FVector(0, Ry, Zr), 18, RC, FVector(0, 1, 1), 0.45f);
	Slope(M, FVector(-Ex, -Ey, Z1), FVector(Ex, -Ey, Z1), FVector(0, -Ry, Zr), FVector(0, -Ry, Zr), 18, RC, FVector(0, -1, 1), 0.45f);
	const double Vx = HX + Ver + 30, Zv = Z1 - 48;
	Slope(M, FVector(Vx, -Ey + 20, Zv), FVector(Vx, Ey - 20, Zv), FVector(HX, Ey - 20, Z1 + 12), FVector(HX, -Ey + 20, Z1 + 12), 27, RC, FVector(0.3, 0, 1), 0.45f);
	M.Paint(T, 0.7f);
	M.Box(FVector(Vx - 4, 0, Zv - 7), FVector(7, 2 * Ey - 40, 15));
	for (int32 I = 0; I < 56; ++I)
	{
		// Lambrequins
		const double Y = -Ey + 28 + I * (2 * Ey - 56) / 56, Dy = (2 * Ey - 56) / 56;
		M.Paint(I % 2 ? T : Mix(T, S, 0.55), 0.7f);
		M.Face(FVector(Vx, Y, Zv - 13), FVector(Vx, Y + Dy, Zv - 13), FVector(Vx, Y + Dy / 2, Zv - 34), FVector::ForwardVector);
	}
	M.Paint(T, 0.7f);
	for (int32 I = -2; I <= 2; ++I) M.Box(FVector(HX + Ver, I * 190, Z0 + 112), FVector(12, 12, 228));
	for (int32 I = 0; I < 36; ++I)
	{
		const double Y = -380 + I * 21.7;
		if (FMath::Abs(Y) < 70) continue;
		M.Box(FVector(HX + Ver, Y, Z0 + 46), FVector(4, 5, 78));
	}
	for (int32 Sd = -1; Sd <= 1; Sd += 2) { M.Paint(S, 0.6f); M.Box(FVector(HX + Ver, Sd * 228, Z0 + 90), FVector(9, 304, 8)); }
	M.Paint(Hex(0xA89684), 0.9f, 0, GPierre);
	for (int32 I = 0; I < 3; ++I) M.Box(FVector(HX + Ver + 22 + I * 26, 0, Z0 - 14 - I * 16), FVector(30, 140, 16));
	for (int32 I = 0; I < 6; ++I)
	{
		// Pots fleuris le long de la varangue
		const FVector P(HX + Ver - 26, (I - 2.5) * 128 + (I < 3 ? -20 : 20), Z0 + 6);
		static const FVector2D Pot[3] = { {9, 0}, {13, 20}, {14, 24} };
		M.Paint(Hex(0xC8643A), 0.8f, 0, GCrepi); M.Lathe(Pot, 8, false, P);
		M.Paint(Hex(0x5E8F34), 0.7f, 0, Lisse); M.Blob(P + FVector(0, 0, 34), FVector(19, 19, 15), 1, 0.5, I);
		for (int32 J = 0; J < 6; ++J) { const FVector N = Pol(J * 1.1, 0.7, 0.7); Star(M, P + FVector(0, 0, 34) + N * 19, N, 6, I % 2 ? Hex(0xE8281E) : Hex(0xF26AAE)); }
	}
}

void MsfModel::Stall(FMsfMesh& M, int32 Variant)
{
	const FGrain Gr(M, GBois);
	static const TCHAR* Names[6] = { TEXT("MANGUES"), TEXT("COCO"), TEXT("LETCHIS"), TEXT("ANANAS"), TEXT("PAPAYES"), TEXT("BANANES") };
	static const uint32 Cols[6] = { 0xE0672A, 0x1F8A90, 0xC92A45, 0xE3A72F, 0x6B8A2A, 0xD94F1E };
	static const int32 Mix_[6][4] = { {Mangue, Mangue, Passion, Papaye}, {Coco, Coco, Pasteque, Mangue}, {Letchi, Letchi, Pitaya, Orange_}, {Ananas_, Mangue, Ananas_, Passion}, {Papaye, Papaye, Pitaya, Coco}, {Mangue, Pasteque, Letchi, Ananas_} };
	const int32 V = Variant % 6;
	const FLinearColor C = Hex(Cols[V]);
	FRandomStream R(Variant * 13 + 3);
	const double HY = 210;
	for (int32 I = 0; I < 14; ++I) { M.Paint(I % 2 ? Creme : C, 0.7f); M.Box(FVector(46, -HY + (I + 0.5) * 30, 43), FVector(5, 30, 86)); }
	M.Paint(Hex(0x9A6B42), 0.8f);
	M.Box(FVector(0, 0, 88), FVector(108, 2 * HY + 16, 6));
	for (int32 Sd = -1; Sd <= 1; Sd += 2) { M.Box(FVector(0, Sd * HY, 43), FVector(92, 5, 86)); }
	// Cageots inclines remplis de fruits
	for (int32 K = 0; K < 4; ++K)
	{
		const FTransform Keep = M.Xf;
		M.Xf = FTransform(FRotator(-17, 0, 0), FVector(4, -HY + 54 + K * 104, 107)) * Keep;
		M.Paint(Hex(0xC79A62), 0.85f);
		M.Box(FVector(0, 0, -2), FVector(88, 94, 3));
		for (int32 Sd = -1; Sd <= 1; Sd += 2) { M.Box(FVector(Sd * 44, 0, 6), FVector(3, 94, 15)); M.Box(FVector(0, Sd * 47, 6), FVector(88, 3, 15)); }
		const int32 F = Mix_[V][K];
		const double Sp = F == Letchi ? 10 : F == Passion || F == Orange_ ? 13 : F == Coco ? 23 : F == Pasteque ? 32 : F == Papaye ? 20 : F == Ananas_ ? 21 : 17;
		for (double X = -44 + Sp * 0.6; X < 42; X += Sp)
			for (double Y = -46 + Sp * 0.6; Y < 44; Y += Sp)
				Fruit(M, F, FVector(X + R.FRandRange(-2, 2), Y + R.FRandRange(-2, 2), Sp * 0.45 + R.FRandRange(0, 5)), R);
		if (F != Ananas_ && F != Pasteque)
			for (double X = -44 + Sp * 1.2; X < 34; X += Sp) for (double Y = -46 + Sp * 1.2; Y < 36; Y += Sp) Fruit(M, F, FVector(X, Y, Sp * 0.45 + Sp * 0.62), R);
		M.Xf = Keep;
	}
	M.Paint(Hex(0x7A5234), 0.85f);
	for (int32 I = -1; I <= 1; I += 2) for (int32 J = -1; J <= 1; J += 2) M.Box(FVector(I * 50, J * (HY + 6), I > 0 ? 112 : 132), FVector(8, 8, I > 0 ? 224 : 264));
	// Auvent raye
	const FLinearColor Aw[2] = { C, Creme };
	const FVector A(112, -HY - 26, 206), B(112, HY + 26, 206), D(-66, -HY - 26, 268), E(-66, HY + 26, 268);
	Slope(M, A, B, E, D, 14, Aw, FVector(0.3, 0, 1), 0.8f, GToile);
	for (int32 I = 0; I < 14; ++I)
	{
		const double Dy = (2 * HY + 52) / 14, Y = -HY - 26 + I * Dy;
		M.Paint(Aw[I % 2], 0.8f, 0, GToile);
		for (int32 J = 0; J < 4; ++J)
		{
			auto Z = [&](int32 Q) { return 206 - 17 - 9 * FMath::Sin(UE_DOUBLE_PI * Q / 4); };
			M.Quad(FVector(112, Y + J * Dy / 4, 206), FVector(112, Y + (J + 1) * Dy / 4, 206), FVector(113, Y + (J + 1) * Dy / 4, Z(J + 1)), FVector(113, Y + J * Dy / 4, Z(J)), FVector::ForwardVector);
		}
	}
	M.Paint(Hex(0x4A2F20), 0.8f); M.Box(FVector(-40, 0, 300), FVector(7, 330, 64));
	M.Paint(Creme, 0.7f); M.Text(Names[V], FVector(-34, 0, 300), FVector(0, -1, 0), FVector(0, 0, 1), 36, 7, 4);
	for (int32 I = 0; I < 3; ++I) BananaBunch(M, FVector(74, (I - 1) * 150, 196), 1.15, 3, false);
	// Au sol : caisses, pasteques, cocos
	for (int32 K = 0; K < 2; ++K)
	{
		const double Y = (K ? 1 : -1) * (HY - 70);
		M.Paint(Hex(0xB98A54), 0.85f); M.Box(FVector(104, Y, 14), FVector(62, 96, 28));
		for (int32 I = 0; I < 8; ++I) Fruit(M, K ? Coco : Ananas_, FVector(88 + (I % 2) * 30, Y - 34 + (I / 2) * 23, 37), R);
	}
	// Une moitie de pasteque : ecorce rayee, lisere creme, chair rouge et pepins
	static const FVector2D Rind[7] = { {0.1, -19}, {7.3, -17.5}, {13.4, -13.4}, {17.5, -7.2}, {19, -1.6}, {19, 0}, {18.3, 0.3} }, Pale[2] = { {18.3, 0.3}, {16.6, 0.4} }, Flesh[4] = { {16.6, 0.4}, {11, 0.8}, {5, 1.0}, {0.1, 1.05} };
	const FTransform Keep = M.Xf;
	M.Xf = FTransform(FRotator(-56, 0, 0), FVector(106, 20, 18)) * Keep;
	const int32 Skin = M.V.Num();
	M.Paint(Hex(0x2F6B2C), 0.4f, 0, Lisse); M.Lathe(Rind, 36, false);
	for (int32 I = Skin; I < M.V.Num(); ++I) { const FVector L = M.Xf.InverseTransformPosition(FVector(M.V[I].P)); if (L.Z < 0.2 && FMath::Sin(FMath::Atan2(L.Y, L.X) * 9) > 0.15) M.V[I].C = Hex(0x74A548) * FLinearColor(1, 1, 1, 0.4f); }
	M.Paint(Hex(0xF4EFD0), 0.4f, 0, Lisse); M.Lathe(Pale, 36, false);
	M.Paint(Hex(0xE03A35), 0.35f, 0, Lisse); M.Lathe(Flesh, 36, false);
	M.Paint(Hex(0x2A1A14), 0.3f, 0, Lisse);
	for (int32 I = 0; I < 15; ++I) { const double Tour = I * 2.39996, Loin = 6 + 7 * FMath::Frac(I * 0.618); M.Blob(FVector(FMath::Cos(Tour) * Loin, FMath::Sin(Tour) * Loin, 1.0), FVector(0.95, 0.8, 0.45), 1, 0, 0, false); }
	M.Xf = Keep;
}

void MsfModel::StrawHut(FMsfMesh& M)
{
	const FGrain Gr(M, GBois);
	for (int32 I = 0; I < 7; ++I) { M.Paint(Hex(0x8A6242), 0.9f); Pole(M, Pol(I * UE_DOUBLE_TWO_PI / 7, 265, -20), Pol(I * UE_DOUBLE_TWO_PI / 7 + 0.05, 250, 250), 7); }
	static const FVector2D Tier[2][2] = { {{390, 212}, {150, 372}}, {{205, 342}, {12, 478}} };
	for (int32 T = 0; T < 2; ++T)
		for (int32 I = 0; I < 44; ++I)
		{
			const double A = UE_DOUBLE_TWO_PI * I / 44, A1 = A + UE_DOUBLE_TWO_PI / 44, Dz = (I * 7 % 5) * 3.0;
			M.Paint(Mix(Hex(0xA47C40), Hex(0xE0BE78), (I * 5 % 7) / 6.0), 0.95f, 0, GPaille);
			M.Quad(Pol(A, Tier[T][0].X, Tier[T][0].Y - Dz), Pol(A1, Tier[T][0].X, Tier[T][0].Y - Dz), Pol(A1, Tier[T][1].X, Tier[T][1].Y), Pol(A, Tier[T][1].X, Tier[T][1].Y), Pol(A, 1, 1));
		}
	static const FVector2D Table[4] = { {8, 0}, {8, 70}, {70, 72}, {70, 77} };
	M.Paint(Hex(0xB07A48), 0.7f); M.Lathe(Table, 14, true);
	for (int32 I = 0; I < 4; ++I)
	{
		static const FVector2D Stool[4] = { {14, 0}, {10, 42}, {19, 44}, {19, 49} };
		M.Paint(I % 2 ? Orange : Turquoise, 0.6f); M.Lathe(Stool, 10, true, Pol(I * UE_DOUBLE_HALF_PI + 0.4, 118));
	}
	FRandomStream R(4);
	for (int32 I = 0; I < 5; ++I) Fruit(M, I % 2 ? Coco : Mangue, Pol(I * Golden, 24, 88), R);
}

void MsfModel::BeachBar(FMsfMesh& M)
{
	const FGrain Gr(M, GBois);
	for (int32 I = -1; I <= 1; I += 2) for (int32 J = -1; J <= 1; ++J) { M.Paint(Hex(0x8A6242), 0.9f); Pole(M, FVector(I * 170, J * 280, -20), FVector(I * 165, J * 280, 262), 8); }
	const FLinearColor St[5] = { Hex(0xA47C40), Hex(0xD9B66E), Hex(0xBE9550), Hex(0xE4C684), Hex(0xB1883F) };
	Slope(M, FVector(265, -380, 225), FVector(265, 380, 225), FVector(0, 300, 440), FVector(0, -300, 440), 52, St, FVector(1, 0, 1), 0.95f, GPaille);
	Slope(M, FVector(-265, -380, 225), FVector(-265, 380, 225), FVector(0, 300, 440), FVector(0, -300, 440), 52, St, FVector(-1, 0, 1), 0.95f, GPaille);
	Slope(M, FVector(-265, 380, 225), FVector(265, 380, 225), FVector(0, 300, 440), FVector(0, 300, 440), 26, St, FVector(0, 1, 1), 0.95f, GPaille);
	Slope(M, FVector(-265, -380, 225), FVector(265, -380, 225), FVector(0, -300, 440), FVector(0, -300, 440), 26, St, FVector(0, -1, 1), 0.95f, GPaille);
	const FLinearColor Bd[5] = { Orange, Moutarde, Creme, Turquoise, Petrole };
	for (int32 I = 0; I < 25; ++I) { M.Paint(Bd[I % 5], 0.7f); M.Box(FVector(120, -240 + (I + 0.5) * 19.2, 52), FVector(8, 19.2, 104)); }
	M.Paint(Hex(0x9A6B42), 0.5f); M.Box(FVector(120, 0, 108), FVector(70, 500, 8));
	M.Box(FVector(-150, 0, 150), FVector(28, 460, 5)); M.Box(FVector(-150, 0, 196), FVector(28, 460, 5));
	for (int32 I = 0; I < 30; ++I)
	{
		static const uint32 Bt[6] = { 0x2F7A4A, 0xC8751E, 0xE8D7A8, 0x8A1F2E, 0x3FA0A8, 0xE8B52A };
		static const FVector2D Prof[5] = { {4, 0}, {4, 17}, {1.6, 23}, {1.6, 29}, {0.4, 30} };
		M.Paint(Hex(Bt[I * 5 % 6]), 0.2f, 0, Lisse); M.Lathe(Prof, 6, false, FVector(-150, -210 + (I % 15) * 30, I < 15 ? 153 : 199));
	}
	for (int32 I = 0; I < 5; ++I)
	{
		static const FVector2D Stool[5] = { {17, 0}, {4, 4}, {4, 66}, {18, 68}, {18, 74} };
		M.Paint(I % 2 ? Orange : Moutarde, 0.5f); M.Lathe(Stool, 12, false, FVector(196, (I - 2) * 92, 0));
	}
	FRandomStream R(9);
	for (int32 I = 0; I < 9; ++I) Fruit(M, I % 3 == 0 ? Ananas_ : I % 3 == 1 ? Coco : Mangue, FVector(112 + (I % 2) * 14, -205 + I * 51, 122), R);
	M.Paint(Hex(0x4A2F20), 0.8f); M.Box(FVector(275, 0, 292), FVector(8, 380, 74));
	M.Paint(Creme, 0.7f); M.Text(TEXT("BAR COCO"), FVector(281, 0, 292), FVector(0, -1, 0), FVector(0, 0, 1), 42, 8, 5);
}

void MsfModel::Parasol(FMsfMesh& M, FLinearColor A, FLinearColor B)
{
	const FGrain Gr(M, GToile);
	M.Paint(Hex(0xE9DCC0), 0.6f, 0, GBois); Pole(M, FVector(0, 0, -30), FVector(0, 0, 238), 2.6);
	for (int32 I = 0; I < 12; ++I)
	{
		const double U = UE_DOUBLE_TWO_PI * I / 12, U1 = U + UE_DOUBLE_TWO_PI / 12;
		const FVector Ap(0, 0, 244), P0 = Pol(U, 88, 226), P1 = Pol(U1, 88, 226), Q0 = Pol(U, 150, 192), Q1 = Pol(U1, 150, 192);
		M.Paint(I % 2 ? A : B, 0.8f, 0.12f);
		M.Face(Ap, P0, P1, FVector::UpVector);
		M.Quad(P0, P1, Q1, Q0, FVector::UpVector + Pol(U, 0.4));
		M.Quad(Q0, Q1, Q1 - FVector(0, 0, 15), Q0 - FVector(0, 0, 15), Pol(U + 0.26, 1));
	}
	M.Sway(0, 150, 240, 2);
}

void MsfModel::Towel(FMsfMesh& M, FLinearColor A, FLinearColor B)
{
	const FGrain Gr(M, GToile);
	const FLinearColor C[7] = { A, B, Creme, A, Creme, B, A };
	const double L[8] = { -98, -62, -44, -34, 34, 44, 62, 98 };
	for (int32 I = 0; I < 7; ++I) { M.Paint(C[I], 0.95f); M.Box(FVector((L[I] + L[I + 1]) / 2, 0, 0.6), FVector(L[I + 1] - L[I], 92, 2.4)); }
}

void MsfModel::Lounger(FMsfMesh& M, FLinearColor A, FLinearColor B)
{
	const FGrain Gr(M, GBois);
	for (int32 Sd = -1; Sd <= 1; Sd += 2)
	{
		M.Paint(Hex(0xB07A48), 0.7f);
		M.Beam(FVector(-78, Sd * 33, 88), FVector(74, Sd * 33, 22), 4, 5);
		M.Beam(FVector(60, Sd * 29, 0), FVector(-40, Sd * 29, 62), 4, 5);
		M.Beam(FVector(-62, Sd * 29, 0), FVector(-14, Sd * 29, 58), 4, 5);
	}
	for (int32 I = 0; I < 7; ++I)
	{
		const double Y = -28 + I * 8, Sag[5] = { 90, 54, 30, 24, 30 }, X[5] = { -78, -42, -4, 36, 74 };
		M.Paint(I % 2 ? A : B, 0.9f, 0.1f, GToile);
		for (int32 J = 0; J < 4; ++J) M.Quad(FVector(X[J], Y, Sag[J]), FVector(X[J], Y + 8, Sag[J]), FVector(X[J + 1], Y + 8, Sag[J + 1]), FVector(X[J + 1], Y, Sag[J + 1]), FVector::UpVector);
	}
}

void MsfModel::Surfboard(FMsfMesh& M, FLinearColor A, FLinearColor B)
{
	TArray<TArray<FVector>> R;
	TArray<TArray<FLinearColor>> C;
	for (int32 I = 0; I <= 14; ++I)
	{
		const double T = I / 14.0, W = 27 * FMath::Pow(FMath::Max(0.0004, FMath::Sin(UE_DOUBLE_PI * FMath::Pow(T, 0.85))), 0.5), Z = -18 + T * 238;
		TArray<FVector>& Q = R.AddDefaulted_GetRef();
		TArray<FLinearColor>& D = C.AddDefaulted_GetRef();
		for (int32 J = 0; J < 16; ++J)
		{
			const double U = UE_DOUBLE_TWO_PI * J / 16, Y = FMath::Cos(U);
			Q.Add(FVector(3.6 * FMath::Sin(U) * FMath::Min(1.0, W / 12) + 9 * FMath::Square(T - 0.4), W * Y, Z));
			FLinearColor K = FMath::Abs(Y) < 0.2 ? A : FMath::Abs(Y) < 0.55 ? B : FMath::Abs(Y) < 0.85 ? Creme : A;
			K.A = 0.25f;
			D.Add(K);
		}
	}
	M.Paint(Creme, 0.25f);
	M.Loft(R, false, true, true, &C);
}

void MsfModel::VolleyCourt(FMsfMesh& M)
{
	const FGrain Gr(M, GToile);
	M.Paint(Orange, 0.8f);
	for (int32 Sd = -1; Sd <= 1; Sd += 2) { M.Box(FVector(0, Sd * 400, 1), FVector(1600, 6, 3)); M.Box(FVector(Sd * 800, 0, 1), FVector(6, 800, 3)); }
	for (int32 Sd = -1; Sd <= 1; Sd += 2)
	{
		M.Paint(Moutarde, 0.6f, 0, GBois); Pole(M, FVector(0, Sd * 470, -20), FVector(0, Sd * 470, 262), 6, 8);
		for (int32 I = 0; I < 6; ++I) { M.Paint(I % 2 ? Creme : Orange, 0.8f); M.Box(FVector(0, Sd * 470, 20 + I * 30), FVector(20, 20, 30)); }
		M.Paint(Creme, 0.8f); M.Beam(FVector(0, Sd * 470, 258), FVector(0, Sd * 620, 0), 1.5, 1.5);
	}
	M.Paint(Moutarde, 0.8f);
	M.Box(FVector(0, 0, 243), FVector(2.5, 930, 8)); M.Box(FVector(0, 0, 146), FVector(2, 930, 5));
	M.Paint(Hex(0x4A3A30), 0.9f);
	for (int32 I = 1; I < 9; ++I) M.Box(FVector(0, 0, 146 + I * 10.8), FVector(0.9, 930, 0.9));
	for (int32 I = -42; I <= 42; ++I) M.Box(FVector(0, I * 10.9, 194), FVector(0.9, 0.9, 96));
}

void MsfModel::Workout(FMsfMesh& M)
{
	M.Paint(Orange, 0.4f);
	for (int32 I = 0; I < 3; ++I) Pole(M, FVector(0, I * 190 - 190, -20), FVector(0, I * 190 - 190, 262), 5, 8);
	M.Paint(Hex(0xC9C4BA), 0.3f);
	Pole(M, FVector(0, -196, 242), FVector(0, 6, 242), 2.3, 8); Pole(M, FVector(0, -6, 222), FVector(0, 196, 222), 2.3, 8);
	for (int32 Sd = -1; Sd <= 1; Sd += 2)
	{
		M.Paint(Petrole, 0.4f);
		Pole(M, FVector(200, Sd * 32 + 90, -20), FVector(200, Sd * 32 + 90, 128), 4, 8); Pole(M, FVector(390, Sd * 32 + 90, -20), FVector(390, Sd * 32 + 90, 128), 4, 8);
		M.Paint(Moutarde, 0.35f); Pole(M, FVector(188, Sd * 32 + 90, 128), FVector(402, Sd * 32 + 90, 128), 2.6, 8);
	}
}

void MsfModel::Pirogue(FMsfMesh& M, int32 Variant, bool bSail)
{
	const FGrain Gr(M, GPlanche);
	static const uint32 A[4] = { 0x1F8A90, 0xE0672A, 0xE3A72F, 0xC23A22 }, B[4] = { 0xF3C04A, 0xF4E9D5, 0x1F6F78, 0xF4E9D5 };
	const FLinearColor CA = Hex(A[Variant % 4]), CB = Hex(B[Variant % 4]);
	const int32 N = 14;
	auto Sec = [&](int32 I, double& X, double& W, double& Zb, double& Zt)
	{
		const double T = double(I) / N * 2 - 1;
		X = T * 330; W = 46 * FMath::Pow(FMath::Max(0.0, 1 - T * T), 0.62) + 1; Zb = 26 * T * T * T * T - 22; Zt = 36 + 34 * T * T * T * T;
	};
	for (int32 I = 0; I < N; ++I)
	{
		double X, W, Zb, Zt, X1, W1, Zb1, Zt1;
		Sec(I, X, W, Zb, Zt); Sec(I + 1, X1, W1, Zb1, Zt1);
		for (int32 Sd = -1; Sd <= 1; Sd += 2)
		{
			auto P = [&](double Xx, double Ww, double Z0, double Z1, double K) { return FVector(Xx, Sd * Ww * FMath::Lerp(0.45, 1.0, FMath::Sqrt(K)), FMath::Lerp(Z0, Z1, K)); };
			const double Lv[5] = { 0, 0.4, 0.62, 0.84, 1 };
			const FLinearColor Cc[4] = { CA, CB, CA, Creme };
			for (int32 J = 0; J < 4; ++J) { M.Paint(Cc[J], 0.45f); M.Quad(P(X, W, Zb, Zt, Lv[J]), P(X1, W1, Zb1, Zt1, Lv[J]), P(X1, W1, Zb1, Zt1, Lv[J + 1]), P(X, W, Zb, Zt, Lv[J + 1]), FVector(0, Sd, -0.2)); }
			M.Paint(Hex(0x8A5C38), 0.8f);
			M.Quad(P(X, W * 0.93, Zb, Zt, 1), P(X1, W1 * 0.93, Zb1, Zt1, 1), FVector(X1, 0, Zb1 + 12), FVector(X, 0, Zb + 12), FVector(0, -Sd, 1));
		}
		M.Paint(CA, 0.5f); M.Quad(FVector(X, -W * 0.45, Zb), FVector(X, W * 0.45, Zb), FVector(X1, W1 * 0.45, Zb1), FVector(X1, -W1 * 0.45, Zb1), -FVector::UpVector);
	}
	M.Paint(Hex(0xB07A48), 0.7f);
	for (int32 I = -1; I <= 1; ++I) M.Box(FVector(I * 130, 0, 26), FVector(24, 78, 4));
	for (int32 I = -1; I <= 1; I += 2) M.Beam(FVector(I * 110, -40, 40), FVector(I * 110, 190, 8), 6, 6);
	const FVector F[3] = { FVector(-210, 190, 4), FVector(0, 190, -4), FVector(215, 190, 12) };
	const double Fr[3] = { 6, 12, 5 };
	M.Paint(CB, 0.5f); M.Tube(F, Fr, 7, true);
	if (!bSail) return;
	M.Paint(Hex(0xB07A48), 0.7f); Pole(M, FVector(50, 0, 0), FVector(40, 0, 600), 5); Pole(M, FVector(48, 0, 74), FVector(-300, 40, 96), 4);
	const FLinearColor S[6] = { Orange, Hex(0xE0672A), Moutarde, Creme, Hex(0xE0672A), CA };
	for (int32 I = 0; I < 6; ++I)
	{
		// Voile latine a bandes
		const double T = I / 6.0, T1 = (I + 1) / 6.0;
		auto L = [](double K) { return FMath::Lerp(FVector(46, 2, 90), FVector(40, 2, 590), K); };
		auto Q = [](double K) { return FMath::Lerp(FVector(-292, 42, 108), FVector(40, 2, 590), K) + FVector(0, 26 * FMath::Sin(UE_DOUBLE_PI * K), 0); };
		M.Paint(S[I], 0.85f, 0.18f, GToile);
		const FVector M0 = (L(T) + Q(T)) * 0.5 + FVector(0, 44 * (1 - T), 0), M1 = (L(T1) + Q(T1)) * 0.5 + FVector(0, 44 * (1 - T1), 0);
		M.Quad(L(T), M0, M1, L(T1), FVector(0, 1, 0)); M.Quad(M0, Q(T), Q(T1), M1, FVector(0, 1, 0));
	}
}

void MsfModel::Lighthouse(FMsfMesh& M)
{
	const FGrain Gr(M, GCrepi);
	const FLinearColor C[6] = { Creme, Orange, Creme, Moutarde, Creme, Orange };
	static const FVector2D Base[4] = { {560, -120}, {560, 40}, {480, 60}, {480, 90} };
	M.Paint(Hex(0xB9A68E), 0.9f, 0, GPierre); M.Lathe(Base, 20, true);
	for (int32 I = 0; I < 12; ++I)
	{
		const double Z = 90 + I * 200, R0 = 340 - I * 11.5;
		const FVector2D P[2] = { {R0, Z}, {R0 - 11.5, Z + 200} };
		M.Paint(C[I % 6], 0.7f); M.Lathe(P, 24, false);
	}
	static const FVector2D Gal[5] = { {200, 2480}, {320, 2520}, {320, 2550}, {150, 2555}, {150, 2580} };
	M.Paint(Hex(0x3A2A22), 0.6f); M.Lathe(Gal, 20, true);
	for (int32 I = 0; I < 20; ++I) { const double A = I * UE_DOUBLE_TWO_PI / 20; M.Paint(Creme, 0.5f); M.Beam(Pol(A, 305, 2550), Pol(A, 305, 2655), 5, 5); M.Beam(Pol(A, 305, 2652), Pol(A + UE_DOUBLE_TWO_PI / 20, 305, 2652), 6, 6); }
	static const FVector2D Lan[2] = { {145, 2580}, {145, 2830} };
	M.Paint(Hex(0xFFDFA0), 0.15f, 2.2f, Lisse); M.Lathe(Lan, 12, true);
	for (int32 I = 0; I < 12; ++I) { const double A = (I + 0.0) * UE_DOUBLE_TWO_PI / 12; M.Paint(Hex(0x3A2A22), 0.5f); M.Beam(Pol(A, 149, 2580), Pol(A, 149, 2830), 9, 9); }
	static const FVector2D Dome[5] = { {190, 2830}, {180, 2880}, {120, 2960}, {30, 3010}, {8, 3090} };
	M.Paint(Hex(0xB4442C), 0.4f, 0, GTole); M.Lathe(Dome, 16, false);
	M.Paint(Petrole, 0.6f); M.Box(FVector(338, 0, 215), FVector(30, 130, 250));
	for (int32 I = 0; I < 4; ++I) { M.Paint(Hex(0x3A2A22), 0.4f); M.Box(FVector(318 - I * 28, 0, 640 + I * 480), FVector(30, 60, 100)); }
}

void MsfModel::Barbell(FMsfMesh& M, const FVector& C, const FVector& Ax, FLinearColor Plate)
{
	const FGrain Gr(M, Lisse);
	M.Paint(Hex(0xC9C4BA), 0.25f); Pole(M, C - Ax * 108, C + Ax * 108, 1.5, 6);
	for (int32 Sd = -1; Sd <= 1; Sd += 2)
		for (int32 I = 0; I < 3; ++I)
		{
			const double D = 68 + I * 7.5, Rr = I == 2 ? 15 : 22.5;
			const FVector P[4] = { C + Ax * Sd * (D - 3), C + Ax * Sd * (D - 3.01 + 0.02), C + Ax * Sd * (D + 3), C + Ax * Sd * (D + 3.01) };
			const double Q[4] = { 1, Rr, Rr, 1 };
			M.Paint(I == 1 ? Plate * 0.7f : Plate, 0.6f); M.Tube(P, Q, 14, false);
		}
}

void MsfModel::Kettlebell(FMsfMesh& M, const FVector& H, FLinearColor C)
{
	const FGrain Gr(M, Lisse);
	M.Paint(C, 0.45f); M.Blob(H - FVector(0, 0, 17), FVector(10.5), 2, 0, 0, false);
	const FVector P[5] = { H + FVector(0, -7, -10), H + FVector(0, -7.5, -2), H, H + FVector(0, 7.5, -2), H + FVector(0, 7, -10) };
	const double Q[5] = { 1.8, 1.8, 1.8, 1.8, 1.8 };
	M.Paint(Hex(0x3A322E), 0.4f); M.Tube(P, Q, 6, false);
}

void MsfModel::TheBox(FMsfMesh& M)
{
	const FGrain Gr(M, GBois);
	const double HX = 800, HY = 1350, H0 = 520, H1 = 760;
	M.Paint(Hex(0x4A4038), 0.9f, 0, GCrepi); M.Box(FVector(250, 0, -30), FVector(2 * HX + 700, 2 * HY + 200, 72));
	M.Paint(Hex(0x2B2523), 0.8f, 0, GCrepi); M.Box(FVector(0, 0, 8), FVector(2 * HX - 30, 2 * HY - 30, 8));
	for (int32 I = 0; I < 5; ++I) { M.Paint(I % 2 ? Moutarde : Orange, 0.7f, 0, GCrepi); M.Box(FVector(700, -1000 + I * 500, 13), FVector(900, 10, 3)); }
	for (int32 I = 0; I < 90; ++I)
	{
		// Bardage de bois brule
		const FLinearColor C = Mix(Hex(0x2E1F17), Hex(0x5A3E2C), (I * 7 % 11) / 10.0);
		const double Y = -HY + (I + 0.5) * 30;
		M.Paint(C, 0.85f); M.Box(FVector(-HX, Y, H0 / 2), FVector(14, 30, H0));
		if (I < 53) for (int32 Sd = -1; Sd <= 1; Sd += 2) { M.Paint(C, 0.85f); const double X = -HX + (I + 0.5) * 30, T = (X + HX) / (2 * HX); M.Box(FVector(X, Sd * HY, (H0 + T * (H1 - H0)) / 2), FVector(30, 14, H0 + T * (H1 - H0))); }
	}
	const FLinearColor Rc[6] = { Orange, Moutarde, Avocat, Petrole, Creme, Hex(0xE0672A) };
	Slope(M, FVector(HX + 180, -HY - 80, H1 + 40), FVector(HX + 180, HY + 80, H1 + 40), FVector(-HX - 60, HY + 80, H0 + 4), FVector(-HX - 60, -HY - 80, H0 + 4), 24, Rc, FVector::UpVector, 0.5f);
	M.Paint(Hex(0x3A2A20), 0.8f);
	for (int32 I = 0; I < 6; ++I) M.Box(FVector(HX - 10, -HY + I * 2 * HY / 5, H1 / 2), FVector(30, 30, H1));
	M.Box(FVector(HX + 10, 0, H1 - 90), FVector(26, 2 * HY + 40, 190));
	M.Paint(Creme, 0.6f, 0.25f); M.Text(TEXT("LA BOX"), FVector(HX + 28, 0, H1 - 88), FVector(0, -1, 0), FVector(0, 0, 1), 118, 24, 12);
	// Portique, cordes, anneaux
	M.Paint(Orange, 0.4f, 0, Lisse);
	for (int32 I = 0; I < 6; ++I) for (int32 J = 0; J < 2; ++J) M.Box(FVector(-420 + J * 170, -650 + I * 200, 145), FVector(9, 9, 290));
	M.Paint(Hex(0xC9C4BA), 0.3f, 0, Lisse);
	for (int32 J = 0; J < 2; ++J) Pole(M, FVector(-420 + J * 170, -655, 250), FVector(-420 + J * 170, 355, 250), 2.4);
	for (int32 I = 0; I < 6; ++I) Pole(M, FVector(-420, -650 + I * 200, 285), FVector(-250, -650 + I * 200, 285), 2.4);
	for (int32 I = 0; I < 3; ++I) { M.Paint(Hex(0xC9A35A), 0.95f, 0, GPaille); Pole(M, FVector(-600, 620 + I * 210, 20), FVector(-600, 620 + I * 210, 560), 3.4); }
	for (int32 I = 0; I < 9; ++I) { M.Paint(I % 3 ? Hex(0x2B2523) : Petrole, 0.7f, 0, GToile); M.Blob(FVector(-740, -1230 + (I % 5) * 48, I < 5 ? 34 : 76), FVector(18), 2, 0, 0, false); }
	for (int32 I = 0; I < 4; ++I) { M.Paint(Hex(0xC89A62), 0.8f); M.Box(FVector(-640, 420 - I * 95, 38), FVector(76, 60, 60)); }
	for (int32 I = 0; I < 6; ++I) Kettlebell(M, FVector(-700, -900 + I * 55, 40), I % 2 ? Moutarde : Orange);
	// Pneu et traineau devant
	const double Big[2] = { 0, 0 };
	(void)Big;
	for (int32 I = 0; I < 18; ++I)
	{
		const double A = I * UE_DOUBLE_TWO_PI / 18, A1 = A + UE_DOUBLE_TWO_PI / 18;
		M.Paint(I % 2 ? Hex(0x2A2422) : Hex(0x3A322E), 0.85f, 0, GCrepi);
		const FVector O(1080, -1050, 26);
		M.Quad(O + Pol(A, 78, 22), O + Pol(A1, 78, 22), O + Pol(A1, 78, -24), O + Pol(A, 78, -24), Pol(A, 1));
		M.Quad(O + Pol(A, 78, 22), O + Pol(A1, 78, 22), O + Pol(A1, 42, 22), O + Pol(A, 42, 22), FVector::UpVector);
		M.Quad(O + Pol(A, 42, 22), O + Pol(A1, 42, 22), O + Pol(A1, 42, -24), O + Pol(A, 42, -24), -Pol(A, 1));
	}
}

void MsfModel::Arch(FMsfMesh& M, const FString& Title)
{
	const FGrain Gr(M, GPlanche);
	const FLinearColor C[5] = { Hex(0x4A2A1C), Terra, Orange, Moutarde, Creme };
	const int32 N = 36;
	for (int32 K = 0; K < 5; ++K)
	{
		const double R0 = 545 + K * 34, R1 = R0 + 34, D = 34 + K * 5;
		for (int32 I = 0; I < N; ++I)
		{
			const double A = UE_DOUBLE_PI * I / N, A1 = UE_DOUBLE_PI * (I + 1) / N;
			auto P = [&](double X, double R, double B) { return FVector(X, R * FMath::Cos(B), 60 + R * FMath::Sin(B)); };
			const FVector O(0, FMath::Cos(A), FMath::Sin(A));
			M.Paint(C[K], 0.62f, 0, GCrepi);
			M.Quad(P(-D, R0, A), P(-D, R0, A1), P(-D, R1, A1), P(-D, R1, A), -FVector::ForwardVector);
			M.Quad(P(D, R0, A), P(D, R0, A1), P(D, R1, A1), P(D, R1, A), FVector::ForwardVector);
			if (K == 0) M.Quad(P(-D, R0, A), P(D, R0, A), P(D, R0, A1), P(-D, R0, A1), -O);
			if (K == 4) M.Quad(P(-D, R1, A), P(D, R1, A), P(D, R1, A1), P(-D, R1, A1), O);
			M.Quad(P(-D, R0, A), P(-D + 5, R0, A), P(-D + 5, R0, A1), P(-D, R0, A1), -O);
		}
	}
	for (int32 Sd = -1; Sd <= 1; Sd += 2) { M.Paint(Hex(0x4A2A1C), 0.8f); M.Box(FVector(0, Sd * 630, 0), FVector(130, 200, 130)); }
	const double Len = Title.Len() * 78 + 70;
	M.Paint(Hex(0x2B1A12), 0.7f); M.Box(FVector(0, 0, 868), FVector(46, Len, 150));
	M.Paint(Moutarde, 0.6f); for (int32 Sd = -1; Sd <= 1; Sd += 2) M.Box(FVector(0, 0, 868 + Sd * 79), FVector(52, Len + 16, 12));
	M.Paint(Creme, 0.6f, 0.3f);
	M.Text(Title, FVector(-27, 0, 868), FVector(0, 1, 0), FVector(0, 0, 1), 88, 18, 8);
	M.Text(Title, FVector(27, 0, 868), FVector(0, -1, 0), FVector(0, 0, 1), 88, 18, 8);
}

void MsfModel::Sign(FMsfMesh& M, const FString& Title, FLinearColor C)
{
	const FGrain Gr(M, GPlanche);
	const double Len = Title.Len() * 17.5 + 30;
	M.Paint(Hex(0x7A5234), 0.9f);
	for (int32 Sd = -1; Sd <= 1; Sd += 2) M.Box(FVector(0, Sd * (Len / 2 - 14), 80), FVector(9, 9, 200));
	M.Paint(Hex(0x4A2F20), 0.8f); M.Box(FVector(0, 0, 150), FVector(8, Len, 44));
	M.Paint(C, 0.7f); for (int32 Sd = -1; Sd <= 1; Sd += 2) M.Box(FVector(0, 0, 150 + Sd * 25), FVector(11, Len + 8, 7));
	M.Paint(Creme, 0.6f, 0.15f); M.Text(Title, FVector(-5, 0, 150), FVector(0, 1, 0), FVector(0, 0, 1), 23, 4.6, 3);
}

void MsfModel::Bunting(FMsfMesh& M, double Span)
{
	const FGrain Gr(M, GToile);
	const FLinearColor C[6] = { Orange, Moutarde, Turquoise, Creme, Hex(0xDB2E6E), Avocat };
	const double Hf = Span / 2, Z = 560;
	M.Paint(Hex(0x8A6242), 0.9f, 0, GBois);
	for (int32 Sd = -1; Sd <= 1; Sd += 2) Pole(M, FVector(0, Sd * Hf, -40), FVector(0, Sd * Hf, Z + 20), 6);
	const int32 N = FMath::RoundToInt32(Span / 46);
	auto P = [&](int32 I) { const double T = double(I) / N * 2 - 1; return FVector(0, T * Hf, Z - 85 * (1 - T * T)); };
	for (int32 I = 0; I < N; ++I)
	{
		const FVector A = P(I), B = P(I + 1);
		M.Paint(Hex(0xE9DCC0), 0.9f); M.Beam(A, B, 1.4, 1.4);
		const int32 From = M.V.Num();
		M.Paint(C[I % 6], 0.85f, 0.2f); M.Face(FMath::Lerp(A, B, 0.06), FMath::Lerp(A, B, 0.94), (A + B) * 0.5 - FVector(0, 0, 50), FVector::ForwardVector);
		for (int32 J = From; J < M.V.Num(); ++J) M.V[J].UV.X = M.V[J].P.Z < A.Z - 35 ? 15 : 2;
	}
}

void MsfModel::Bird(FMsfMesh& M)
{
	M.Paint(Hex(0xFBF6EA), 0.7f, 0.15f);
	M.Spindle(FVector(-20, 0, 0), FVector(19, 0, 2), 5.5, 6);
	M.Paint(Orange, 0.5f); M.Spindle(FVector(17, 0, 2), FVector(26, 0, 0), 1.6, 3);
	for (int32 Sd = -1; Sd <= 1; Sd += 2)
	{
		const int32 From = M.V.Num();
		M.Paint(Hex(0xFBF6EA), 0.7f, 0.25f); M.Quad(FVector(9, Sd * 3, 2), FVector(14, Sd * 26, 9), FVector(0, Sd * 28, 9), FVector(-9, Sd * 3, 2), FVector::UpVector);
		M.Paint(Hex(0x3A322E), 0.7f); M.Face(FVector(14, Sd * 26, 9), FVector(-6, Sd * 58, 5), FVector(0, Sd * 28, 9), FVector::UpVector);
		for (int32 I = From; I < M.V.Num(); ++I) M.V[I].UV.X = FMath::Abs(M.V[I].P.Y) * 0.45f;
	}
	M.Paint(Hex(0xFBF6EA), 0.7f, 0.25f); M.Face(FVector(-18, -1.5, 0), FVector(-18, 1.5, 0), FVector(-78, 0, -5), FVector::UpVector);
}
