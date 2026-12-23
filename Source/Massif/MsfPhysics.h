#pragma once
#include "CoreMinimal.h"

/** Un cycliste sur la route : puissance, pente, air et roulement. */
struct FMsfPhysics
{
	double MassKg = 83, Crr = 0.004, CdA = 0.32, Rho = 1.2, Efficiency = 0.97;
	double Step(double V, double Watts, double Grade, double Dt) const
	{
		const double A = FMath::Atan(Grade);
		const double Resist = MassKg * 9.81 * (FMath::Sin(A) + Crr * FMath::Cos(A)) + 0.5 * Rho * CdA * V * V;
		const double Drive = FMath::Min(Watts * Efficiency / FMath::Max(V, 0.5), 90 + 0.25 * Watts); // assez pour monter au col a 60 W, sans fleche au depart : on n'appuie pas plus que son poids
		return FMath::Clamp(V + (Drive - Resist) / MassKg * Dt, 0.0, 25.0);
	}
	/** Dans les virages serres, on freine comme dans la vraie vie. */
	static double CornerLimit(double Curve) { return FMath::Sqrt(5.2 / FMath::Max(1e-4, FMath::Abs(Curve))); }
	static double CadenceFor(double Watts, double Grade) { return Watts < 5 ? 0.0 : FMath::Clamp(88 - 260 * FMath::Max(0.0, Grade) + Watts * 0.02, 55.0, 110.0); }
};
