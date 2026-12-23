#include "MsfClock.h"
#include "MsfEcran.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"

bool UMsfClock::UpdateTimeStep(UEngine*)
{
	UpdateApplicationLastTime();
	double Now = FPlatformTime::Seconds();
	// Personne ne pedale : le jeu somnole. Cache, il se reveille des qu'on revient le voir.
	while (Rest > 0 && Last > 0 && Now - Last < Rest && !(Rest > 0.1 && MsfEcran::Seen())) { FPlatformProcess::SleepNoStats(float(FMath::Min(0.04, Rest - (Now - Last)))); Now = FPlatformTime::Seconds(); }
	// Fenetre cachee : l'ecran ne retient plus le jeu, on ne laisse pas la carte chauffer pour rien.
	if (Last > 0 && Mean < 0.94 * Beat && Now - Last < Beat) { FPlatformProcess::SleepNoStats(float(Beat - (Now - Last))); Now = FPlatformTime::Seconds(); }
	const double Real = Last > 0 ? FMath::Clamp(Now - Last, 1e-4, 0.4) : Beat;
	Last = Now;
	Mean += (FMath::Min(Real, 0.1) - Mean) * 0.04;
	const double Ratio = Mean / Beat, Whole = FMath::Max(1.0, FMath::RoundToDouble(Ratio));
	double Step = Real;
	if (FMath::Abs(Ratio - Whole) < 0.06 && Real < 0.12)
	{
		Debt += Real;
		const double N = FMath::Max(1.0, FMath::RoundToDouble(Debt / Beat));
		Step = N * Beat;
		Debt = FMath::Max(-Beat, (Debt - Step) * 0.97);
	}
	else Debt = 0;
	FApp::SetDeltaTime(Step);
	FApp::SetCurrentTime(Now);
	return false;
}
