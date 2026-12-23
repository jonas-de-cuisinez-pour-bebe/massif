// Le vrai pilote du jeu (MsfTrainer.cpp et MsfPilot.cpp) avec le cycliste imaginaire, sur la vraie route de l'ile, en accelere. pilote.mjs joue la meme partie avec le JavaScript et compare.
//   pilote <route.f64>     (tour, nombre de points, puis x y z de chacun)
#include "CoreMinimal.h"
#include "../../Source/Massif/MsfTrainer.cpp"
#include "../../Source/Massif/MsfPilot.cpp"
#include "../../Source/Massif/MsfIsland.h"

// L'ile, sans le bruit d'Unreal qui l'a faite : ses points viennent de l'export. logique.mjs verifie le reste de sa geographie.
static std::vector<double> Lu;
FMsfIsland::FMsfIsland() {}
const FMsfIsland& FMsfIsland::Get() { static FMsfIsland I; return I; }
void MsfExport::Island() { FMsfIsland& I = const_cast<FMsfIsland&>(FMsfIsland::Get()); I.Total = Lu[0]; for (size_t k = 2; k + 2 < Lu.size(); k += 3) I.Pts.Add(FVector(Lu[k], Lu[k + 1], Lu[k + 2])); }
FVector FMsfIsland::At(double S) const
{
	const double U = FMath::Fmod(FMath::Fmod(S, Total) + Total, Total) / Step(); const int32 I = FMath::FloorToInt32(U); const double F = U - I; const FVector &A = Pt(I - 1), &B = Pt(I), &C = Pt(I + 1), &D = Pt(I + 2);
	return (B * 2 + (C - A) * F + (A * 2 - B * 5 + C * 4 - D) * F * F + (B * 3 - A - C * 3 + D) * F * F * F) * 0.5;
}
double FMsfIsland::Grade(double S) const { const FVector D = At(S + 8) - At(S - 8); return D.Z / FMath::Max(1.0, D.Size2D()); }

int main(int, char** a)
{
	{ FILE* f = fopen(a[1], "rb"); double x; while (fread(&x, 8, 1, f) == 1) Lu.push_back(x); fclose(f); }
	MsfExport::Island();
	FCommandLine::S() = "-trainer=160 -pauses=40:55:120:140";
	FMsfPilot P; P.Start(false);
	const double Dt = 1 / 60.0; bool bPause = false;
	std::printf("[");
	for (int k = 0; k < 60 * 340; ++k)
	{
		const double t = k * Dt; GHeure += Dt;
		auto a_ = [&](double s) { return k == int(s * 60); };
		if (a_(70)) { P.Shift(1); P.Shift(1); } if (a_(90)) P.Shift(-1);
		if (a_(100) || a_(110)) P.Auto();
		if (a_(150)) Now.Shifts += 2;
		if (a_(160)) { P.bMenu = true; Now.Shifts -= 1; ++Now.Looks; } if (a_(165)) P.bMenu = false;
		if (a_(170)) ++Now.Looks; if (a_(172)) ++Now.Autos; if (a_(176)) ++Now.Autos;
		if (a_(180)) bPause = true; if (a_(190)) bPause = false;
		if (a_(200)) { Now.State = MsfTrainer::EState::Lost; Now.bBrake = false; Now.Watts = 0; Ghost.Watts = 0; } if (a_(205)) P.Shift(1);
		if (a_(215)) { Now.State = MsfTrainer::EState::Ready; Now.bBrake = true; Ghost.Watts = 160; Ghost.At = 0; }
		if (a_(270)) Now.Cadence = 88; if (a_(300)) Now.Steepest = 0.2;
		const double S = 880 + 7.1 * t + 40 * std::sin(t / 23), V = 7.1 + 40 / 23.0 * std::cos(t / 23);
		P.Tick(Dt, S, V, bPause);
		if (k % 6) continue;
		int32 M = 0; P.Line(M); const boite::Boite& B = P.Box;
		const double L[] = { P.Watts, P.Cadence, double(P.bPush), double(P.bHand), double(P.bWait), P.Age, double(P.Moves), double(P.Oks), double(P.Views), double(B.vitesse), double(B.automatique), B.effort, B.gout, B.base, B.loi.masse, B.loi.frottement, B.loi.obei, Wish.pente, Wish.roulement, Wish.air, P.Sense.Kmh, P.Sense.Watts, double(P.Sense.Heard), P.Legs.developpement, Ghost.V, Ghost.Pull, double(M) };
		for (const double& x : L) std::printf("%s%.17g", k || &x != L ? "," : "", x);
	}
	std::printf("]\n");
	return 0;
}
