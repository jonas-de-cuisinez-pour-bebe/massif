#include "MsfIsland.h"

namespace Msf
{
	double Noise(double X, double Y, double Size) { return FMath::PerlinNoise2D(FVector2D(X / Size + 31.7, Y / Size + 12.3)); }
	double Smooth(double A, double B, double X) { const double T = FMath::Clamp((X - A) / (B - A), 0.0, 1.0); return T * T * (3 - 2 * T); }
}
using namespace Msf;

namespace
{
	// Les 15 points de la route dans la maquette, a partir de la pointe sud-ouest.
	const FVector2D Ctrl[15] = { {-48,28},{-34,38},{-12,34},{8,26},{22,12},{36,6},{48,10},{44,-10},{28,-24},{20,-40},{0,-48},{-20,-40},{-28,-22},{-44,-14},{-50,10} };
	const FVector Islets[3] = { {3, 43.5, 46}, {-14, 47, 34}, {17.5, 37.5, 27} }; // x, y en unites de maquette, rayon en m
	constexpr int32 NA = 1440;

	FVector2D Spline(double T)
	{
		const int32 I = FMath::FloorToInt32(T);
		const double F = T - I;
		const FVector2D P0 = Ctrl[(I + 14) % 15], P1 = Ctrl[I % 15], P2 = Ctrl[(I + 1) % 15], P3 = Ctrl[(I + 2) % 15];
		return (P1 * 2 + (P2 - P0) * F + (P0 * 2 - P1 * 5 + P2 * 4 - P3) * F * F + (P1 * 3 - P0 - P2 * 3 + P3) * F * F * F) * 0.5 * K;
	}

	struct FLoop { TArray<FVector2D> P; TArray<double> T; };

	/** Remet les points a intervalles reguliers le long de la boucle. */
	FLoop Resample(const FLoop& In, double Step, double& Total)
	{
		const int32 N = In.P.Num();
		TArray<double> Cum;
		Cum.Add(0);
		for (int32 I = 0; I < N; ++I) Cum.Add(Cum.Last() + FVector2D::Distance(In.P[I], In.P[(I + 1) % N]));
		Total = Cum.Last();
		const int32 M = FMath::RoundToInt32(Total / Step);
		FLoop Out;
		int32 J = 0;
		for (int32 I = 0; I < M; ++I)
		{
			const double S = Total * I / M;
			while (J < N - 1 && Cum[J + 1] < S) ++J;
			const double F = (S - Cum[J]) / FMath::Max(1e-6, Cum[J + 1] - Cum[J]);
			Out.P.Add(FMath::Lerp(In.P[J], In.P[(J + 1) % N], F));
			Out.T.Add(FMath::Lerp(In.T[J], J + 1 < N ? In.T[J + 1] : 15.0, F));
		}
		return Out;
	}

	void Blur(TArray<double>& A, int32 W, int32 Passes)
	{
		const int32 N = A.Num();
		for (int32 P = 0; P < Passes; ++P)
		{
			const TArray<double> B = A;
			double Sum = 0;
			for (int32 K2 = -W; K2 <= W; ++K2) Sum += B[(K2 + N) % N];
			for (int32 I = 0; I < N; ++I)
			{
				A[I] = Sum / (2 * W + 1);
				Sum += B[(I + W + 1) % N] - B[(I - W + N) % N];
			}
		}
	}
	double SoftMin(double A, double B, double R) { const double H = FMath::Clamp(0.5 + 0.5 * (B - A) / R, 0.0, 1.0); return FMath::Lerp(B, A, H) - R * H * (1 - H); }
}

const FMsfIsland& FMsfIsland::Get()
{
	static const FMsfIsland I;
	return I;
}

TConstArrayView<FMsfIsland::FFlat> FMsfIsland::Flats()
{
	static const FFlat F[] = { {2.05, 22, 12}, {4.62, 33, 30}, {2.72, 19, 8} };
	return F;
}

TConstArrayView<FMsfIsland::FZone> FMsfIsland::Zones()
{
	static const FZone Z[] = { {0.35, TEXT("Allée des Cocotiers")}, {1.25, TEXT("Anse Mangue")}, {3.3, TEXT("Marché aux Fruits")}, {4.35, TEXT("La Box")}, {5.2, TEXT("Champs d'Ananas")},
		{6.7, TEXT("Montée du Cratère")}, {9.05, TEXT("Col du Cratère")}, {9.7, TEXT("La Corniche")}, {11.3, TEXT("Forêt des Fanjans")}, {12.8, TEXT("Baie des Flamboyants")}, {14.3, TEXT("Pointe du Phare")} };
	return Z;
}

const TCHAR* FMsfIsland::ZoneAt(double S) const
{
	const double T = TAt(S);
	const TCHAR* Name = Zones().Last().Name;
	for (const FZone& Z : Zones()) if (T >= Z.T) Name = Z.Name;
	return Name;
}

double FMsfIsland::Land(double X, double Y)
{
	auto G = [&](double U, double W, double A, double S) { return A * FMath::Exp(-(FMath::Square(X - U * K) + FMath::Square(Y - W * K)) / (2 * S * S)); };
	double Z = 5.6 + 2.4 * Noise(X, Y, 310) + 1.2 * Noise(X, Y, 90);
	const double VX = X, VY = Y + 28 * K, R = FMath::Sqrt(VX * VX + VY * VY), Phi = FMath::Atan2(VY, VX);
	const double Cone = 318 * FMath::Exp(-R * R / (2 * 205.0 * 205.0)) + 95 * FMath::Exp(-R * R / (2 * 520.0 * 520.0)) - 150 * FMath::Exp(-R * R / (2 * 60.0 * 60.0));
	// Cannelures d'erosion sur les flancs, comme sur les vieux volcans tropicaux.
	const double Flutes = 17 * FMath::Cos(11 * Phi + 2.2 * Noise(X, Y, 260)) * FMath::Exp(-FMath::Square((R - 255) / 115));
	Z += Cone + Flutes + 6 * Noise(X, Y, 70) * Smooth(40, 160, Cone);
	Z += G(-32, 10, 84, 250) + G(30, -44, 58, 210);
	Z += 10 * Noise(X, Y, 150) * Smooth(15, 60, Z);
	if (R < 90) Z = FMath::Max(Z, 296.0); // fond plat du cratere, sous le lac de lave
	return Z;
}

FMsfIsland::FMsfIsland()
{
	// --- Trace de la route
	FLoop Raw;
	for (int32 I = 0; I < 3000; ++I) { Raw.T.Add(I * 15.0 / 3000); Raw.P.Add(Spline(Raw.T.Last())); }
	FLoop L = Resample(Raw, 4, Total);
	double S0 = 0;
	for (int32 I = 0; I < L.P.Num(); ++I) if (L.T[I] < 6.6) S0 = I * 4.0;
	FLoop W = L;
	for (int32 I = 0; I < L.P.Num(); ++I)
	{
		const int32 N = L.P.Num();
		const double S = I * Total / N, T = L.T[I];
		const FVector2D D = (L.P[(I + 1) % N] - L.P[(I + N - 1) % N]).GetSafeNormal();
		const double Climb = Smooth(6.6, 7.1, T) * (1 - Smooth(8.6, 9.1, T)), Calm = Smooth(0.8, 1.3, T) * (1 - Smooth(4.6, 5.3, T));
		// Lacets dans la montee, ondulations douces ailleurs, presque droit le long de la plage.
		const double Off = 48 * Climb * FMath::Sin(UE_DOUBLE_TWO_PI * (S - S0) / 285) + 15 * (1 - Climb) * (1 - 0.85 * Calm) * FMath::Sin(UE_DOUBLE_TWO_PI * 15 * S / Total + 0.7);
		W.P[I] += FVector2D(-D.Y, D.X) * Off;
	}
	L = Resample(W, 4, Total);
	const int32 N = L.P.Num();
	Ts = L.T;

	// --- Profil : le relief adouci, avec une pente plafonnee
	TArray<double> Z;
	for (const FVector2D& P : L.P) Z.Add(Land(P.X, P.Y));
	const double St = Total / N;
	Blur(Z, FMath::RoundToInt32(100 / St), 3);
	for (int32 I = 0; I < N; ++I) Z[I] = FMath::Lerp(FMath::Max(Z[I], 4.9), 5.0, Smooth(0.4, 1.3, Ts[I]) * (1 - Smooth(3.5, 5.0, Ts[I]))) + (1 - 0.7 * Smooth(0.8, 1.3, Ts[I]) * (1 - Smooth(4.6, 5.3, Ts[I]))) * 0.75 * FMath::Sin(UE_DOUBLE_TWO_PI * 37 * I / N);
	double Steep = 1;
	for (int32 Pass = 0; Pass < 80 && Steep > 0.094; ++Pass)
	{
		Steep = 0;
		for (int32 I = 0; I < N; ++I) Steep = FMath::Max(Steep, FMath::Abs(Z[(I + 4) % N] - Z[I]) / (4 * St));
		if (Steep > 0.094) Blur(Z, FMath::RoundToInt32(36 / St), 2);
	}
	MinZ = 1e9; MaxZ = -1e9;
	for (int32 I = 0; I < N; ++I)
	{
		Pts.Add(FVector(L.P[I].X, L.P[I].Y, Z[I]));
		MinZ = FMath::Min(MinZ, Z[I]);
		MaxZ = FMath::Max(MaxZ, Z[I]);
	}

	// --- Contour de l'ile : la cote suit la route a distance variable
	ShoreR.Init(0, NA);
	BeachF.Init(0, NA);
	auto Disc = [&](const FVector2D& P, double M)
	{
		const double R = P.Size(), A = FMath::Atan2(P.Y, P.X), Span = R > M ? FMath::Asin(M / R) : UE_DOUBLE_PI;
		const int32 C = FMath::RoundToInt32(A / UE_DOUBLE_TWO_PI * NA), S = FMath::CeilToInt32(Span / UE_DOUBLE_TWO_PI * NA);
		for (int32 Q = C - S; Q <= C + S; ++Q)
		{
			const double B = UE_DOUBLE_TWO_PI * Q / NA, X = P.X * FMath::Cos(B) + P.Y * FMath::Sin(B), Y = P.Y * FMath::Cos(B) - P.X * FMath::Sin(B);
			if (X > 0 && FMath::Abs(Y) < M) { double& Out = ShoreR[(Q + NA * 2) % NA]; Out = FMath::Max(Out, X + FMath::Sqrt(M * M - Y * Y)); }
		}
	};
	for (int32 I = 0; I < N; I += 2)
	{
		const double T = Ts[I], Sand = Smooth(1.0, 1.5, T) * (1 - Smooth(3.4, 3.8, T)), High = Smooth(9.2, 9.6, T) * (1 - Smooth(11.0, 11.5, T));
		double M = 125 + 55 * Noise(L.P[I].X, L.P[I].Y, 240);
		M = FMath::Lerp(M, 66.0, Sand);
		M = FMath::Lerp(M, 88.0, High);
		Disc(L.P[I], M);
		if (T > 1.15 && T < 3.7) BeachF[(FMath::RoundToInt32(FMath::Atan2(L.P[I].Y, L.P[I].X) / UE_DOUBLE_TWO_PI * NA) + NA) % NA] = 1;
	}
	Disc(FVector2D(31, 21) * K, 120);   // le terrain de la Box
	Disc(FVector2D(-56, 19) * K, 62);   // la pointe du phare
	Disc(FVector2D(51, -3) * K, 80);
	for (int32 I = 0; I < NA; ++I)
	{
		const double A = I * 360.0 / NA;
		if (A > 64 && A < 124) BeachF[I] = 1;
		if (A > 20 && A < 52) BeachF[I] = 0.9;
		if (A > 160 && A < 172) BeachF[I] = 0.85;
	}
	Blur(ShoreR, 10, 3);
	Blur(BeachF, 14, 2);
	for (int32 I = 0; I < NA; ++I)
	{
		const double D = (ShoreR[(I + 3) % NA] - ShoreR[(I + NA - 3) % NA]) / (6 * UE_DOUBLE_TWO_PI / NA);
		ShoreK.Add(ShoreR[I] / FMath::Sqrt(ShoreR[I] * ShoreR[I] + D * D));
	}

	// --- Distance a la route, puis relief
	RD.Init(1e6f, Side * Side);
	RI.Init(0, Side * Side);
	const int32 Reach = 21;
	for (int32 Q = 0; Q < N; ++Q)
	{
		const FVector& P = Pts[Q];
		const int32 CI = FMath::RoundToInt32((P.X + Half) / Cell), CJ = FMath::RoundToInt32((P.Y + Half) / Cell);
		for (int32 J = FMath::Max(0, CJ - Reach); J <= FMath::Min(Side - 1, CJ + Reach); ++J)
			for (int32 I = FMath::Max(0, CI - Reach); I <= FMath::Min(Side - 1, CI + Reach); ++I)
			{
				const float D = FMath::Sqrt(FMath::Square(I * Cell - Half - P.X) + FMath::Square(J * Cell - Half - P.Y));
				if (D < RD[J * Side + I]) { RD[J * Side + I] = D; RI[J * Side + I] = Q; }
			}
	}
	Heights.SetNum(Side * Side);
	for (int32 J = 0; J < Side; ++J)
		for (int32 I = 0; I < Side; ++I)
		{
			const double X = I * Cell - Half, Y = J * Cell - Half, D = Shore(X, Y), B = Beach(X, Y);
			const double Sand = D > 0 ? -0.35 + 0.078 * D : -0.35 + 0.05 * D, Rock = D > 0 ? -1 + 1.25 * D : -1 + 0.6 * D;
			double Q = SoftMin(Land(X, Y), FMath::Lerp(Rock, Sand, B), 3);
			for (const FVector& Is : Islets) Q = FMath::Max(Q, 3.3 * (1 - FMath::Square(FVector2D::Distance(FVector2D(X, Y), FVector2D(Is.X, Is.Y) * K) / Is.Z)));
			const double Rr = RD[J * Side + I];
			if (Rr < 200)
			{
				const double Zr = Pts[RI[J * Side + I]].Z, Wd = FMath::Clamp(30 + 1.6 * FMath::Abs(Q - Zr), 30.0, 150.0);
				Q = FMath::Lerp(Zr - 1.25, Q, Smooth(17, 17 + Wd, Rr));
				if (B < 0.5) Q = FMath::Min(Q, -1 + 2.8 * D); // la falaise tombe bien jusqu'a l'eau
			}
			Heights[J * Side + I] = FMath::Max(Q, -14.0);
		}

	// --- Terrains aplanis : volley, box, agres de la plage
	for (const FFlat& Fl : Flats())
	{
		const double Sf = SAtT(Fl.T);
		const FVector Cf = At(Sf) + Right(Sf) * Fl.Lat;
		const double Zf = At(Sf).Z - (Fl.T > 4 ? 0.95 : 1.27);
		for (int32 J = 0; J < Side; ++J)
			for (int32 I = 0; I < Side; ++I)
			{
				const double Rf = FMath::Sqrt(FMath::Square(I * Cell - Half - Cf.X) + FMath::Square(J * Cell - Half - Cf.Y));
				if (Rf < Fl.R + 18 && RD[J * Side + I] > 14) Heights[J * Side + I] = FMath::Lerp(Zf, Heights[J * Side + I], Smooth(Fl.R, Fl.R + 18, Rf));
			}
	}

	double Tight = 1e9, MaxG = 0;
	for (int32 I = 0; I < N; ++I) { Tight = FMath::Min(Tight, 1 / FMath::Max(1e-6, FMath::Abs(Curve(I * St)))); MaxG = FMath::Max(MaxG, FMath::Abs(Grade(I * St))); }
	double Up = 0;
	for (int32 I = 0; I < N; ++I) Up += FMath::Max(0.0, Pt(I + 1).Z - Pt(I).Z);
	UE_LOG(LogTemp, Display, TEXT("MSF route %.0f m, altitude %.0f a %.0f m, D+ %.0f m, pente max %.1f %%, virage le plus serre %.0f m"), Total, MinZ, MaxZ, Up, MaxG * 100, Tight);
}

FVector FMsfIsland::At(double S) const
{
	const double U = FMath::Fmod(FMath::Fmod(S, Total) + Total, Total) / Step();
	const int32 I = FMath::FloorToInt32(U);
	const double F = U - I;
	// Spline : le mouvement reste souple entre deux points.
	const FVector &A = Pt(I - 1), &B = Pt(I), &C = Pt(I + 1), &D = Pt(I + 2);
	return (B * 2 + (C - A) * F + (A * 2 - B * 5 + C * 4 - D) * F * F + (B * 3 - A - C * 3 + D) * F * F * F) * 0.5;
}
FVector FMsfIsland::Dir(double S) const { return (At(S + 3) - At(S - 3)).GetSafeNormal(); }
FVector FMsfIsland::Right(double S) const { return FVector::CrossProduct(FVector::UpVector, Dir(S)).GetSafeNormal(); }
double FMsfIsland::Grade(double S) const { const FVector D = At(S + 8) - At(S - 8); return D.Z / FMath::Max(1.0, D.Size2D()); }
double FMsfIsland::Curve(double S) const { return FVector::CrossProduct(Dir(S - 6).GetSafeNormal2D(), Dir(S + 6).GetSafeNormal2D()).Z / 12; }
double FMsfIsland::TAt(double S) const { return Ts[Wrap(FMath::RoundToInt32(S / Step()))]; }
double FMsfIsland::SAtT(double T) const
{
	T = FMath::Fmod(T + 15, 15);
	for (int32 I = 0; I < Ts.Num(); ++I) if (Ts[I] >= T) return I * Step();
	return 0;
}

int32 FMsfIsland::AngleIndex(double X, double Y) const { return (FMath::FloorToInt32(FMath::Atan2(Y, X) / UE_DOUBLE_TWO_PI * NA) + NA) % NA; }
double FMsfIsland::ShoreRadius(double A) const
{
	const double U = FMath::Fmod(A / UE_DOUBLE_TWO_PI + 2, 1) * NA;
	const int32 I = FMath::FloorToInt32(U) % NA;
	return FMath::Lerp(ShoreR[I], ShoreR[(I + 1) % NA], U - FMath::FloorToDouble(U));
}
double FMsfIsland::Shore(double X, double Y) const { return (ShoreRadius(FMath::Atan2(Y, X)) - FMath::Sqrt(X * X + Y * Y)) * ShoreK[AngleIndex(X, Y)]; }
double FMsfIsland::Beach(double X, double Y) const { return BeachF[AngleIndex(X, Y)]; }

double FMsfIsland::Ground(double X, double Y) const
{
	const double U = FMath::Clamp((X + Half) / Cell, 0.0, Side - 1.001), W = FMath::Clamp((Y + Half) / Cell, 0.0, Side - 1.001);
	const int32 I = int32(U), J = int32(W);
	const double F = U - I, G = W - J;
	// Meme decoupe en triangles que le modele affiche.
	return F + G < 1 ? H(I, J) + (H(I + 1, J) - H(I, J)) * F + (H(I, J + 1) - H(I, J)) * G
		: H(I + 1, J + 1) + (H(I, J + 1) - H(I + 1, J + 1)) * (1 - F) + (H(I + 1, J) - H(I + 1, J + 1)) * (1 - G);
}

double FMsfIsland::RoadDist(double X, double Y, int32& Index) const
{
	const int32 I = FMath::Clamp(FMath::RoundToInt32((X + Half) / Cell), 0, Side - 1), J = FMath::Clamp(FMath::RoundToInt32((Y + Half) / Cell), 0, Side - 1);
	Index = RI[J * Side + I];
	if (RD[J * Side + I] > 190) return RD[J * Side + I];
	double Best = 1e9;
	const int32 C = Index;
	for (int32 Q = C - 6; Q <= C + 6; ++Q)
	{
		const double D = FVector::Dist2D(Pt(Q), FVector(X, Y, 0));
		if (D < Best) { Best = D; Index = Wrap(Q); }
	}
	return Best;
}

double FMsfIsland::VergeZ(double L)
{
	L = FMath::Abs(L);
	return L < 3.6 ? 0 : L < 5 ? -0.05 * (L - 3.6) / 1.4 : -0.05 - 0.9 * FMath::Min(L - 5, 9.0) / 9;
}

double FMsfIsland::Surface(double X, double Y) const
{
	int32 I;
	const double D = RoadDist(X, Y, I);
	return D < 14 ? Pt(I).Z + VergeZ(D) : Ground(X, Y);
}
