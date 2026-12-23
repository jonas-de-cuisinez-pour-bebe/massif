#include "MsfPeople.h"
#include "MsfExport.h"
#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Memory/MemoryView.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "MsfModels.h"
#include "MsfSimplify.h"
#include "Async/ParallelFor.h"
#include "Engine/StaticMesh.h"
using namespace MsfCol;

corps::Look MsfPeople::Look(int32 Seed, bool bWoman, corps::Tenue Outfit)
{
	static const uint32 Skin[6] = { 0xE0AE88, 0x8A5A3C, 0xC98E6B, 0x6B4630, 0xD39C74, 0xA8714C };
	static const uint32 Hair[6][3] = { {0xC79A52, 0x8A4A22, 0x5A3820}, {0x1E1410, 0x2A1A12, 0x1E1410}, {0x3A2418, 0x5A3820, 0x8A5A2A}, {0x17100D, 0x1E1410, 0x2A1A12}, {0x8A5A2A, 0x3A2418, 0xB98A48}, {0x1E1410, 0x3A2418, 0x2A1A12} };
	static const uint32 Pal[8][4] = { {0xC8450F, 0xE3A72F, 0xF4E9D5, 0x1F6F78}, {0x1F6F78, 0xE3A72F, 0xF4E9D5, 0xC8450F}, {0xE3A72F, 0xC8450F, 0xF4E9D5, 0x1F6F78}, {0x6B7A2A, 0xE3A72F, 0xF4E9D5, 0xD94F1E},
		{0x25B3A6, 0xE0672A, 0xF4E9D5, 0x1F6F78}, {0xD8745A, 0x6E2A1C, 0xF4E9D5, 0xE3A72F}, {0xB5243A, 0xF0BE4A, 0xF4E9D5, 0x1F6F78}, {0x5A2A1C, 0xE0672A, 0xF0D9A8, 0xE3A72F} };
	FRandomStream R(Seed * 7919 + 17);
	corps::Look L;
	L.femme = bWoman;
	L.tenue = Outfit;
	L.taille = 1 + R.FRandRange(-0.035f, 0.035f);
	const int32 S = (Seed * 5 + 2) % 6;
	const bool bDark = S == 1 || S == 3 || S == 5;
	L.peau = Skin[S];
	L.cheveux = Hair[S][R.RandRange(0, 2)];
	if (bWoman) { static const corps::Coiffure A[5] = { corps::AFRO, corps::CHIGNON, corps::LONGS, corps::QUEUE, corps::COURT }, B[5] = { corps::QUEUE, corps::LONGS, corps::CARRE, corps::CHIGNON, corps::QUEUE }; L.coiffure = (bDark ? A : B)[(Seed * 3 + 1) % 5]; }
	else { L.coiffure = bDark && Seed % 3 == 0 ? corps::AFRO : Seed % 5 == 4 ? corps::CARRE : corps::COURT; L.barbe = Seed % 4 == 1 ? 1 : Seed % 4 == 2 ? 2 : 0; }
	const uint32* P = Pal[(Seed * 3) % 8];
	L.c1 = P[0]; L.c2 = P[1]; L.c3 = P[2]; L.c4 = P[3];
	L.motif = Seed % 4;
	L.lunettes = R.FRand() < 0.4f;
	L.bandeau = L.coiffure != corps::CHIGNON && R.FRand() < 0.4f;
	L.pieds_nus = Outfit == corps::MAILLOT || Outfit == corps::BIKINI || Outfit == corps::BAIN_H;
	if (Outfit == corps::VELO) { L.coiffure = corps::CASQUE; L.lunettes = true; L.gants = true; }
	return L;
}

namespace
{
	const FLinearColor Steel = Hex(0xCFCBC2), Black = Hex(0x1A1412);

	/** Revolution autour de l'axe Y : profil (rayon, y). Core = coeur de la section, dont les faces s'ecartent. */
	void Turn(FMsfMesh& M, TConstArrayView<FVector2D> P, int32 Sides, const FVector& C, const FVector2D& Core = FVector2D::ZeroVector)
	{
		for (int32 K = 0; K + 1 < P.Num(); ++K)
		{
			const FVector2D D = (P[K + 1] - P[K]).GetSafeNormal();
			FVector2D Nn(D.Y, -D.X);
			if ((Nn | ((P[K] + P[K + 1]) * 0.5 - Core)) < 0) Nn = -Nn;
			int32 A0 = 0, B0 = 0;
			for (int32 J = 0; J <= Sides; ++J)
			{
				const double U = UE_DOUBLE_TWO_PI * J / Sides, Cu = FMath::Cos(U), Su = FMath::Sin(U);
				const FVector N(Nn.X * Cu, Nn.Y, Nn.X * Su);
				const int32 A = M.Add(C + FVector(P[K].X * Cu, P[K].Y, P[K].X * Su), N), B = M.Add(C + FVector(P[K + 1].X * Cu, P[K + 1].Y, P[K + 1].X * Su), N);
				if (J) { M.Push(A0, A, B, N); M.Push(A0, B, B0, N); }
				A0 = A; B0 = B;
			}
		}
	}
	void Rod(FMsfMesh& M, const FVector& A, const FVector& B, double R0, double R1 = -1, int32 Sides = 9)
	{
		const FVector P[2] = { A, B };
		const double Q[2] = { R0, R1 < 0 ? R0 : R1 };
		M.Tube(P, Q, Sides, false);
	}

	void Props(FMsfMesh& M, const corps::Corps& C, corps::Geste G)
	{
		using namespace corps;
		const corps::Pose& P = C.q;
		const FVector H0 = MsfPeople::V(C.W[0] + P.fm[0].f * 7), H1 = MsfPeople::V(C.W[1] + P.fm[1].f * 7), Mid = (H0 + H1) * 0.5;
		const FTransform Keep = M.Xf;
		auto At = [&](const FMatrix& R, const FVector& O) { M.Xf = FTransform(R.ToQuat(), O) * Keep; };
		const FLinearColor A = Hex(C.l.c1), B = Hex(C.l.c2);
		switch (G)
		{
		case SQUAT: MsfModel::Barbell(M, MsfPeople::V(C.N - P.ft.f * 10.5 - P.ft.u * 2.5), FVector(0, 1, 0), C.l.femme ? Moutarde : Orange); break;
		case SOULEVE: MsfModel::Barbell(M, Mid, FVector(0, 1, 0), Petrole); break;
		case KETTLE:
		{
			// La cloche prolonge les bras.
			const FVector D = (Mid - MsfPeople::V((C.S[0] + C.S[1]) * 0.5)).GetSafeNormal();
			At(FRotationMatrix::MakeFromZY(-D, FVector(0, 1, 0)), Mid);
			MsfModel::Kettlebell(M, FVector::ZeroVector, Orange);
			break;
		}
		case WALLBALL:
			M.Paint(Hex(0x7A2E1A), 0.7f); M.Blob(Mid + FVector(P.fm[0].f.x, 0, P.fm[0].f.z) * 9, FVector(17), 3, 0, 0, false);
			break;
		case PLANCHE:
			At(FRotationMatrix::MakeFromZY(FVector(1, 0, 0.10), FVector(0, 0.12, 1)), MsfPeople::V(C.S[1]) + FVector(-96, 9, -47));
			MsfModel::Surfboard(M, A, B);
			break;
		case RAQUETTE:
		{
			const FVector F = MsfPeople::V(P.fm[1].f), U = MsfPeople::V(P.fm[1].u);
			M.Paint(Hex(0x9A6B42), 0.6f); Rod(M, H1 - F * 6, H1 + F * 9, 1.6);
			At(FRotationMatrix::MakeFromYX(U, F), H1 + F * 21);
			static const FVector2D Pad[4] = { {0.2, -0.7}, {12.5, -0.7}, {12.5, 0.7}, {0.2, 0.7} };
			M.Paint(A, 0.5f); Turn(M, Pad, 20, FVector::ZeroVector);
			break;
		}
		case BOIT:
			M.Paint(Hex(0x6E8F2E), 0.7f); M.Blob(H0 + FVector(3, 0, 3), FVector(8.5, 8.5, 9.5), 2, 0.05, 1, false);
			M.Paint(Hex(0xF7F0DC), 0.6f); M.Blob(H0 + FVector(3, 0, 11), FVector(5.5, 5.5, 1.6), 1, 0, 0, false);
			M.Paint(Orange, 0.5f); Rod(M, H0 + FVector(4, 0, 10), H0 + FVector(9, 2, 27), 0.5, 0.5, 5);
			break;
		case VENDEUR:
			M.Paint(Hex(0xF08A24), 0.45f); M.Blob(H1 + FVector(2, 0, 6), FVector(7, 6, 8), 2, 0.04, 3, false);
			M.Paint(Hex(0xC93A22), 0.45f); M.Blob(H1 + FVector(4, 1, 8), FVector(5.6, 5.4, 6.4), 2, 0.04, 3, false);
			break;
		case ALLONGE:
			M.Paint(Hex(0xF4E9D5), 0.8f);
			for (int32 S = -1; S <= 1; S += 2) { M.Quad(FVector(84, 0, 6), FVector(84, S * 15, 13), FVector(62, S * 15, 9), FVector(62, 0, 2), FVector::UpVector); }
			M.Paint(A, 0.7f);
			for (int32 S = -1; S <= 1; S += 2) { M.Quad(FVector(85, 0, 5.4), FVector(85, S * 15.6, 12.4), FVector(61, S * 15.6, 8.4), FVector(61, 0, 1.4), -FVector::UpVector); }
			break;
		case TRAINEAU:
			M.Paint(Hex(0x3A322E), 0.5f);
			for (int32 S = -1; S <= 1; S += 2) { M.Box(FVector(105, S * 30, 4), FVector(118, 7, 8)); Rod(M, FVector(70, S * 22, 6), FVector(62, S * 22, 106), 2.4); }
			M.Box(FVector(105, 0, 10), FVector(60, 62, 5)); Rod(M, FVector(105, 0, 10), FVector(105, 0, 62), 2.6);
			for (int32 I = 0; I < 5; ++I) { static const FVector2D D[4] = { {2, 0}, {22, 0}, {22, 6.5}, {2, 6.5} }; M.Paint(I % 2 ? Moutarde : Orange, 0.6f); M.Lathe(D, 22, false, FVector(105, 0, 13 + I * 7.2)); }
			break;
		case PANCARTE:
			M.Paint(Hex(0x4A2F20), 0.8f); M.Box(FVector(H1.X, 0, Mid.Z + 24), FVector(3, 104, 52));
			M.Paint(A, 0.7f); for (int32 S = -1; S <= 1; S += 2) M.Box(FVector(H1.X, 0, Mid.Z + 24 + S * 27), FVector(4.5, 110, 6));
			M.Paint(Creme, 0.6f, 0.2f);
			M.Text(TEXT("ALLEZ"), FVector(H1.X + 2, 0, Mid.Z + 24), FVector(0, -1, 0), FVector(0, 0, 1), 19, 4.4, 2);
			break;
		default: break;
		}
		M.Xf = Keep;
	}
}

static void Pour(FMsfMesh& M, const corps::Mesh& O, const corps::Corps::Os* X, const corps::Corps::Os* Y)
{
	static const float Kinds[4] = { 0, 8, 9, 10 }; // lisse, peau, tissu, cheveux : voir M_Corps
	const int32 Base = M.V.Num();
	M.V.Reserve(Base + O.p.size());
	M.T.Reserve(M.T.Num() + O.t.size());
	for (size_t I = 0; I < O.p.size(); ++I)
	{
		FMsfMesh::FVert W;
		W.P = FVector3f(M.Xf.TransformPosition(MsfPeople::V(O.p[I])));
		W.N = FVector3f(M.Xf.TransformVectorNoScale(MsfPeople::V(O.n[I])));
		W.C = FLinearColor(O.c[I].r, O.c[I].g, O.c[I].b, O.c[I].a);
		const FVector3f D(M.Xf.TransformVectorNoScale(MsfPeople::V(corps::Corps::suit(X, Y, O.p[I], O.pp[I]))));
		W.UW = FVector2f(Kinds[O.c[I].m], D.X); W.UX = FVector2f(D.Y, D.Z);
		W.UV = O.c[I].m ? FVector2f(O.uv[I].x, O.uv[I].y) : FVector2f::ZeroVector;
		M.V.Add(W);
	}
	for (size_t I = 0; I + 2 < O.t.size(); I += 3)
	{
		int32 A = Base + O.t[I], B = Base + O.t[I + 1], D = Base + O.t[I + 2];
		const FVector3f N = FVector3f::CrossProduct(M.V[D].P - M.V[A].P, M.V[B].P - M.V[A].P);
		if ((N | (M.V[A].N + M.V[B].N + M.V[D].N)) < 0) Swap(B, D);
		M.T.Add(A); M.T.Add(B); M.T.Add(D);
	}
}

void MsfPeople::Sculpt(FMsfMesh& Near, FMsfMesh& Far, const FShot& S)
{
	corps::Corps C(S.L, S.P);
	const corps::Corps E(S.L, S.Q);
	corps::Corps::Os X[corps::Corps::NOS], Y[corps::Corps::NOS];
	C.ossature(X); E.ossature(Y); corps::Corps::accorde(X, Y);
	C.construire(S.Quality);
	corps::Allege A(C.out);
	const bool bBike = S.L.tenue == corps::VELO, bWeb = MsfExport::On(); // le navigateur telecharge les corps : on les lui donne plus legers
	if (bWeb) A.jusqua(bBike ? 4000 : 1800, bBike ? 6500 : 2700, bBike ? 0.09 : 0.16); else A.jusqua(bBike ? 6000 : 3500, bBike ? 15000 : 9000, bBike ? 0.055 : 0.09);
	Pour(Near, A.rendre(C), X, Y);
	A.jusqua(bWeb ? 350 : 500, bWeb ? 600 : bBike ? 1600 : 1300, 0);
	Pour(Far, A.rendre(C), X, Y);
	for (FMsfMesh* M : { &Near, &Far })
	{
		// Les accessoires se construisent de la meme facon dans les deux poses : leurs sommets se repondent un a un.
		const int32 From = M->V.Num();
		auto Extras = [&S](FMsfMesh& O, const corps::Corps& K, double Turn) { Props(O, K, S.G); if (Turn >= 0) Cranks(O, Turn); };
		Extras(*M, C, S.Crank);
		FMsfMesh Next;
		Next.Xf = M->Xf;
		Extras(Next, E, S.CrankQ);
		M->bMoves = true;
		if (Next.V.Num() != M->V.Num() - From) continue;
		for (int32 I = 0; I < Next.V.Num(); ++I) { FMsfMesh::FVert& W = M->V[From + I]; const FVector3f D = Next.V[I].P - W.P; W.UW.Y = D.X; W.UX = FVector2f(D.Y, D.Z); }
	}
}

void MsfPeople::Wheel(FMsfMesh& M)
{
	const int32 N = 60;
	for (int32 S = -1; S <= 1; S += 2)
	{
		auto Q = [S](std::initializer_list<FVector2D> L) { TArray<FVector2D> P(L); for (FVector2D& A : P) A.Y *= S; return P; };
		M.Paint(Black, 0.75f); Turn(M, Q({ {33.8, 0}, {33.6, 0.65}, {33.0, 1.15}, {32.6, 1.25} }), N, FVector::ZeroVector, FVector2D(31.4, 0));
		M.Paint(Hex(0xB98A54), 0.8f); Turn(M, Q({ {32.6, 1.25}, {31.9, 1.28}, {31.0, 1.0} }), N, FVector::ZeroVector, FVector2D(31.4, 0));
		M.Paint(Steel, 0.28f); Turn(M, Q({ {31.0, 1.0}, {29.8, 1.0}, {29.1, 0.55}, {28.9, 0} }), N, FVector::ZeroVector, FVector2D(31.4, 0));
		M.Paint(Steel, 0.25f); Turn(M, Q({ {0.7, 5.4}, {1.0, 5.3}, {1.3, 3.6}, {2.5, 3.4}, {2.5, 3.0}, {1.2, 2.8}, {1.1, 0} }), 14, FVector::ZeroVector);
	}
	M.Paint(Steel, 0.3f);
	for (int32 I = 0; I < 28; ++I)
	{
		const double A = I * UE_DOUBLE_TWO_PI / 28, B = A + (I % 4 < 2 ? 0.32 : -0.32), Y = I % 2 ? 3.2 : -3.2;
		Rod(M, FVector(FMath::Cos(B) * 2.3, Y, FMath::Sin(B) * 2.3), FVector(FMath::Cos(A) * 29.4, 0, FMath::Sin(A) * 29.4), 0.13, 0.13, 3);
	}
}

void MsfPeople::Cranks(FMsfMesh& M, double T)
{
	const corps::Velo K;
	for (int32 I = 0; I < 2; ++I)
	{
		const double S = I ? 1 : -1;
		const FVector P = V(corps::pedale(K, T, I)), O(0, S * 5.6, K.pedalier), E(P.X, S * 6.8, P.Z);
		M.Paint(Steel, 0.22f);
		Rod(M, O, E, 1.25, 0.95, 8);
		Rod(M, O - FVector(0, S * 1.2, 0), O + FVector(0, S * 1.0, 0), 1.9, 1.9, 10);
		Rod(M, E, FVector(P.X, S * 13.5, P.Z), 0.7, 0.7, 7);
		M.Paint(Hex(0x4A4440), 0.45f);
		M.Box(FVector(P.X, S * 10.2, P.Z), FVector(8.2, 5.6, 1.5));
	}
}

void MsfPeople::Bike(FMsfMesh& M, const corps::Look& L)
{
	const corps::Pose P = corps::pedalage(L, 0);
	const corps::Velo K;
	const FVector BB(0, 0, K.pedalier), Hips = V(P.bassin);
	const double Zs = Hips.Z - 10.4;
	auto Seat = [&](double Z) { return FVector(-(Z - BB.Z) * 0.306, 0, Z); };
	const FVector ST = Seat(79.5), HT(39, 0, 82), HB(43.1, 0, 68.5);
	const FLinearColor F = Hex(L.c1), G = Hex(L.c2), W = Hex(L.c3), D = Hex(L.c4);
	auto Tube = [&](std::initializer_list<FVector> Q, std::initializer_list<double> R, int32 N = 9) { M.Tube(TArray<FVector>(Q), TArray<double>(R), N, false); };
	// Piece cintree : la courbe passe par les points, sans angle visible.
	auto Bent = [&](std::initializer_list<FVector> Q, std::initializer_list<double> R, int32 N, int32 Cuts)
	{
		const TArray<FVector> A(Q); const TArray<double> B(R);
		const int32 End = A.Num() - 1;
		TArray<FVector> Path; TArray<double> Radii;
		for (int32 I = 0; I < End; ++I)
		{
			const FVector A0 = I ? A[I - 1] : A[0] * 2 - A[1], A3 = I + 2 <= End ? A[I + 2] : A[End] * 2 - A[End - 1];
			const double L1 = (A[I + 1] - A[I]).Size(), K0 = L1 / FMath::Max(0.1, L1 + (A[I] - A0).Size()), K1 = L1 / FMath::Max(0.1, L1 + (A3 - A[I + 1]).Size());
			const FVector T0 = (A[I + 1] - A0) * K0, T1 = (A3 - A[I]) * K1;
			for (int32 J = 0; J < Cuts; ++J) { const double U = double(J) / Cuts; Path.Add(FMath::CubicInterp(A[I], T0, A[I + 1], T1, U)); Radii.Add(FMath::Lerp(B[I], B[I + 1], U)); }
		}
		Path.Add(A[End]); Radii.Add(B[End]);
		M.Tube(Path, Radii, N, false);
	};

	// Cadre en acier, raccords creme, trois bandes sur le tube de selle
	M.Paint(F, 0.22f);
	Rod(M, BB, ST, 1.55, 1.55, 12); Rod(M, Seat(77), HT - FVector(0, 0, 2.2) + (HB - HT) * 0.08, 1.45, 1.45, 12); Rod(M, HB - (HB - HT) * 0.12, BB, 1.7, 1.7, 12);
	Rod(M, HT, HB, 1.95, 1.95, 12);
	for (int32 S = -1; S <= 1; S += 2)
	{
		M.Paint(F, 0.22f);
		Tube({ BB + FVector(-2, S * 2.4, 0), BB + FVector(-14, S * 3.6, 1.6), RearAxle + FVector(0, S * 6.1, 0) }, { 1.2, 1.1, 0.75 });
		Rod(M, Seat(76.4) + FVector(0, S * 1.5, 0), RearAxle + FVector(0, S * 6.1, 0.5), 0.8, 0.65, 8);
		Tube({ HB + FVector(0.7, S * 1.6, -2.2), HB + FVector(1.3, S * 4.0, -4.2), HB + FVector(5.6, S * 4.6, -18), HB + FVector(9.6, S * 4.9, -27.5), FrontAxle + FVector(0, S * 5.2, 0) }, { 1.3, 1.25, 1.1, 0.95, 0.65 });
		M.Paint(Steel, 0.22f);
		Tube({ HB + FVector(6.6, S * 4.62, -21), HB + FVector(9.6, S * 4.92, -27.5), FrontAxle + FVector(0, S * 5.22, 0) }, { 1.08, 0.99, 0.7 });
	}
	M.Paint(W, 0.25f);
	Rod(M, HT + (HT - HB) * 0.05, HT + (HB - HT) * 0.13, 2.25, 2.25, 12); Rod(M, HB - (HB - HT) * 0.1, HB + (HB - HT) * 0.06, 2.3, 2.3, 12); Rod(M, Seat(75.2), Seat(79.8), 1.85, 1.85, 12);
	const FLinearColor Bd[5] = { G, W, D, W, G };
	for (int32 I = 0; I < 5; ++I) { M.Paint(Bd[I], 0.25f); Rod(M, Seat(54 + I * 2.3), Seat(56.3 + I * 2.3), 1.62, 1.62, 12); }
	for (int32 I = 0; I < 5; ++I) { M.Paint(Bd[I], 0.25f); const FVector A = FMath::Lerp(HB, BB, 0.30 + I * 0.035), B = FMath::Lerp(HB, BB, 0.335 + I * 0.035); Rod(M, A, B, 1.78, 1.78, 12); }
	Rod(M, BB - FVector(0, 4, 0), BB + FVector(0, 4, 0), 2.2, 2.2, 14);

	// Tige et selle en cuir
	M.Paint(Steel, 0.2f); Rod(M, Seat(79), Seat(Zs - 3), 1.3, 1.3, 10);
	const FVector Sd = Seat(Zs);
	M.Paint(Hex(0x7A3F1E), 0.45f);
	M.Blob(Sd + FVector(-8.5, 0, -1.6), FVector(7.2, 7.4, 2.7), 2, 0, 0, false);
	Tube({ Sd + FVector(-9, 0, -0.9), Sd + FVector(0, 0, -1.2), Sd + FVector(9, 0, -1.3), Sd + FVector(14.5, 0, -2.0) }, { 4.6, 2.9, 1.9, 1.2 }, 12);
	M.Paint(Hex(0x5A2C14), 0.6f); Rod(M, Sd + FVector(-17, -7.5, -8), Sd + FVector(-17, 7.5, -8), 3.6, 3.6, 12);
	M.Paint(Steel, 0.2f); Rod(M, Sd + FVector(-17, -3, -4.2), Sd + FVector(-17, -2.2, -4.2), 0.8, 0.8, 8);

	// Potence, cintre, cocottes et guidoline
	const FVector SM(47.5, 0, 89.5);
	M.Paint(Steel, 0.2f);
	Rod(M, HT + (HT - HB) * 0.05, FVector(37.6, 0, 87.5), 1.3, 1.3, 10); Rod(M, FVector(37.2, 0, 87.2), SM, 1.45, 1.3, 10); Rod(M, SM - FVector(0, 10, 0), SM + FVector(0, 10, 0), 1.3, 1.3, 10);
	for (int32 S = -1; S <= 1; S += 2)
	{
		M.Paint(W, 0.8f);
		Bent({ SM + FVector(0, S * 9, 0), SM + FVector(0.2, S * 17, 0), SM + FVector(2.2, S * 20, 0), SM + FVector(7.5, S * 20.4, 0.2), SM + FVector(11, S * 20.7, -2.6), SM + FVector(10.4, S * 20.9, -8), SM + FVector(5.6, S * 21.1, -12.2), SM + FVector(-4, S * 21.3, -12.8) },
			{ 1.5, 1.5, 1.55, 1.6, 1.6, 1.6, 1.6, 1.6 }, 10, 4);
		M.Paint(Hex(0x6E3A1C), 0.6f);
		Bent({ SM + FVector(6.5, S * 20.5, 1.0), SM + FVector(10.0, S * 20.6, 2.9), SM + FVector(12.2, S * 20.6, 5.2), SM + FVector(12.9, S * 20.6, 6.3), SM + FVector(13.1, S * 20.6, 6.7) }, { 1.7, 1.9, 1.65, 1.0, 0.25 }, 10, 3);
		M.Paint(Steel, 0.2f);
		Bent({ SM + FVector(12.8, S * 20.6, 3.4), SM + FVector(14.6, S * 20.9, -2), SM + FVector(14.2, S * 21.2, -8), SM + FVector(11.6, S * 21.4, -12) }, { 0.7, 0.75, 0.7, 0.45 }, 7, 4);
		M.Paint(Black, 0.6f);
		Bent({ SM + FVector(12.2, S * 20.5, 5.6), SM + FVector(12.4, S * 19.0, 10.2), SM + FVector(9.4, S * 13.0, 13.2), SM + FVector(3.6, S * 5.4, 9.2), SM + FVector(-1.0, S * 2.4, 1.0), SM + FVector(-4.6, S * 1.5, -6) }, { 0.27, 0.27, 0.27, 0.27, 0.27, 0.27 }, 6, 5);
	}
	// Etriers de frein, plateau, chaine et derailleur
	M.Paint(Steel, 0.22f);
	M.Box(HB + FVector(3.4, 0, -3.5), FVector(2.4, 7.5, 2)); M.Box(Seat(66) + FVector(-8.6, 0, -1.5), FVector(2.4, 7.5, 2));
	static const FVector2D Ring[6] = { {7.4, 3.8}, {10.2, 3.8}, {10.4, 4.1}, {10.2, 4.4}, {7.4, 4.4}, {7.4, 3.8} }, Cog[5] = { {2, 2.4}, {5.4, 2.6}, {4.6, 3.6}, {3.4, 4.6}, {2, 4.7} };
	Turn(M, Ring, 32, BB, FVector2D(8.9, 4.1)); Turn(M, Cog, 20, RearAxle, FVector2D(0, 3.4));
	for (int32 I = 0; I < 5; ++I) { const double A = I * UE_DOUBLE_TWO_PI / 5; Rod(M, BB + FVector(0, 4.1, 0), BB + FVector(FMath::Cos(A) * 8, 4.1, FMath::Sin(A) * 8), 0.9, 0.6, 6); }
	M.Paint(Hex(0x5A524A), 0.35f);
	const FVector DR = RearAxle + FVector(1.5, 4, -13);
	M.Beam(BB + FVector(0, 4.1, 10.1), RearAxle + FVector(0, 4, 4.6), 0.7, 0.9); M.Beam(BB + FVector(0, 4.1, -10.1), DR + FVector(0, 0, -2), 0.7, 0.9);
	M.Beam(DR + FVector(-1, 0, 7), RearAxle + FVector(-4.4, 4, -1), 0.7, 0.9);
	M.Beam(RearAxle + FVector(0, 5.2, 0), DR + FVector(0, 1, 5), 1.6, 1.4); M.Beam(DR + FVector(-1, 1, 7), DR + FVector(0.6, 1, -3), 1.8, 1.0);
	// Bidon
	const FVector Bd0 = FMath::Lerp(HB, BB, 0.50), Bd1 = FMath::Lerp(HB, BB, 0.86), Up = FVector::CrossProduct(FVector(0, 1, 0), (BB - HB).GetSafeNormal()) * -1;
	const FVector Of = (Up.Z > 0 ? Up : -Up) * 5.6;
	M.Paint(W, 0.45f); Rod(M, Bd1 + Of, Bd0 + Of, 3.6, 3.6, 14);
	M.Paint(F, 0.45f); Rod(M, FMath::Lerp(Bd1, Bd0, 0.40) + Of, FMath::Lerp(Bd1, Bd0, 0.62) + Of, 3.66, 3.66, 14); Rod(M, Bd0 + Of, Bd0 + Of + (HB - BB).GetSafeNormal() * 2.6, 2.6, 1.4, 12);
}

FString MsfPeople::FStudio::File() const { return FString(FPlatformProcess::UserSettingsDir()) / (UE_BUILD_SHIPPING ? TEXT("Massif/Corps") : TEXT("Massif/Corps-atelier")) / Name + TEXT(".bin"); }

/** Empreinte des prises de vue et date de compilation de ce fichier : si l'une change, les corps gardes sur le disque sont refaits. */
int64 MsfPeople::FStudio::Stamp() const
{
	uint32 H = FCrc::StrCrc32(__DATE__ __TIME__);
	auto Mix = [&H](const auto& X) { H = FCrc::MemCrc32(&X, sizeof(X), H); };
	for (const FShot& S : Shots)
	{
		const corps::Look& L = S.L;
		const uint32 A[] = { uint32(L.femme), uint32(L.tenue), uint32(L.coiffure), uint32(L.motif), uint32(L.lunettes), uint32(L.bandeau), uint32(L.pieds_nus), uint32(L.gants), uint32(L.barbe), L.peau, L.cheveux, L.c1, L.c2, L.c3, L.c4, L.chaussure, uint32(S.G) };
		const double B[] = { L.taille, S.Quality, S.Crank, S.CrankQ };
		Mix(A); Mix(B);
		for (const corps::Pose* P : { &S.P, &S.Q }) { Mix(P->poing); Mix(P->bassin); Mix(P->fb); Mix(P->ft); Mix(P->fh); Mix(P->main); Mix(P->coude); Mix(P->fm); Mix(P->cheville); Mix(P->genou); Mix(P->fp); }
	}
	return int64(H) << 20 | Shots.Num();
}

bool MsfPeople::FStudio::Step(UObject* Outer, UMaterialInterface* Mat, TArray<TObjectPtr<UStaticMesh>>& Out)
{
	const double T0 = FPlatformTime::Seconds();
	const int32 Total = Shots.Num();
	auto Mount = [&](int32 From, int32 N)
	{
		TArray<TUniquePtr<FStaticMeshRenderData>> D;
		D.SetNum(N);
		ParallelFor(N, [&](int32 I) { D[I] = (*Kept)[(From + I) * 2].Bake(&(*Kept)[(From + I) * 2 + 1], FarScreen); });
		for (int32 I = 0; I < N; ++I) Out.Add(FMsfMesh::Mount(Outer, Mat, MoveTemp(D[I])));
		Done = From + N;
	};
	bool bRead = false;
	if (Done == 0)
	{
		Kept = MakeShared<TArray<FMsfMesh>, ESPMode::ThreadSafe>();
		Kept->SetNum(Total * 2);
		TArray64<uint8> Raw;
		if (!Name.IsEmpty() && !MsfExport::On() && FFileHelper::LoadFileToArray(Raw, *File(), FILEREAD_Silent) && Raw.Num() > 64)
		{
			// En tete : date du programme, nombre de modeles, puis la place de chacun.
			const int64* Head = reinterpret_cast<const int64*>(Raw.GetData());
			if (Head[0] == Stamp() && Head[1] == Total * 2)
			{
				ParallelFor(Total * 2, [&](int32 I) { FMemoryReaderView A(FMemoryView(Raw.GetData() + Head[2 + I], uint64(Raw.Num() - Head[2 + I]))); (*Kept)[I].Store(A); });
				bRead = true;
				Mount(0, Total);
			}
		}
	}
	if (!bRead)
	{
		const int32 From = Done, N = FMath::Min(24, Total - From);
		{ FMsfMesh Warm; for (int32 I = 0; I < 4; ++I) Warm.Blob(FVector::ZeroVector, FVector(1), I); Warm.Text(TEXT("A"), FVector::ZeroVector, FVector(0, 1, 0), FVector(0, 0, 1), 1, 1, 1); }
		ParallelFor(N, [&](int32 I) { Sculpt((*Kept)[(From + I) * 2], (*Kept)[(From + I) * 2 + 1], Shots[From + I]); }, EParallelForFlags::Unbalanced);
		Mount(From, N);
	}
	Time += FPlatformTime::Seconds() - T0;
	if (Done < Total) return false;
	int64 Tris = 0;
	for (int32 I = 0; I < Total; ++I) Tris += (*Kept)[I * 2].T.Num() / 3;
	UE_LOG(LogTemp, Display, TEXT("MSF %s : %d poses, %.2f M triangles, %.1f s%s"), *Name, Total, Tris / 1e6, Time, bRead ? TEXT(" (disque)") : TEXT(""));
	if (MsfExport::On()) MsfExport::Bodies(Name, *Kept);
	else if (!bRead && !Name.IsEmpty())
		Async(EAsyncExecution::Thread, [Keep = Kept, Path = File(), When = Stamp()]()
		{
			TArray<TArray64<uint8>> Part;
			Part.SetNum(Keep->Num());
			ParallelFor(Keep->Num(), [&](int32 I) { FMemoryWriter64 A(Part[I]); (*Keep)[I].Store(A); });
			TArray64<uint8> Raw;
			TArray<int64> Head = { When, Keep->Num() };
			int64 At = (2 + Keep->Num()) * sizeof(int64);
			for (const TArray64<uint8>& P : Part) { Head.Add(At); At += P.Num(); }
			Raw.Reserve(At);
			Raw.Append(reinterpret_cast<const uint8*>(Head.GetData()), Head.Num() * sizeof(int64));
			for (const TArray64<uint8>& P : Part) Raw.Append(P);
			// Ecrit a cote puis renomme : un arret en plein milieu ne laisse pas un fichier tronque.
			const FString Tmp = Path + TEXT(".tmp");
			if (FFileHelper::SaveArrayToFile(Raw, *Tmp)) IFileManager::Get().Move(*Path, *Tmp, true);
		});
	Kept.Reset();
	return true;
}
