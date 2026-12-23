#include "MsfRider.h"
#include "MsfClock.h"
#include "MsfEcran.h"
#include "MsfExport.h"
#include "MsfIsland.h"
#include "MsfPeople.h"
#include "MsfPhysics.h"
#include "MsfWorld.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "DynamicResolutionState.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "PipelineStateCache.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"
#include "Engine/GameViewportClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

static constexpr int32 DownCount = 6, PushCount = 6, RestCount = 4; // poser le pied ; s'elancer ; se redresser, respirer, regarder la vue, regarder le guidon
static int32 PoseCount() { return MsfExport::On() ? 16 : 32; } // un tour de pedale ; M_Corps fait le chemin entre deux poses. Le navigateur en telecharge deux fois moins
static int32 CastCount() { return PoseCount() + DownCount + PushCount + RestCount; }
static constexpr double Lane = 1.6; // on roule a droite

/** Journal et fichier a la fois : l'application finale n'ecrit pas de journal. */
static void Note(const FString& Line)
{
	UE_LOG(LogTemp, Display, TEXT("MSF %s"), *Line);
	FFileHelper::SaveStringToFile(Line + LINE_TERMINATOR, *(FPaths::ProjectSavedDir() / TEXT("mesure.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}

void MsfNote(const FString& Line) { Note(Line); }

static void Tune(const TCHAR* Name, const TCHAR* Value)
{
	if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(Name)) C->Set(Value, ECVF_SetByConsole);
}

AMsfRider::AMsfRider()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Sol"));
	auto Part = [this](const TCHAR* Name)
	{
		auto* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	Body = Part(TEXT("Corps"));
	Bike = Part(TEXT("Velo"));
	Wheels[0] = Part(TEXT("RoueArriere"));
	Wheels[1] = Part(TEXT("RoueAvant"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);
	Camera->bConstrainAspectRatio = false;
}

void AMsfRider::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	for (EInputEvent E : { IE_Pressed, IE_Repeat })
	{
		Input->BindKey(EKeys::Up, E, this, &AMsfRider::More);
		Input->BindKey(EKeys::Down, E, this, &AMsfRider::Less);
	}
	Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AMsfRider::Pause);
	Input->BindKey(EKeys::C, IE_Pressed, this, &AMsfRider::NextView);
	Input->BindKey(EKeys::N, IE_Pressed, this, &AMsfRider::NextZone);
	Input->BindKey(EKeys::P, IE_Pressed, this, &AMsfRider::SwapRider);
	Input->BindKey(EKeys::H, IE_Pressed, this, &AMsfRider::ToggleHud);
	Input->BindKey(EKeys::F, IE_Pressed, this, &AMsfRider::FullScreen);
	Input->BindKey(EKeys::B, IE_Pressed, this, &AMsfRider::Gears);
	for (EInputEvent E : { IE_Pressed, IE_Repeat })
	{
		Input->BindKey(EKeys::Left, E, this, &AMsfRider::ChooseBack);
		Input->BindKey(EKeys::Right, E, this, &AMsfRider::ChooseNext);
	}
	Input->BindKey(EKeys::Tab, IE_Pressed, this, &AMsfRider::ChooseNext);
	Input->BindKey(EKeys::Enter, IE_Pressed, this, &AMsfRider::Confirm);
	Input->BindKey(EKeys::Escape, IE_Pressed, this, &AMsfRider::Escape);
	Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AMsfRider::Click);
	Input->BindKey(EKeys::V, IE_Pressed, this, &AMsfRider::PasteKey);
}

static corps::Look Kit(bool bWoman)
{
	corps::Look L = MsfPeople::Look(bWoman ? 62 : 60, bWoman, corps::VELO);
	L.c1 = 0xC8450F; L.c2 = 0xE3A72F; L.c3 = 0xF4E9D5; L.c4 = 0x1F6F78;
	return L;
}

/** Une etape de chargement par image : l'affiche reste vivante pendant que l'ile se construit. */
bool AMsfRider::Load()
{
	if (!Island->Load()) { Progress = 0.82 * Island->Progress(); Doing = Island->Doing(); return false; }
	Doing = TEXT("On gonfle les pneus");
	UMaterialInterface* M = Island->Mat(TEXT("M_Objets"));
	if (!Studio.Step(this, Island->Mat(TEXT("M_Corps")), Poses)) { Progress = 0.82 + 0.18 * Studio.Progress(); return false; }
	for (int32 K = 0; K < 2; ++K) { FMsfMesh B; MsfPeople::Bike(B, Kit(K == 1)); Bikes[K] = B.Build(this, M); if (MsfExport::On()) MsfExport::Card(TEXT("velos"), MsfExport::Shape(B)); }
	FMsfMesh W;
	MsfPeople::Wheel(W);
	UStaticMesh* Wh = W.Build(this, M);
	if (MsfExport::On()) MsfExport::Set(TEXT("roue"), MsfExport::Shape(W));
	for (UStaticMeshComponent* C : Wheels) C->SetStaticMesh(Wh);
	Wheels[0]->SetRelativeLocation(MsfPeople::RearAxle);
	Wheels[1]->SetRelativeLocation(MsfPeople::FrontAxle);
	Dress();
	Progress = 1; Doing = TEXT("En selle !");
	if (MsfExport::On()) Export();
	if (bTour) Note(FString::Printf(TEXT("baigneuses : %d en une-piece, %d en deux-pieces"), Island->Bathers[0], Island->Bathers[1]));
	return true;
}

void AMsfRider::Dress()
{
	if (Poses.Num() < 2 * CastCount()) return;
	Body->SetStaticMesh(Poses[bWoman ? CastCount() : 0]);
	Bike->SetStaticMesh(Bikes[bWoman ? 1 : 0]);
}

void AMsfRider::Goto(double T)
{
	S = FMsfIsland::Get().SAtT(T);
	V = FMath::Max(V, 6.0);
	if (Stance.etat != arret::ROULE) Stance.enRoute();
	Zone.Empty();
}

/** Sur la ligne : du plat, une ligne droite, la mer a droite. Il attend, pied a terre. */
void AMsfRider::Stand()
{
	S = FMsfIsland::Get().SAtT(1.95);
	V = 0; Target = 0; Watts = 0; Cadence = 0;
	Stance.enPlace();
	Zone.Empty();
}

void AMsfRider::More()
{
	if (Closed()) { Choose(-1); return; }
	if (Pilot.Shift(1)) return;
	Target = Target < 5 ? FMath::Max(Cruise, 50.0) : FMath::Min(Target + 10, 600.0); // a l'arret, un seul appui suffit pour repartir
	Cruise = Target;
}

void AMsfRider::Less()
{
	if (Closed()) { Choose(1); return; }
	if (Pilot.Shift(-1)) return;
	Target = Target < 35 ? 0 : Target - 10;
	if (Target >= 50) Cruise = Target;
}

void AMsfRider::NextZone()
{
	if (Closed()) return;
	Log.ferme(Here()); // un saut n'est pas une route : le fichier de la seance y change de morceau
	const double T = FMsfIsland::Get().TAt(S);
	double Best = FMsfIsland::Zones()[0].T + 15;
	for (const FMsfIsland::FZone& Z : FMsfIsland::Zones()) if (Z.T > T + 0.05 && Z.T < Best) Best = Z.T;
	Goto(FMath::Fmod(Best + 0.01, 15.0));
}

/** Au prochain lancement, le moteur doit ouvrir une simple fenetre : on lui garde ce reglage ; le choix du joueur est note a part. */
static void OpenSmall(UGameUserSettings* U)
{
	U->SetFullscreenMode(EWindowMode::Windowed);
	U->SetScreenResolution(FIntPoint(1470, 860));
	U->SaveSettings();
}

void AMsfRider::BeginPlay()
{
	Super::BeginPlay();
	if (UGameUserSettings* U = GEngine->GetGameUserSettings()) if (U->GetFullscreenMode() != EWindowMode::Windowed) OpenSmall(U);
	Island = GetWorld()->SpawnActor<AMsfWorld>();
	Studio.Name = TEXT("cyclistes");
	Studio.FarScreen = 0.06f;
	for (int32 K = 0; K < 2; ++K)
	{
		const corps::Look L = Kit(K == 1);
		for (int32 I = 0; I < PoseCount(); ++I) { const double A = double(I) / PoseCount(), B = double((I + 1) % PoseCount()) / PoseCount(); Studio.Shots.Add({ L, corps::pedalage(L, A), corps::pedalage(L, B), 1.0, corps::DEBOUT, A, B }); }
		auto Step = [&](const corps::Halte& A, const corps::Halte& B) { Studio.Shots.Add({ L, A.q, B.q, 1.0, corps::DEBOUT, A.tour, B.tour }); };
		for (int32 I = 0; I < DownCount; ++I) Step(corps::halte(L, double(I) / DownCount), corps::halte(L, double(I + 1) / DownCount));
		for (int32 I = 0; I < PushCount; ++I) Step(corps::elance(L, double(I) / PushCount), corps::elance(L, double(I + 1) / PushCount));
		Step(corps::halte(L, 1), corps::halte(L, 2));
		for (int32 I = 0; I < 3; ++I) Step(corps::halte(L, 2), corps::patiente(L, I));
		if (K) continue;
		for (int32 I = 0; I <= DownCount; ++I) DownTilt.Add(corps::halte(L, double(I) / DownCount).penche);
		for (int32 I = 0; I <= PushCount; ++I) PushTilt.Add(corps::elance(L, double(I) / PushCount).penche);
	}
	Goto(0.9);
	FString Path, Trials;
	bMeasure = FParse::Param(FCommandLine::Get(), TEXT("mesure"));
	bTour = FParse::Value(FCommandLine::Get(), TEXT("vues="), Path);
	if (bMeasure)
	{
		const TPair<const TCHAR*, double> L[] = { {TEXT("Depart"), 0.92}, {TEXT("Plage"), 1.95}, {TEXT("Marche"), 3.42}, {TEXT("Box"), 4.52}, {TEXT("Ananas"), 5.6}, {TEXT("Montee"), 7.5}, {TEXT("Col"), 8.95}, {TEXT("Corniche"), 9.9}, {TEXT("Fanjans"), 11.6}, {TEXT("Baie"), 13.2} };
		for (const auto& P : L) { FStop& A = Stops.AddDefaulted_GetRef(); A.Name = P.Key; A.T = P.Value; A.Cam = 0; }
	}
	if (FParse::Value(FCommandLine::Get(), TEXT("essais="), Trials))
	{
		// Banc d'essai : au meme endroit, un reglage par ligne : nom|variable valeur|variable valeur
		double At = 11.6;
		FParse::Value(FCommandLine::Get(), TEXT("lieu="), At);
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *Trials);
		for (const FString& Line : Lines)
		{
			TArray<FString> W;
			if (Line.ParseIntoArray(W, TEXT("|")) == 0) continue;
			FStop& A = Stops.AddDefaulted_GetRef();
			A.Name = W[0]; A.T = At; A.Cam = 0;
			for (int32 I = 1; I < W.Num(); ++I) A.Set.Add(W[I].TrimStartAndEnd());
		}
		bMeasure = true; Warm = 1.4; Span = 2.4;
	}
	int32 Minutes = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("endurance="), Minutes))
	{
		// Longue sortie : on roule normalement et on note la fluidite toutes les 30 secondes (le Mac n'a pas de ventilateur).
		for (int32 K = 1; K <= Minutes * 2; ++K) { FStop& A = Stops.AddDefaulted_GetRef(); A.Name = FString::Printf(TEXT("%d min %02d"), K / 2, K % 2 * 30); A.T = -1; }
		bMeasure = true; Warm = 0; Span = 30;
	}
	bKeys = FParse::Param(FCommandLine::Get(), TEXT("touches"));
	if (FParse::Value(FCommandLine::Get(), TEXT("joue="), Trials))
	{
		TArray<FString> Lines, W;
		FFileHelper::LoadFileToStringArray(Lines, *Trials);
		for (const FString& Line : Lines)
		{
			if (Line.IsEmpty() || Line.StartsWith(TEXT("#")) || Line.ParseIntoArrayWS(W) < 2) continue;
			FCue& C = Cues.AddDefaulted_GetRef();
			C.At = FCString::Atod(*W[0]); C.Verb = W[1];
			for (int32 K = 2; K < W.Num(); ++K) C.Arg += (K > 2 ? TEXT(" ") : TEXT("")) + W[K];
		}
		bCues = true;
	}
	bWide = FParse::Param(FCommandLine::Get(), TEXT("plein"));
	const bool bForced = bWide;
	int32 Seconds = 0, Sharpest = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("nettete="), Sharpest)) Tune(TEXT("r.DynamicRes.MaxScreenPercentage"), *FString::FromInt(Sharpest));
	if (FParse::Value(FCommandLine::Get(), TEXT("boucle="), Seconds)) { Lap = FMsfIsland::Get().Length() / FMath::Max(20, Seconds); Goto(0.02); }
	MsfEcran::Start();
	// Le moteur a ouvert une fenetre ; le plein ecran attend que le jeu soit au premier plan (demande trop tot, macOS ne repond jamais et tout se fige).
	bPlay = !bMeasure && !bTour && !bKeys && !bCues && Lap <= 0 && !MsfExport::On();
	if (bPlay && !bForced)
	{
		bWide = true;
		GConfig->GetBool(TEXT("Massif"), TEXT("PleinEcran"), bWide, GGameUserSettingsIni);
		if (FParse::Param(FCommandLine::Get(), TEXT("windowed"))) bWide = false;
	}
	if (bPlay || bCues || FParse::Param(FCommandLine::Get(), TEXT("depart"))) Stand();
	Pilot.Start(bPlay);
	// Pour jouer : une image par rafraichissement de l'ecran. Pour mesurer : le cout reel, sans synchro ni resolution automatique.
	const bool bRaw = bMeasure && !Minutes && !FParse::Param(FCommandLine::Get(), TEXT("auto"));
	Tune(TEXT("r.VSync"), bRaw ? TEXT("0") : TEXT("1"));
	if (!bRaw && !FParse::Param(FCommandLine::Get(), TEXT("brut")))
	{
		Pulse = NewObject<UMsfClock>(GEngine);
		Pulse->Beat = 1 / MsfEcran::Hz();
		GEngine->SetCustomTimeStep(Pulse);
	}
	if (bRaw) Tune(TEXT("r.DynamicRes.OperationMode"), TEXT("0"));
	if (bTour)
	{
		// Une prise de vue par ligne : nom, T du cycliste, puis « cam n [elle] », « route T lat h T lat h champ » ou « abs x y z x y z champ »,
		// et « velo x y z x y z champ [elle] [instant du pedalage] » : camera dans le repere du velo, en metres (avant, droite, haut).
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *Path);
		for (const FString& Full : Lines)
		{
			// Reglages du moteur en fin de ligne : « | variable valeur | variable valeur »
			TArray<FString> W, Extra;
			Full.ParseIntoArray(Extra, TEXT("|"));
			if (!Extra.Num()) continue;
			const FString Line = Extra[0];
			Extra.RemoveAt(0);
			Line.ParseIntoArrayWS(W);
			if (W.Num() < 4 || W[0].StartsWith(TEXT("#"))) continue;
			FStop& A = Stops.AddDefaulted_GetRef();
			A.Name = W[0]; A.T = FCString::Atod(*W[1]);
			for (const FString& X : Extra) A.Set.Add(X.TrimStartAndEnd());
			if (W[2] == TEXT("cam")) A.Cam = FCString::Atoi(*W[3]);
			A.bAbs = W[2] == TEXT("abs"); A.bBike = W[2] == TEXT("velo");
			for (int32 I = 3; I < W.Num(); ++I) A.N.Add(FCString::Atod(*W[I]));
			if (A.Cam < 0 && A.N.Num() < 7) Stops.Pop();
		}
	}
	Last = FPlatformTime::Seconds();
}

void AMsfRider::Ride(double Dt)
{
	const FMsfIsland& I = FMsfIsland::Get();
	static const FMsfPhysics F;
	Watts = Closed() ? FMath::FInterpTo(Watts, 0.0, Dt, 4) : Pilot.bHand ? FMath::FInterpTo(Watts, Pilot.Watts, Dt, 2.5) : FMath::FInterpTo(Watts, Pilot.bWait ? 0.0 : Target, Dt, 1.5);
	// On freine avant une epingle, pas dedans.
	double Limit = 1e9;
	for (int32 K = 0; K < 12; ++K) Limit = FMath::Min(Limit, FMath::Sqrt(FMath::Square(FMsfPhysics::CornerLimit(I.Curve(S + K * 4))) + 2 * 3.2 * K * 4));
	bPush = !Closed() && (Pilot.bHand ? Pilot.bPush : !Pilot.bWait && Target > 5);
	double Moved = 0;
	if (Stance.roule()) for (double Left = Dt; Left > 1e-6; Left -= 0.01)
	{
		const double H = FMath::Min(Left, 0.01);
		V = F.Step(V, Watts, I.Grade(S + Moved), H);
		if (V > Limit) V = FMath::Max(Limit, V - 7 * H);
		Moved += V * H;
	}
	const double G = I.Grade(S);
	{
		// L'arret, le pied a terre et le depart ont leur propre allure.
		const double Free = V;
		V = Stance.pas(Dt, V, bPush || Lap > 0, FMath::Max(Cadence, 40.0), G);
		if (V != Free) Moved = V * Dt;
	}
	S += Moved;
	if (S > I.Length()) S -= I.Length();
	if (Lap > 0) S = FMath::Fmod(S + Lap * Dt, I.Length());
	if (!Closed())
	{
		Ridden += Moved;
		Climbed += FMath::Max(0.0, G) * Moved;
		if (!Stance.immobile()) Clock += Dt;
		if (Fresh() && !Stance.immobile()) Born = FDateTime::UtcNow();
		if (!Fresh() || !Stance.immobile()) Log.pas(Dt, !Stance.immobile(), Pilot.bHand, Here());
	}
	Cadence = Pilot.bHand ? FMath::FInterpTo(Cadence, Pilot.Cadence, Dt, 4) : FMath::FInterpTo(Cadence, FMsfPhysics::CadenceFor(Watts, G), Dt, 1.2);
	Spin = FMath::Fmod(Spin + Moved / MsfPeople::WheelRadius, UE_DOUBLE_TWO_PI);
	Lean = FMath::FInterpTo(Lean, FMath::Atan(V * V * I.Curve(S + V * 0.15) / 9.81), Dt, 4);
	if (Zone != I.ZoneAt(S)) { Zone = I.ZoneAt(S); ZoneAge = 0; }
	ZoneAge += Dt;
}

/** A l'arret : il respire, regarde la vue, jette un oeil au guidon. Chaque petit geste part de la meme attitude et y revient. */
double AMsfRider::Fidget() const
{
	auto Ease = [](double A, double B, double X) { return FMath::SmoothStep(A, B, X); };
	if (Whim == 0) return 0.5 - 0.5 * FMath::Cos(Idle * UE_DOUBLE_TWO_PI / 3.4); // deux respirations
	return Ease(0.0, 0.9, Idle) * (1 - Ease(2.6, 3.6, Idle)) * (0.94 + 0.06 * FMath::Cos(Idle * 1.9));
}

void AMsfRider::Place()
{
	const FMsfIsland& I = FMsfIsland::Get();
	FRotator R = I.Dir(S).Rotation();
	// Quelle silhouette, et ou en est-elle de son geste ? Le velo penche avec elle.
	const double Turn = Stance.tour * PoseCount();
	int32 K = FMath::FloorToInt32(Turn) % PoseCount();
	double Part = FMath::Frac(Turn), Tilt = 0.7 * FMath::Sin(Stance.tour * UE_DOUBLE_TWO_PI) * FMath::Clamp(Stance.allure * 1.5, 0.0, 1.0);
	auto Along = [&](const TArray<double>& T, int32 From, double G)
	{
		const double X = FMath::Clamp(G, 0.0, 1.0) * (T.Num() - 1);
		const int32 J = FMath::Min(FMath::FloorToInt32(X), T.Num() - 2);
		K = From + J; Part = X - J; Tilt = FMath::Lerp(T[J], T[J + 1], Part);
	};
	if (Stance.etat == arret::POSE_LE_PIED) Along(DownTilt, PoseCount(), Stance.geste);
	else if (Stance.etat == arret::S_ELANCE) Along(PushTilt, PoseCount() + DownCount, Stance.geste);
	else if (Stance.immobile())
	{
		const int32 Rest = PoseCount() + DownCount + PushCount;
		const bool bUp = Stance.redresse >= 1;
		K = bUp ? Rest + 1 + Whim : Rest;
		Part = bUp ? Fidget() : FMath::SmoothStep(0.0, 1.0, Stance.redresse);
		Tilt = DownTilt.Last();
	}
	R.Roll = FMath::RadiansToDegrees(Lean) + Tilt;
	SetActorLocationAndRotation((I.At(S) + I.Right(S) * Lane + FVector(0, 0, FMsfIsland::VergeZ(Lane) + 0.005)) * 100, R);
	for (UStaticMeshComponent* W : Wheels) W->SetRelativeRotation(FQuat(FVector::RightVector, Spin));
	UStaticMesh* P = Poses[(bWoman ? CastCount() : 0) + K];
	if (Body->GetStaticMesh() != P) Body->SetStaticMesh(P);
	Body->SetCustomPrimitiveDataFloat(0, float(Part));
}

void AMsfRider::Film()
{
	const FMsfIsland& I = FMsfIsland::Get();
	auto Road = [&](double Ds, double Lat, double Up) { const double Q = S + Ds; return I.At(Q) + I.Right(Q) * Lat + FVector(0, 0, Up); };
	FVector A, B;
	double Fov = 72;
	if (bFree) { A = FreeA; B = FreeB; Fov = FreeFov; }
	else if (View == 0) { A = Road(-4.3, 2.35, 2.05); B = Road(6, 1.1, 1.0); }
	else if (View == 1) { A = Road(3.1, 4.5, 1.15); B = Road(0.1, Lane, 0.92); Fov = 58; }
	else if (View == 2) { A = Road(0.62, Lane, 1.62); B = Road(14, Lane - 0.4, 1.1); Fov = 84; }
	else { A = Road(-19, 1.5, 15); B = Road(11, 0.5, 0); Fov = 66; }
	if (!bFree) A.Z = FMath::Max(A.Z, I.Surface(A.X, A.Y) + 0.6);
	Camera->SetFieldOfView(Fov);
	Camera->SetWorldLocationAndRotation(A * 100, (B - A).Rotation());
	Island->Eye = A * 100;
}

/** Reglages du moteur propres a une etape ; ceux de l'etape precedente sont remis. */
void AMsfRider::Apply(const TArray<FString>& Set)
{
	for (const auto& O : Undo) O.Key->Set(*O.Value, ECVF_SetByConsole);
	Undo.Reset();
	for (const FString& Line : Set)
	{
		FString Name, Value;
		if (!Line.Split(TEXT(" "), &Name, &Value)) { GEngine->Exec(GetWorld(), *Line); continue; }
		IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(*Name);
		if (!C) { UE_LOG(LogTemp, Display, TEXT("MSF reglage inconnu : %s"), *Name); continue; }
		Undo.Add({ C, C->GetString() });
		C->Set(*Value, ECVF_SetByConsole);
	}
}

/** Fluidite, lieu par lieu ou reglage par reglage : une mise en route, puis la mesure. */
void AMsfRider::Measure(double Real)
{
	Wait += Real;
	if (StopAt < 0)
	{
#if WITH_EDITOR
		if (GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0) Wait = 0;
#endif
		if (Wait < 6) return;
	}
	else
	{
		if (Wait < Warm) return;
		if (!Times.Num()) CostGpu = CostGame = CostDraw = WorstGpu = Sharp = 0;
		Times.Add(Real);
		const double Gpu = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
		WorstGpu = FMath::Max(WorstGpu, Gpu); CostGpu += Gpu;
		FDynamicResolutionStateInfos Dyn;
		GEngine->GetDynamicResolutionCurrentStateInfos(Dyn);
		Sharp += Dyn.Status == EDynamicResolutionStatus::Enabled ? Dyn.ResolutionFractionApproximations[GDynamicPrimaryResolutionFraction] * 100 : 70;
		CostGame += FPlatformTime::ToMilliseconds(GGameThreadTime); CostDraw += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		if (Real > 0.0205 && Slows.Num() < 6) Slows.Add(FString::Printf(TEXT("%.0f ms a %.2f s (jeu %.1f, rendu %.1f, carte %.1f)"), Real * 1000, Wait - Warm, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), Gpu));
		if (Wait < Warm + Span) return;
		double Total = 0;
		for (double T : Times) Total += T;
		Times.Sort();
		const int32 Num = Times.Num();
		auto Part = [&](double Q) { return Times[FMath::Clamp(FMath::FloorToInt32(Num * Q), 0, Num - 1)] * 1000; };
		int32 Slow = 0;
		for (double T : Times) Slow += T > 0.0205;
		Note(FString::Printf(TEXT("mesure %-10s : %5.1f images/s, 1 %% bas %5.1f | image %4.1f ms, 95 %% %4.1f, pire %4.1f, lentes %d/%d | carte %4.1f ms, pire %4.1f | jeu %3.1f, rendu %4.1f | definition %3.0f %%"),
			*Stops[StopAt].Name, Num / Total, 1000 / Part(0.99), Part(0.5), Part(0.95), Part(1), Slow, Num, CostGpu / Num, WorstGpu, CostGame / Num, CostDraw / Num, Sharp / Num));
		if (Span > 20) Note(TEXT("       ") + MsfEcran::Report());
		MsfEcran::Reset();
		if (Slows.Num()) Note(TEXT("       lentes : ") + FString::Join(Slows, TEXT(", ")));
		Slows.Reset();
	}
	if (++StopAt >= Stops.Num()) { bMeasure = false; FPlatformMisc::RequestExit(false); return; }
	Apply(Stops[StopAt].Set);
	if (Stops[StopAt].T > 0) { Goto(Stops[StopAt].T); View = 0; }
	Wait = 0; Times.Reset();
}

/** Tour complet de l'ile en accelere, dans les conditions du jeu : chaque image lente est notee avec son endroit et son coupable. */
void AMsfRider::Scan(double Real)
{
	const FMsfIsland& I = FMsfIsland::Get();
	Wait += Real;
	if (StopAt < 0)
	{
		// « -plein » : passage en plein ecran par la meme route que la touche F, puis le temps que macOS finisse son animation.
		if (bWide && Wait > 1.5) { bWide = false; FullScreen(); Wait = -4; } // jamais des la premiere image : macOS ne montrerait pas la fenetre
		if (Wait > 2) { StopAt = 0; Wait = 0; Sharp = 0; Times.Reset(); MsfEcran::Reset(); }
		return;
	}
	Times.Add(Real);
	FDynamicResolutionStateInfos Dyn;
	GEngine->GetDynamicResolutionCurrentStateInfos(Dyn);
	const double Now = Dyn.Status == EDynamicResolutionStatus::Enabled ? Dyn.ResolutionFractionApproximations[GDynamicPrimaryResolutionFraction] * 100 : 70;
	Sharp += Now; Softest = FMath::Min(Softest, Now);
	const double Pace = GetWorld()->GetDeltaSeconds();
	Uneven += FMath::Abs(Pace - Paced) > 0.0015; Paced = Pace;
	if (Real > 0.0205) Note(FString::Printf(TEXT("lente %4.0f ms a %5.1f s, T %5.2f %-12s | jeu %5.1f, rendu %5.1f, envoi %5.1f, carte %5.1f"), Real * 1000, Wait, I.TAt(S), I.ZoneAt(S),
		FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))));
	if (Wait * Lap < I.Length()) return;
	double Total = 0;
	for (double T : Times) Total += T;
	Times.Sort();
	const int32 Num = Times.Num();
	int32 Slow = 0, Bad = 0;
	for (double T : Times) { Slow += T > 0.0205; Bad += T > 0.05; }
	Note(FString::Printf(TEXT("boucle : %.1f images/s sur %.0f s, 95 %% %.1f ms, 99 %% %.1f ms, pire %.0f ms, images lentes %d / %d, a-coups de plus de 50 ms : %d, nettete %.0f %% (au plus bas %.0f %%)"), Num / Total, Total, Times[Num * 95 / 100] * 1000, Times[Num * 99 / 100] * 1000, Times.Last() * 1000, Slow, Num, Bad, Sharp / Num, Softest));
	Note(TEXT("       ") + MsfEcran::Report() + FString::Printf(TEXT(", %d pas inegaux"), Uneven));
	Lap = 0;
	FPlatformMisc::RequestExit(false);
}

void AMsfRider::FullScreen()
{
	UGameUserSettings* U = GEngine->GetGameUserSettings();
	const TSharedPtr<SWindow> Win = GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	const bool bFull = Win && Win->GetWindowMode() != EWindowMode::Windowed; // l'etat reel, pas celui des reglages
	U->SetFullscreenMode(bFull ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
	U->SetScreenResolution(bFull ? FIntPoint(1280, 800) : U->GetDesktopResolution());
	U->ApplyResolutionSettings(false);
	Tune(TEXT("r.VSync"), TEXT("1"));
	OpenSmall(U);
	if (bPlay) GConfig->SetBool(TEXT("Massif"), TEXT("PleinEcran"), !bFull, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

/** Essai des touches : on les envoie au moteur comme le ferait le clavier, et on note ce qui change. */
void AMsfRider::Keys(double Real)
{
	static const FKey K[] = { EKeys::Up, EKeys::Up, EKeys::Down, EKeys::B, EKeys::B, EKeys::C, EKeys::C, EKeys::C, EKeys::C, EKeys::P, EKeys::P, EKeys::H, EKeys::H, EKeys::N, EKeys::SpaceBar, EKeys::SpaceBar, EKeys::F, EKeys::F };
	constexpr int32 Full = UE_ARRAY_COUNT(K) - 2; // le passage en plein ecran, puis le retour
	Wait += Real;
	if (StopAt < 0 && Pilot.Sense.State == MsfTrainer::EState::Ready && (!Pilot.bHand || Pilot.Age < 6)) return; // avec « -trainer », on essaie les touches une fois lance
	if (Real > 0.0205) Note(FString::Printf(TEXT("   lente %4.0f ms, %.2f s apres %s | jeu %5.1f, rendu %5.1f, envoi %5.1f, carte %5.1f"), Real * 1000, Wait, StopAt < 0 ? TEXT("le debut") : *K[StopAt].ToString(),
		FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))));
	if (StopAt == Full && Wait > 1.5 && Wait - Real <= 1.5) MsfEcran::Reset();
	if (Wait < (StopAt == Full ? 5.5 : StopAt > Full ? 2.0 : 0.6)) return;
	Wait = 0;
	if (StopAt == Full) Note(TEXT("   plein ecran, ") + MsfEcran::Report());
	const FViewport* W = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	const FString Gear = Pilot.bHand ? FString::Printf(TEXT(", vitesse %d%s"), Pilot.Box.vitesse + 1, Pilot.Box.automatique ? TEXT(" auto") : TEXT(" manuelle")) : FString();
	Note(FString::Printf(TEXT("touche %-9s : objectif %.0f W%s, vue %d, %s, affichage %d, pause %d, %.1f km/h, %s, fenetre %d x %d, %.0f images/s"), StopAt < 0 ? TEXT("(debut)") : *K[StopAt].ToString(), Target, *Gear, View,
		bWoman ? TEXT("elle") : TEXT("lui"), int32(bHud), int32(bPaused), V * 3.6, *Zone, W ? W->GetSizeXY().X : 0, W ? W->GetSizeXY().Y : 0, Fps));
	if (++StopAt >= UE_ARRAY_COUNT(K)) { bKeys = false; FPlatformMisc::RequestExit(false); return; }
	APlayerController* PC = Cast<APlayerController>(GetController());
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(K[StopAt], IE_Pressed, 1.f));
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(K[StopAt], IE_Released, 0.f));
}

/** Carnet de bord : en jeu normal, une ligne par minute sur la fluidite ressentie. Le fichier reste sur ce Mac. */
void AMsfRider::Diary(double Real, bool bEnd)
{
	if (!bEnd)
	{
		FDynamicResolutionStateInfos Dyn;
		GEngine->GetDynamicResolutionCurrentStateInfos(Dyn);
		if (!PageFrames) MsfEcran::Reset();
		++PageFrames; PageTime += Real; PageSlow += Real > 0.0205; PageWorst = FMath::Max(PageWorst, Real);
		PageSharp += Dyn.Status == EDynamicResolutionStatus::Enabled ? Dyn.ResolutionFractionApproximations[GDynamicPrimaryResolutionFraction] * 100 : 70;
	}
	if (PageFrames < 60 || (PageTime < 60 && !bEnd)) return;
	const FString File = FPaths::ProjectSavedDir() / TEXT("carnet.txt");
	if (IFileManager::Get().FileSize(*File) > 1000000) IFileManager::Get().Delete(*File);
	const FViewport* W = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	FFileHelper::SaveStringToFile(FString::Printf(TEXT("%s | %.0f s a %.1f images/s, lentes %d, pire %.0f ms | %s | nettete %.0f %% | %d x %d | %s, %.0f W"), *FDateTime::Now().ToString(TEXT("%d/%m %H:%M")), PageTime, PageFrames / PageTime, PageSlow, PageWorst * 1000,
		*MsfEcran::Report(), PageSharp / PageFrames, W ? W->GetSizeXY().X : 0, W ? W->GetSizeXY().Y : 0, *Zone, Watts) + LINE_TERMINATOR, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	PageFrames = PageSlow = 0; PageTime = PageWorst = PageSharp = 0;
}

void AMsfRider::EndPlay(const EEndPlayReason::Type Why)
{
	Diary(0, true);
	if (!Closed() && (bPlay || bCues)) Store(true); // le jeu se ferme en pleine sortie : ce qui est roule est garde
	Pilot.Stop();
	if (GEngine) GEngine->SetCustomTimeStep(nullptr);
	Super::EndPlay(Why);
}

/** Prises de vue automatiques, pour relire le decor sans jouer. */
void AMsfRider::Tour(double Real)
{
	Wait += Real;
	if (StopAt < 0)
	{
#if WITH_EDITOR
		if (GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0) Wait = 0;
#endif
		if (Wait < 5) return;
	}
	else
	{
		if (Wait > 2.4 && !bShot) { bShot = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Vues") / Stops[StopAt].Name + TEXT(".png"), false, false); }
		if (Wait < 2.9) return;
	}
	if (++StopAt >= Stops.Num()) { bTour = false; FPlatformMisc::RequestExit(false); return; }
	const FStop& A = Stops[StopAt];
	const FMsfIsland& I = FMsfIsland::Get();
	Goto(A.T);
	Apply(A.Set);
	Wait = 0; bShot = false;
	bFree = A.Cam < 0; bHud = !bFree; bPaused = bFree;
	const bool bShe = A.bBike ? A.N.Num() > 7 && A.N[7] > 0 : !bFree && A.N.Num() > 1 && A.N[1] > 0;
	if (bShe != bWoman) SwapRider();
	if (!bFree) { View = A.Cam; return; }
	if (A.bBike)
	{
		if (A.N.Num() > 8) Stance.tour = A.N[8];
		if (A.N.Num() > 11) { Stance.etat = arret::Etat(int32(A.N[9])); Stance.geste = A.N[10]; Stance.redresse = A.N[11]; Whim = 0; Idle = 0; } // « ... etat geste redresse [petit geste, son temps] »
		if (A.N.Num() > 13) { Whim = int32(A.N[12]); Idle = A.N[13]; }
		Lean = 0; Place();
		const FTransform X = GetActorTransform();
		FreeA = X.TransformPosition(FVector(A.N[0], A.N[1], A.N[2]) * 100) / 100; FreeB = X.TransformPosition(FVector(A.N[3], A.N[4], A.N[5]) * 100) / 100;
	}
	else if (A.bAbs) { FreeA = FVector(A.N[0], A.N[1], A.N[2]); FreeB = FVector(A.N[3], A.N[4], A.N[5]); }
	else
	{
		auto At = [&](int32 K) { const double Q = I.SAtT(A.N[K]); FVector P = I.At(Q) + I.Right(Q) * A.N[K + 1]; P.Z = FMath::Max(0.0, I.Surface(P.X, P.Y)) + A.N[K + 2]; return P; };
		FreeA = At(0); FreeB = At(3);
	}
	FreeFov = A.N[6];
}

void AMsfRider::Tick(float Dt)
{
	Super::Tick(Dt);
	const double Now = FPlatformTime::Seconds(), Real = Now - Last;
	Last = Now;
	if (bWide && bPlay && Frames >= 3 && !MsfTrainer::Asking() && MsfEcran::Front()) { bWide = false; FullScreen(); Last = FPlatformTime::Seconds(); return; }
	if (!bReady)
	{
		if (++Frames < 3) return; // l'affiche d'abord
		bReady = Load();
		Shown = 0.75 * Progress;
		if (bTour && (bReady || (Progress > 0.45 && !bShot))) { bShot = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Vues") / (bReady ? TEXT("00_affiche_fin.png") : TEXT("00_affiche.png")), false, false); }
		return;
	}
	if (Veil > 0)
	{
		// L'ile tourne d'abord cachee : la carte prepare ses dessins et le ciel est photographie deux fois. Rien de tout cela en pleine course.
		if (Hold < 1.1)
		{
			// Reconnaissance : deux images a chacun de vingt endroits, pour que la carte ait deja dessine toute l'ile au moins une fois.
			if (Scout < 40)
			{
				if (!Scout) Home = S;
				S = FMsfIsland::Get().SAtT(FMath::Fmod(0.9 + (Scout / 2) * 0.75, 15.0));
				Island->bFrozen = true;
				Place(); Film();
				if (++Scout == 40) S = Home;
				return;
			}
			// Au tout premier lancement, la carte prepare encore des dessins en arriere-plan : l'affiche attend qu'elle ait fini, sinon la premiere minute accroche.
			const int32 Left = int32(PipelineStateCache::NumActivePrecacheRequests());
			if (Brew < 180 && Left > 0)
			{
				Brew += Real; Most = FMath::Max(Most, Left);
				Shown = FMath::Max(Shown, 0.75 + 0.24 * (1 - double(Left) / Most));
				Doing = Brew < 4 ? FString(TEXT("On affûte les couleurs")) : FString::Printf(TEXT("Premier lancement : on affûte les couleurs, encore %d"), Left);
				if (Lap > 0 && Brew > 20 && !bShot) { bShot = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Vues") / TEXT("00_premier.png"), true, false); }
				Island->bFrozen = true;
				Place(); Film();
				return;
			}
			Shown = FMath::FInterpTo(Shown, 1.0, FMath::Min(Real, 0.1), 7);
			if (Hold == 0) { Doing = TEXT("En selle !"); if (Lap > 0 || bMeasure) Note(FString::Printf(TEXT("dessins prets apres %.1f s d'attente"), Brew)); }
			Hold += FMath::Min(Real, 0.1);
			if (Skies < 1 && Hold > 0.15) { ++Skies; Island->Sky(); }
			if (Skies < 2 && Hold > 0.80) { ++Skies; Island->Sky(); }
			Island->bFrozen = true;
			Place(); Film();
			return;
		}
		Veil = bMeasure || Lap > 0 || (bTour && Veil < 0.99) ? 0 : FMath::Max(0.0, Veil - FMath::Min(Real, 0.05) / 1.6);
		if (bKeys && Veil < 0.62 && !bShot) { bShot = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Vues") / TEXT("00_lever.png"), true, false); }
		Island->bFrozen = true;
		Place(); Film();
		return;
	}
	FpsTime += Real;
	if (++FpsCount && FpsTime > 0.5) { Fps = FpsCount / FpsTime; FpsCount = 0; FpsTime = 0; }
	if (bMeasure) Measure(Real);
	if (Lap > 0) Scan(Real);
	if (bTour) Tour(Real);
	if (bKeys) Keys(Real);
	if (!bMeasure && Lap <= 0 && !bTour) Diary(Real);
	const bool bBehind = Closed() && Curtain >= 1; // derriere le rideau du bilan, plus rien ne bouge
	Pilot.Tick(FMath::Min(double(Dt), 0.1), S, V, bPaused || Closed());
	// La sortie commence au premier coup de pedale. Jamais sous un bilan ouvert : il serait vide sous les yeux du joueur.
	if (Pilot.bHand && !bSaddled && !Closed()) { bSaddled = true; Store(false); Begin(); }
	if (Pilot.Views != Looks) { Looks = Pilot.Views; NextView(); }
	if (!bPaused && !bBehind) Ride(FMath::Min(double(Dt), 0.1));
	else if (bPaused && !Fresh() && !Closed()) Log.pas(FMath::Min(double(Dt), 0.1), false, false, Here());
	if (bBehind) V = 0;
	if (!bMeasure && Lap <= 0 && !bTour) Pages(Real);
	Doze(Real);
	if (Stance.etat == arret::PIED_A_TERRE && Stance.redresse >= 1)
	{
		Idle += FMath::Min(double(Dt), 0.1);
		if (Idle > (Whim ? 3.8 : 6.8)) { Idle = 0; Whim = Whim ? 0 : FMath::RandBool() ? 1 : 2; }
	}
	else if (!bPaused) Idle = Whim = 0;
	Island->bFrozen = bPaused || bBehind;
	if (bCues) Play(Real);
	if (Closed() && Curtain >= 1) return; // la seance photo place elle-meme le cycliste et la camera
	Place();
	Film();
}

/** Ne rien faire coute presque rien : jeu cache et cycliste a l'arret, l'image ralentit ; a l'arret depuis longtemps, l'ecran peut s'endormir. */
void AMsfRider::Doze(double Real)
{
	const bool bStill = (Stance.immobile() || bPaused || Closed()) && !Pilot.bPush;
	Still = bStill ? Still + Real : 0;
	const bool bNap = bStill && (!Closed() || Develop >= 1) && (!bCues || bDrowsy);
	// Cache : plus rien n'est dessine, et le monde n'avance que quatre fois par seconde ; il se reveille des qu'on le regarde ou qu'on pedale. En vue, au bout d'un moment : une image sur deux.
	const bool bHidden = bNap && Still > 1 && !MsfEcran::Seen();
	if (Pulse) Pulse->Rest = bHidden ? 0.25 : bNap && Still > 40 ? 1.9 * Pulse->Beat : 0;
	if (UMsfEngine* E = Cast<UMsfEngine>(GEngine)) E->bAsleep = bHidden;
	if (bPlay && bAwake != (Still < 240))
	{
		bAwake = !bAwake;
		FPlatformApplicationMisc::ControlScreensaver(bAwake ? FPlatformApplicationMisc::EScreenSaverAction::Disable : FPlatformApplicationMisc::EScreenSaverAction::Enable);
		if (bAwake) MsfEcran::Wake();
	}
	if ((Checked -= Real) < 0) { Checked = 20; Charge = MsfEcran::Battery(); }
}
