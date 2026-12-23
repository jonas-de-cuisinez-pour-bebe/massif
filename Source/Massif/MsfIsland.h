#pragma once
#include "CoreMinimal.h"

namespace Msf
{
	constexpr double K = 22.0;      // une unite de la maquette vaut 22 m
	constexpr int32 Side = 291;     // sommets par cote de la grille du relief
	constexpr double Cell = 10.0;
	constexpr double Half = (Side - 1) * Cell * 0.5;
	double Noise(double X, double Y, double Size);
	double Smooth(double A, double B, double X);
}

namespace MsfExport { void Island(); }

/** Geographie de Massif : contour de l'ile, volcan, route. En metres, Z = altitude. */
class FMsfIsland
{
public:
	static const FMsfIsland& Get();

	double Length() const { return Total; }
	int32 Num() const { return Pts.Num(); }
	double Step() const { return Total / Pts.Num(); }
	int32 Wrap(int32 I) const { return ((I % Num()) + Num()) % Num(); }
	const FVector& Pt(int32 I) const { return Pts[Wrap(I)]; }
	FVector At(double S) const;
	FVector Dir(double S) const;
	FVector Right(double S) const;
	double Grade(double S) const;
	/** Courbure signee en 1/m, positive si la route tourne a droite. */
	double Curve(double S) const;
	/** Le parcours est decoupe en 15 troncons (T de 0 a 15), un par point de la maquette. */
	double SAtT(double T) const;
	double TAt(double S) const;
	double MinZ = 0, MaxZ = 0;

	/** Distance a la cote : positive a terre, negative en mer. */
	double Shore(double X, double Y) const;
	/** 0 = cote rocheuse, 1 = plage. */
	double Beach(double X, double Y) const;
	double ShoreRadius(double Angle) const;
	double H(int32 I, int32 J) const { return Heights[FMath::Clamp(J, 0, Msf::Side - 1) * Msf::Side + FMath::Clamp(I, 0, Msf::Side - 1)]; }
	double Ground(double X, double Y) const;
	/** Sol visible : talus de la route compris. */
	double Surface(double X, double Y) const;
	double RoadDist(double X, double Y, int32& Index) const;
	static double VergeZ(double Lateral);
	static FVector Volcano() { return FVector(0, -28 * Msf::K, 0); }

	struct FZone { double T; const TCHAR* Name; };
	static TConstArrayView<FZone> Zones();
	const TCHAR* ZoneAt(double S) const;
	/** Terrains aplanis a cote de la route : volley, box, agres. */
	struct FFlat { double T, Lat, R; };
	static TConstArrayView<FFlat> Flats();

private:
	friend void MsfExport::Island();
	FMsfIsland();
	static double Land(double X, double Y);
	int32 AngleIndex(double X, double Y) const;
	TArray<FVector> Pts;
	TArray<double> Ts, ShoreR, ShoreK, BeachF, Heights;
	TArray<float> RD;
	TArray<int32> RI;
	double Total = 0;
};
