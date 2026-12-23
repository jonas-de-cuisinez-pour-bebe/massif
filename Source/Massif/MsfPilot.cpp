#include "MsfPilot.h"
#include "MsfIsland.h"
#include "MsfPhysics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

static const TCHAR* Sec = TEXT("Massif");

void FMsfPilot::Start(bool bPlay)
{
	double Fake = 0;
	FParse::Value(FCommandLine::Get(), TEXT("trainer="), Fake); // « -trainer=160 » : un cycliste imaginaire de 160 W
	if (!bPlay && Fake <= 0) return;
	bOn = true;
	FString Known;
	bFriend = GConfig->GetString(Sec, TEXT("HomeTrainer"), Known, GGameUserSettingsIni) && !Known.IsEmpty();
	GConfig->GetDouble(Sec, TEXT("Developpement"), Legs.developpement, GGameUserSettingsIni);
	GConfig->GetBool(Sec, TEXT("BoiteAutomatique"), Box.automatique, GGameUserSettingsIni);
	if (bFriend)
	{
		if (GConfig->GetDouble(Sec, TEXT("FreinAirObei"), Box.loi.obei, GGameUserSettingsIni)) // sans lui, la loi gardee vient d'une vieille version qui se trompait
		{
			GConfig->GetDouble(Sec, TEXT("FreinMasse"), Box.loi.masse, GGameUserSettingsIni);
			GConfig->GetDouble(Sec, TEXT("FreinFrottement"), Box.loi.frottement, GGameUserSettingsIni);
			Box.loi.connue();
		}
		if (GConfig->GetDouble(Sec, TEXT("CadencePreferee"), Box.base, GGameUserSettingsIni)) Box.gout = Box.base;
	}
	MsfTrainer::Start(Known, Fake);
}

void FMsfPilot::Stop()
{
	if (!bOn) return;
	MsfTrainer::Stop();
	if (Lines) Log(0, 0, {});
	if (Lines < 60 || Sense.Id == TEXT("essai")) return; // moins d'une minute de pedalage : rien a retenir
	GConfig->SetString(Sec, TEXT("HomeTrainer"), *Sense.Id, GGameUserSettingsIni);
	GConfig->SetDouble(Sec, TEXT("Developpement"), Legs.developpement, GGameUserSettingsIni);
	GConfig->SetBool(Sec, TEXT("BoiteAutomatique"), Box.automatique, GGameUserSettingsIni);
	GConfig->SetDouble(Sec, TEXT("FreinMasse"), Box.loi.masse, GGameUserSettingsIni);
	GConfig->SetDouble(Sec, TEXT("FreinFrottement"), Box.loi.frottement, GGameUserSettingsIni);
	GConfig->SetDouble(Sec, TEXT("FreinAirObei"), Box.loi.obei, GGameUserSettingsIni);
	GConfig->SetDouble(Sec, TEXT("CadencePreferee"), Box.base, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool FMsfPilot::Shift(int32 D)
{
	if (Sense.State != MsfTrainer::EState::Ready) bHand = false; // liaison perdue : les fleches rendent la main au clavier
	if (bHand) Box.change(D); else bKeys = true;
	return bHand;
}

void FMsfPilot::Tick(double Dt, double S, double V, bool bPaused)
{
	if (!bOn) return;
	Sense = MsfTrainer::Read();
	const bool bLive = Sense.State == MsfTrainer::EState::Ready && Sense.Age < 3;
	bWheel |= Sense.Kmh > 1;
	if (Sense.Heard != Heard)
	{
		Heard = Sense.Heard;
		if (Sense.Cadence < 0) Legs.mesure(FPlatformTime::Seconds() - Sense.Age, Sense.Kmh, Sense.Watts);
		else if (Sense.Cadence > 45 && Sense.Kmh > 8) Legs.developpement += (FMath::Clamp(Sense.Kmh / 3.6 * 60 / Sense.Cadence, 2.5, 12.0) - Legs.developpement) * 0.05;
	}
	// Le frein obeit avec pres d'une seconde de retard : on lui donne la pente ou le velo sera alors.
	const FMsfIsland& I = FMsfIsland::Get();
	const double At = S + V * 0.9;
	Slope = (I.Grade(At - 4) + I.Grade(At) * 2 + I.Grade(At + 4)) / 4;
	const bool bGuess = Sense.Cadence < 0 && bWheel;
	Watts = bLive && (!bGuess || Legs.tournent) ? Sense.Watts : 0;
	Cadence = !bLive ? 0 : bGuess ? Legs.cadence : Sense.Cadence >= 0 ? Sense.Cadence : FMsfPhysics::CadenceFor(Sense.Watts, Slope);
	bPush = bLive && (bGuess ? Legs.tournent : Cadence > 15 && (Watts > 5 || Sense.Kmh > 3));
	if (!bHand && bPush && (Watts > 15 || Sense.Kmh > 3)) { bHand = true; Age = 0; } // des le premier coup de pedale
	bWait = Sense.State == MsfTrainer::EState::Ready && !bHand && !bKeys;
	Age += Dt;
	const int32 D = Sense.Shifts - Shifts, A = Sense.Autos - Autos, L = Sense.Looks - Looks;
	Shifts = Sense.Shifts; Autos = Sense.Autos; Looks = Sense.Looks;
	if (bMenu) { Moves += D + A; Oks += L; }
	else { if (D) Box.change(D); if (A) Auto(); Views += L; }
	Box.loi.raide = FMath::Min(Sense.Steepest, 0.2);
	const boite::Frein F = Box.pas(Dt, Watts, Cadence, Sense.Kmh / 3.6, Legs.developpement, bPaused ? 0 : Slope);
	MsfTrainer::Feel(F.pente, F.roulement, F.air);
	if (bHand) Log(Dt, V, F);
}

/** Une ligne par seconde dans trainer.txt : de quoi comprendre une sortie apres coup. Le fichier reste sur ce Mac. */
void FMsfPilot::Log(double Dt, double V, const boite::Frein& F)
{
	Second += Dt;
	if (Dt > 0 && Second < 1) return;
	Second = 0;
	if (!Lines && Page.IsEmpty()) Page = FString::Printf(TEXT("--- %s, %s\nsecondes | home trainer : W, km/h, tr/min | route : pente, km/h | frein : pente, air | vitesse, effort, gout | loi : masse, frottement | mesures, coupures, boitiers, bouton\n"), *FDateTime::Now().ToString(TEXT("%d/%m %H:%M")), *Sense.Name);
	if (Dt > 0)
	{
		Page += FString::Printf(TEXT("%6.0f | %4.0f %5.2f %3.0f | %5.1f %4.1f | %4.1f %.2f | %2d%s %3.0f %3.0f | %.0f %.1f | %d %d %d %04x\n"), Age, Sense.Watts, Sense.Kmh, Cadence, Slope * 100, V * 3.6, F.pente * 100, F.air,
			Box.vitesse + 1, Box.automatique ? TEXT("a") : TEXT("m"), Box.effort, Box.gout, Box.loi.masse, Box.loi.frottement, Sense.Heard, Sense.Drops, Sense.Pods, Sense.Press);
		if (++Lines % 30) return;
	}
	const FString File = FPaths::ProjectSavedDir() / TEXT("trainer.txt");
	if (IFileManager::Get().FileSize(*File) > 3000000) IFileManager::Get().Delete(*File);
	FFileHelper::SaveStringToFile(Page, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	Page.Reset();
}

FString FMsfPilot::Line(int32& Mood) const
{
	Mood = 0;
	if (!bOn) return FString();
	switch (Sense.State)
	{
	case MsfTrainer::EState::Asking: return TEXT("Autorise le Bluetooth");
	case MsfTrainer::EState::Denied: Mood = -1; return bFriend || Sense.Since < 60 ? TEXT("Bluetooth refusé par macOS") : TEXT("");
	case MsfTrainer::EState::Off: Mood = -1; return bFriend ? TEXT("Bluetooth du Mac éteint") : TEXT("");
	case MsfTrainer::EState::Search:
		if (Sense.Since < 15) return TEXT("Je cherche ton home trainer");
		return bFriend || Sense.Since < 60 ? TEXT("Introuvable : Zwift ouvert ?") : TEXT("");
	case MsfTrainer::EState::Join: return TEXT("Trouvé, je le relie");
	case MsfTrainer::EState::Lost: Mood = -1; return TEXT("Liaison perdue, je cherche");
	case MsfTrainer::EState::Ready: break;
	}
	Mood = 1;
	if (!bHand) return TEXT("C'est relié : pédale !");
	if (!Sense.bBrake) return TEXT("Relié, sans frein réglable");
	return FString::Printf(TEXT("Vitesse %d, %s"), Box.vitesse + 1, Box.automatique ? TEXT("automatique") : TEXT("manuelle"));
}
