// La fin de seance : la question, le bilan, les photos, les fichiers et la page Strava. Le dessin de ces pages est dans MsfPages.cpp.
#include "MsfRider.h"
#include "MsfIsland.h"
#include "MsfWorld.h"
#include "Async/Async.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeLock.h"
#include "Modules/ModuleManager.h"

static const TCHAR* Repo = TEXT("https://github.com/jonas-de-cuisinez-pour-bebe/massif");
static constexpr double Least = 500; // metres : en dessous, ce n'est pas une seance
static constexpr int32 PhotoW = 1440, PhotoH = 1800, Exposure = 26; // une photo est la somme de plusieurs images : elle en sort bien plus nette

/** Un beau point de vue : ou se tient le cycliste, et la camera dans le repere de son velo, en metres (avant, droite, haut). */
struct FMsfPlace { const TCHAR* Name; double T; FVector A, B; double Fov, Phase; };

/** Tous peuvent faire l'affiche : du ciel en haut pour le titre, le visage degage. */
static TConstArrayView<FMsfPlace> Places()
{
	static const FMsfPlace P[] = {
		{ TEXT("Anse Mangue"),            2.35, FVector(4.3, -2.3, 0.50), FVector(0.1, 0.15, 1.29), 34, 0.10 },
		{ TEXT("Col du Cratère"),         8.95, FVector(4.4, 2.1, 0.52),  FVector(0.1, -0.15, 1.31), 34, 0.62 },
		{ TEXT("La Corniche"),            9.95, FVector(4.3, -2.3, 0.60), FVector(0.1, 0.15, 1.29), 34, 0.35 },
		{ TEXT("Baie des Flamboyants"),   13.2, FVector(4.4, 2.2, 0.52),  FVector(0.1, -0.15, 1.31), 34, 0.86 },
		{ TEXT("Champs d'Ananas"),        5.6,  FVector(4.3, 2.2, 0.55),  FVector(0.1, -0.15, 1.29), 34, 0.12 },
		{ TEXT("Allée des Cocotiers"),    0.9,  FVector(4.7, -1.6, 0.48), FVector(0.1, 0.10, 1.35), 34, 0.60 },
		{ TEXT("Forêt des Fanjans"),      11.6, FVector(4.4, 2.0, 0.55),  FVector(0.1, -0.12, 1.31), 34, 0.38 },
		{ TEXT("Montée du Cratère"),      7.5,  FVector(4.3, 2.3, 0.60),  FVector(0.1, -0.15, 1.29), 34, 0.13 },
		{ TEXT("Pointe du Phare"),        14.5, FVector(4.4, -2.2, 0.52), FVector(0.1, 0.15, 1.31), 34, 0.64 },
		{ TEXT("Marché aux Fruits"),      3.42, FVector(4.3, 2.2, 0.55),  FVector(0.1, -0.15, 1.29), 34, 0.40 },
		{ TEXT("La Box"),                 4.52, FVector(4.3, 2.3, 0.55),  FVector(0.1, -0.15, 1.29), 34, 0.88 },
	};
	return P;
}

seance::Instant AMsfRider::Here() const
{
	const FVector P = FMsfIsland::Get().At(S);
	seance::Instant E;
	E.dist = Ridden; E.monte = Climbed; E.alt = P.Z; E.x = P.X; E.y = P.Y; E.v = V; E.watts = Watts; E.place = S;
	E.cadence = Pilot.bHand && Pilot.Sense.Cadence >= 0 ? Cadence : -1; // une cadence devinee n'entre pas dans le fichier
	return E;
}

/** Une nouvelle seance : tout repart de zero. */
void AMsfRider::Begin()
{
	Log = seance::Journal(); Sum = seance::Bilan();
	Ridden = Climbed = Clock = Saved = Develop = 0;
	Born = FDateTime(0); Folder.Reset(); Prints.Reset(); Negative = nullptr;
	Frame = -1; bCompose = bAsked = false;
	Post = MsfStrava::FState();
}

// ---------------------------------------------------------------- Les pages

void AMsfRider::Turn(EMsfPage P)
{
	Page = P; PageAge = 0; Pick = 0; Said.Reset(); Acts.Reset(); Boxes.Reset();
	if (P == EMsfPage::Strava) bByHand = bDirect = false;
	Pilot.bMenu = P != EMsfPage::Road; Pilot.Moves = Pilot.Oks = 0;
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->bShowMouseCursor = P != EMsfPage::Road;
		if (P == EMsfPage::Road) PC->SetInputMode(FInputModeGameOnly());
		else { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); PC->SetInputMode(M); }
	}
	Deal();
}

/** Les boutons de la page, selon ou l'on en est. */
void AMsfRider::Deal()
{
	using enum EMsfAct;
	TArray<EMsfAct> A;
	const bool bOnline = Post.Step == MsfStrava::EStep::Online, bPics = bOnline && Post.Url.Contains(TEXT("/activities/")); // une sortie deja la peut revenir sans son adresse
	if (Page == EMsfPage::Ask) A = Fresh() ? TArray<EMsfAct>{ Stay, Quit } : TArray<EMsfAct>{ Finish, Stay };
	else if (Page == EMsfPage::Sum)
	{
		if (bOnline) A.Add(See); else if (Worth()) A.Add(Publish);
		if (bPics) A.Add(Pics); else if (!this->Folder.IsEmpty()) A.Add(EMsfAct::Folder);
		A.Add(Again); A.Add(Quit);
	}
	else if (Page == EMsfPage::Strava)
	{
		if (bByHand) A = { Upload, EMsfAct::Folder, Back };
		else if (!bDirect) A = { Direct, ByHand, Back };
		else switch (Post.Step)
		{
		case MsfStrava::EStep::Locked: A = { Unlock, Back }; break;
		case MsfStrava::EStep::Keys: A = { Site, Paste, Back }; break;
		case MsfStrava::EStep::Link: A = { Join, Paste, Back }; break;
		case MsfStrava::EStep::Browser: A = { Cancel }; break;
		case MsfStrava::EStep::Ready: A = { Send, Motto, Back }; break;
		case MsfStrava::EStep::Sending: case MsfStrava::EStep::Cooking: break;
		case MsfStrava::EStep::Online: A = bPics ? TArray<EMsfAct>{ Pics, See, Back } : TArray<EMsfAct>{ See, EMsfAct::Folder, Back }; break;
		case MsfStrava::EStep::Failed: A = { Retry, ByHand, Back }; break;
		default: A = { Back };
		}
	}
	if (A == Acts) return;
	Acts = MoveTemp(A); Boxes.Reset(); Pick = 0;
}

FString AMsfRider::Word(EMsfAct A) const
{
	switch (A)
	{
	case EMsfAct::Stay: return Fresh() ? TEXT("Rester") : TEXT("Continuer");
	case EMsfAct::Finish: return TEXT("Terminer la séance");
	case EMsfAct::Quit: return TEXT("Quitter Massif");
	case EMsfAct::Publish: return TEXT("Publier sur Strava");
	case EMsfAct::Folder: return TEXT("Ouvrir le dossier");
	case EMsfAct::Again: return TEXT("Nouvelle séance");
	case EMsfAct::Back: return TEXT("Retour");
	case EMsfAct::Direct: return TEXT("Envoi direct");
	case EMsfAct::ByHand: return TEXT("À la main");
	case EMsfAct::Site: return TEXT("Ouvrir la page de Strava");
	case EMsfAct::Paste: return Post.Step == MsfStrava::EStep::Link ? TEXT("Changer les clés") : TEXT("Coller");
	case EMsfAct::Join: return TEXT("Connect with Strava");
	case EMsfAct::Cancel: return TEXT("Annuler");
	case EMsfAct::Send: return TEXT("Publier");
	case EMsfAct::Motto: return bMotto ? TEXT("Phrase sur Zwift : oui") : TEXT("Phrase sur Zwift : non");
	case EMsfAct::See: return TEXT("View on Strava");
	case EMsfAct::Unlock: return TEXT("Autoriser");
	case EMsfAct::Retry: return TEXT("Réessayer");
	case EMsfAct::Upload: return TEXT("Ouvrir la page d'envoi");
	case EMsfAct::Pics: return TEXT("Ajouter les photos");
	}
	return FString();
}

void AMsfRider::Choose(int32 D)
{
	if (Page == EMsfPage::Road || !Acts.Num()) return;
	Pick = ((Pick + D) % Acts.Num() + Acts.Num()) % Acts.Num();
}

void AMsfRider::Confirm() { if (Page != EMsfPage::Road && Acts.IsValidIndex(Pick) && PageAge > 0.2) Do(Acts[Pick]); }

void AMsfRider::Escape()
{
	if (!bReady || Veil > 0) return;
	switch (Page)
	{
	case EMsfPage::Road: bFoot = false; Turn(EMsfPage::Ask); break;
	case EMsfPage::Ask: Turn(EMsfPage::Road); break;
	case EMsfPage::Sum: if (Post.Step != MsfStrava::EStep::Online) Resume(); break;
	case EMsfPage::Strava: if (Acts.Contains(EMsfAct::Back)) Do(EMsfAct::Back); else if (Acts.Contains(EMsfAct::Cancel)) Do(EMsfAct::Cancel); break;
	}
}

void AMsfRider::Click()
{
	for (int32 K = 0; K < Boxes.Num() && K < Acts.Num(); ++K) if (Boxes[K].IsInside(Mouse)) { Pick = K; Confirm(); return; }
}

void AMsfRider::PasteKey() { if (Page == EMsfPage::Strava && Acts.Contains(EMsfAct::Paste)) Do(EMsfAct::Paste); }

void AMsfRider::Do(EMsfAct A)
{
	if (Page != EMsfPage::Sum) Said.Reset(); // au bilan, elle dit pourquoi rien n'est a publier : elle reste
	if (bCues) MsfNote(TEXT("   bouton : ") + Word(A));
	auto Go = [this](const FString& Url) { if (bCues) MsfNote(TEXT("   ouvrirait ") + Url); else MsfStrava::Browse(Url); };
	auto Open = [this] { if (bCues) MsfNote(TEXT("   ouvrirait le dossier ") + Folder); else FPlatformProcess::ExploreFolder(*Folder); };
	switch (A)
	{
	case EMsfAct::Stay: bAsked = true; Turn(EMsfPage::Road); break;
	case EMsfAct::Finish: Finish(); break;
	case EMsfAct::Quit: FPlatformMisc::RequestExit(false); break;
	case EMsfAct::Publish: Turn(EMsfPage::Strava); MsfStrava::Start(Pilot.Sense.Id == TEXT("essai")); break;
	case EMsfAct::Folder: Open(); break;
	case EMsfAct::Again: Renew(); break;
	case EMsfAct::Back: if (bByHand || (bDirect && Post.Step < MsfStrava::EStep::Ready)) { bByHand = bDirect = false; Deal(); } else Turn(EMsfPage::Sum); break;
	case EMsfAct::Direct: bDirect = true; Deal(); break;
	case EMsfAct::ByHand:
		bByHand = true; Deal();
		if (!bCues) FPlatformApplicationMisc::ClipboardCopy(*Words());
		Open(); Go(TEXT("https://www.strava.com/upload/select"));
		break;
	case EMsfAct::Upload: Go(TEXT("https://www.strava.com/upload/select")); break;
	case EMsfAct::Site: Go(TEXT("https://www.strava.com/settings/api")); break;
	case EMsfAct::Paste:
	{
		FString Clip;
		if (bCues) Clip = CueClip; else FPlatformApplicationMisc::ClipboardPaste(Clip);
		if (!MsfStrava::Take(Clip)) Said = TEXT("Ce que tu as copié n'est ni un Client ID ni un Client Secret.");
		break;
	}
	case EMsfAct::Join: MsfStrava::Join(); break;
	case EMsfAct::Cancel: MsfStrava::Cancel(); break;
	case EMsfAct::Unlock: MsfStrava::Unlock(); break;
	case EMsfAct::Motto: bMotto = !bMotto; break;
	case EMsfAct::Retry: if (Post.bSecret && Post.Why.Contains(TEXT("numéro"))) MsfStrava::Unlock(); else if (bSent) Do(EMsfAct::Send); else MsfStrava::Join(); break;
	case EMsfAct::Send:
		bSent = true;
		Store(true);
		MsfStrava::Send(Folder / TEXT("seance.tcx"), Title, Words(), FString::Printf(TEXT("massif-%lld"), Born.ToUnixTimestamp()));
		break;
	case EMsfAct::See: Go(Post.Url); break;
	case EMsfAct::Pics: // Strava refuse les images d'un jeu : on ouvre la page ou les deposer, et le Finder les montre deja choisies, l'affiche en tete
	{
		TArray<FString> Files;
		for (const TCHAR* N : { TEXT("affiche.jpg"), TEXT("photo-1.jpg"), TEXT("photo-2.jpg"), TEXT("photo-3.jpg") }) if (IFileManager::Get().FileExists(*(Folder / N))) Files.Add(Folder / N);
		Said.Reset();
		if (Develop < 1 || !Files.Num()) { Said = TEXT("Tes photos ne sont pas encore prêtes : réessaie dans un instant."); break; }
		Go(Post.Url + TEXT("/edit"));
		if (bCues) MsfNote(FString::Printf(TEXT("   montrerait %d images : "), Files.Num()) + FString::JoinBy(Files, TEXT(", "), [](const FString& F) { return FPaths::GetCleanFilename(F); })); else MsfStrava::Show(Files);
		break;
	}
	}
}

/** La description de la sortie : ce qu'il a fait, le jeu, et la phrase. */
FString AMsfRider::Words() const
{
	FString T = FString::Printf(TEXT("%s km sur l'île de Massif, %d m grimpés, %d W de moyenne.\nMassif, un jeu de vélo libre et gratuit : %s"), *MsfText(seance::nombre(Sum.km, 1)), FMath::RoundToInt32(Sum.monte), FMath::RoundToInt32(Sum.watts), Repo);
	if (bMotto) T += TEXT("\nArrêtez de payer pour Zwift.");
	return T;
}

static FString Moment(const FDateTime& Utc, bool bFile)
{
	const FDateTime D = Utc + (FDateTime::Now() - FDateTime::UtcNow()) + FTimespan::FromMilliseconds(200);
	if (bFile) return D.ToString(TEXT("%Y-%m-%d %Hh%M"));
	static const TCHAR* Day[] = { TEXT("lundi"), TEXT("mardi"), TEXT("mercredi"), TEXT("jeudi"), TEXT("vendredi"), TEXT("samedi"), TEXT("dimanche") };
	static const TCHAR* Month[] = { TEXT("janvier"), TEXT("février"), TEXT("mars"), TEXT("avril"), TEXT("mai"), TEXT("juin"), TEXT("juillet"), TEXT("août"), TEXT("septembre"), TEXT("octobre"), TEXT("novembre"), TEXT("décembre") };
	return FString::Printf(TEXT("%s %d%s %s, %d h %02d"), Day[int32(D.GetDayOfWeek())], D.GetDay(), D.GetDay() == 1 ? TEXT("er") : TEXT(""), Month[D.GetMonth() - 1], D.GetHour(), D.GetMinute());
}

void AMsfRider::Finish()
{
	if (Log.vide()) return;
	Log.ferme(Here());
	Sum = Log.bilan();
	Title = MsfText(seance::titre(Sum, FMsfIsland::Get().Length()));
	When = Moment(Born, false);
	bSent = false;
	Post = MsfStrava::FState();
	Turn(EMsfPage::Sum);
	Store(false);
	Deal(); // le dossier existe maintenant
	if (Sum.km * 1000 < Least) Said = TEXT("Moins de 500 m : rien à garder.");
	else if (!Worth()) Said = TEXT("Au clavier, rien à publier : relie le home trainer.");
	Frame = -1; Develop = 0; Prints.Reset();
}

/** Il reprend la route la ou il s'est arrete ; la seance continue. */
void AMsfRider::Resume()
{
	if (Frame >= 0) { S = Home2; View = View2; }
	Frame = -1; bCompose = false;
	V = 0; Stance.enPlace(); bAsked = true;
	Turn(EMsfPage::Road);
}

void AMsfRider::Renew()
{
	Begin();
	Stand();
	View = 0; bPaused = false;
	Turn(EMsfPage::Road);
}

/** Une image de jeu, cote pages : la question, la souris, le rideau, les photos. */
void AMsfRider::Pages(double Real)
{
	PageAge += Real;
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (Stance.etat == arret::ROULE) bAsked = false;
	if (Page == EMsfPage::Road && !bAsked && !bPaused && Ridden > 50 && Stance.etat == arret::PIED_A_TERRE && Stance.geste > 2) { bAsked = bFoot = true; Turn(EMsfPage::Ask); }
	if (Page == EMsfPage::Ask && bFoot && (bPush || Stance.etat == arret::ROULE)) Turn(EMsfPage::Road);
	if (Pilot.Moves) { Choose(Pilot.Moves); Pilot.Moves = 0; }
	if (Pilot.Oks) { Pilot.Oks = 0; Confirm(); }
	if (Page != EMsfPage::Road && PC && !bPointed)
	{
		float X = -1, Y = -1;
		if (!PC->GetMousePosition(X, Y)) X = Y = -1;
		if (FVector2D::DistSquared(Mouse, FVector2D(X, Y)) > 1) { Mouse = FVector2D(X, Y); for (int32 K = 0; K < Boxes.Num(); ++K) if (Boxes[K].IsInside(Mouse)) Pick = K; }
	}
	Curtain = Closed() ? FMath::Min(1.0, Curtain + FMath::Min(Real, 0.05) / 1.0) : FMath::Max(0.0, Curtain - FMath::Min(Real, 0.05) / 0.9);
	const bool bDown = Curtain >= 1; // derriere le rideau, la route n'est plus dessinee : le Mac souffle
	if (GEngine->GameViewport) GEngine->GameViewport->bDisableWorldRendering = bDown;
	if (bDown && Develop < 1 && !bCompose) Shoot();
	if (Page == EMsfPage::Strava)
	{
		Post = MsfStrava::Read();
		if (Post.Step >= MsfStrava::EStep::Link && !bByHand && PageAge < 1.5) bDirect = true; // deja regle : droit au but
		Deal();
	}
	// La seance est gardee chaque minute : une coupure n'emporte rien.
	Saved += Real;
	if (Saved > 60 && !Closed() && Ridden >= Least) { Saved = 0; Store(false); }
}

// ---------------------------------------------------------------- Les fichiers

static FString Shelf()
{
	FString D;
	if (FParse::Value(FCommandLine::Get(), TEXT("dossier="), D)) return D;
	return FString(FPlatformProcess::UserHomeDir()) / TEXT("Pictures/Massif");
}

/** Ecrit la seance dans son dossier, hors du fil du jeu sauf si l'on doit attendre. Le fichier est remplace d'un coup : jamais de moitie de seance. */
void AMsfRider::Store(bool bWait)
{
	seance::Journal J = Log;
	J.ferme(Here());
	const seance::Bilan B = J.bilan();
	if (J.vide() || B.km * 1000 < Least) return;
	if (Folder.IsEmpty())
	{
		// Un dossier par sortie, jamais celui d'une autre, meme commencee dans la meme minute.
		const FString Base = Shelf() / Moment(Born, true);
		Folder = Base;
		for (int32 K = 2; IFileManager::Get().DirectoryExists(*Folder); ++K) Folder = FString::Printf(TEXT("%s (%d)"), *Base, K);
		IFileManager::Get().MakeDirectory(*Folder, true);
	}
	const double Epoch = double(Born.ToUnixTimestamp()) + Born.GetMillisecond() / 1000.0;
	FString Notes;
	if (Closed()) Notes = Title + TEXT("\n\n") + Words() + TEXT("\n");
	static int32 Serial = 0;
	const int32 Mine = ++Serial;
	auto Write = [J = MoveTemp(J), Epoch, Notes, Dir = Folder, Mine]
	{
		static FCriticalSection Door;
		static int32 Newest = 0;
		FScopeLock L(&Door);
		if (Mine < Newest) return; // une version plus recente est deja ecrite
		Newest = Mine;
		const std::string X = seance::tcx(J, Epoch);
		IFileManager::Get().MakeDirectory(*Dir, true);
		const FString File = Dir / TEXT("seance.tcx"), Draft = File + TEXT(".tmp");
		if (FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(X.data()), int32(X.size())), *Draft)) IFileManager::Get().Move(*File, *Draft, true, true);
		if (!Notes.IsEmpty()) FFileHelper::SaveStringToFile(Notes, *(Dir / TEXT("description.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	};
	if (bWait) Write(); else Async(EAsyncExecution::ThreadPool, MoveTemp(Write));
}

// ---------------------------------------------------------------- Les photos

/** Une image en memoire devient une texture a dessiner, reduite de By fois. */
static UTexture2D* Print(const TArray<FColor>& Px, int32 W, int32 H, int32 By)
{
	const int32 Pw = W / By, Ph = H / By;
	UTexture2D* T = UTexture2D::CreateTransient(Pw, Ph, PF_B8G8R8A8);
	T->SRGB = true; T->NeverStream = true; T->Filter = TF_Bilinear; T->AddressX = T->AddressY = TA_Clamp;
	FTexture2DMipMap& M = T->GetPlatformData()->Mips[0];
	FColor* D = static_cast<FColor*>(M.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y = 0; Y < Ph; ++Y)
		for (int32 X = 0; X < Pw; ++X)
		{
			int32 R = 0, G = 0, B = 0;
			for (int32 J = 0; J < By; ++J) for (int32 I = 0; I < By; ++I) { const FColor& C = Px[(Y * By + J) * W + X * By + I]; R += C.R; G += C.G; B += C.B; }
			const int32 N = By * By;
			D[Y * Pw + X] = FColor(uint8((R + N / 2) / N), uint8((G + N / 2) / N), uint8((B + N / 2) / N), 255);
		}
	M.BulkData.Unlock();
	T->UpdateResource();
	return T;
}

/** Garde une image : en grand dans le dossier de la seance, en petit pour l'ecran. */
void AMsfRider::Keep(TArray<FColor>&& Px, const FString& Name)
{
	for (FColor& C : Px) C.A = 255;
	const bool bPoster = Name == TEXT("affiche.jpg");
	if (Prints.Num() < 1) Prints.Add(nullptr);
	UTexture2D* T = Print(Px, PhotoW, PhotoH, 2);
	if (bPoster) Prints[0] = T; else Prints.Add(T);
	if (!bPoster && Prints.Num() == 2) Negative = Print(Px, PhotoW, PhotoH, 1);
	if (Folder.IsEmpty()) return;
	IImageWrapperModule* W = &FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	Async(EAsyncExecution::ThreadPool, [Px = MoveTemp(Px), W, File = Folder / Name]
	{
		const TSharedPtr<IImageWrapper> J = W->CreateImageWrapper(EImageFormat::JPEG);
		if (!J || !J->SetRaw(Px.GetData(), int64(Px.Num()) * 4, PhotoW, PhotoH, ERGBFormat::BGRA, 8)) return;
		FFileHelper::SaveArrayToFile(J->GetCompressed(93), *File);
	});
}

/** Une image de pose : le cycliste retourne sur place, la camera se plante devant lui. */
void AMsfRider::Expose(const FMsfPlace& P)
{
	if (!Paper)
	{
		Paper = NewObject<UTextureRenderTarget2D>(this);
		Paper->ClearColor = FLinearColor::Black;
		Paper->TargetGamma = 2.2f; // l'image est encodee une seule fois, par le moteur
		Paper->InitCustomFormat(PhotoW, PhotoH, PF_B8G8R8A8, true);
		Paper->UpdateResourceImmediate(true);
		Lens = NewObject<USceneCaptureComponent2D>(this);
		Lens->SetupAttachment(RootComponent);
		Lens->SetUsingAbsoluteLocation(true); Lens->SetUsingAbsoluteRotation(true);
		Lens->bCaptureEveryFrame = false; Lens->bCaptureOnMovement = false; Lens->bAlwaysPersistRenderingState = true;
		Lens->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Lens->TextureTarget = Paper;
		Lens->ShowFlags.SetTemporalAA(true); Lens->ShowFlags.SetAntiAliasing(true); Lens->ShowFlags.SetMotionBlur(false);
		Lens->RegisterComponent();
	}
	if (!Expo)
	{
		S = FMsfIsland::Get().SAtT(P.T);
		Stance.enRoute(); Stance.tour = P.Phase; Lean = 0;
		Place();
		const FTransform X = GetActorTransform();
		const FVector A = X.TransformPosition(P.A * 100), B = X.TransformPosition(P.B * 100);
		Lens->FOVAngle = float(P.Fov);
		Lens->SetWorldLocationAndRotation(A, (B - A).Rotation());
		Lens->bCameraCutThisFrame = true;
		Island->Eye = A;
	}
	Lens->CaptureScene();
}

/** Une image de la seance photo. Vrai quand tout est tire. */
bool AMsfRider::Shoot()
{
	const FMsfIsland& I = FMsfIsland::Get();
	if (Frame < 0)
	{
		// Les lieux ou il est vraiment passe ; trois suffisent. Le premier fait l'affiche, et il change d'une sortie a l'autre.
		Roll.Reset(); Home2 = S; View2 = View; Frame = Expo = 0;
		TArray<int32> Crossed;
		for (int32 K = 0; K < Places().Num(); ++K)
		{
			const double At = I.SAtT(Places()[K].T);
			for (const seance::Point& Q : Log.points) { const double D = FMath::Abs(Q.place - At); if (FMath::Min(D, I.Length() - D) < 25) { Crossed.Add(K); break; } }
		}
		if (!Crossed.Num()) Crossed.Add(0);
		const int32 First = int32(Born.ToUnixTimestamp() / 60 % Crossed.Num());
		for (int32 K = 0; K < FMath::Min(3, Crossed.Num()); ++K) Roll.Add(Crossed[(First + K) % Crossed.Num()]);
		Prints.Reset(); Prints.Add(nullptr);
	}
	if (Frame >= Roll.Num()) return true;
	Expose(Places()[Roll[Frame]]);
	if (++Expo < Exposure) return false;
	TArray<FColor> Px;
	Paper->GameThread_GetRenderTargetResource()->ReadPixels(Px);
	if (Px.Num() == PhotoW * PhotoH) Keep(MoveTemp(Px), FString::Printf(TEXT("photo-%d.jpg"), Frame + 1));
	Expo = 0; ++Frame;
	Develop = 0.95 * Frame / Roll.Num();
	if (Frame < Roll.Num()) return false;
	S = Home2; V = 0; Stance.enPlace(); Place();
	bCompose = true; Coats = 0; // a l'affichage de mettre la premiere en affiche
	return true;
}

void AMsfRider::Framed()
{
	TArray<FColor> Px;
	Paper->GameThread_GetRenderTargetResource()->ReadPixels(Px);
	if (Px.Num() == PhotoW * PhotoH) Keep(MoveTemp(Px), TEXT("affiche.jpg"));
	Negative = nullptr; bCompose = false; Develop = 1;
	if (bCues) MsfNote(FString::Printf(TEXT("   photos : %d lieux, affiche faite %.1f s apres le bouton"), Roll.Num(), PageAge));
}

// ---------------------------------------------------------------- Partie jouee toute seule, pour les essais

/** Une ligne par geste : « secondes verbe reste ». touche X, souris x y (parts de l'ecran), clic, photo nom, va T, accelere secondes, oublie, note texte, fin. */
void AMsfRider::Play(double Real)
{
	CueTime += Real;
	APlayerController* PC = Cast<APlayerController>(GetController());
	while (Cues.IsValidIndex(CueAt) && Cues[CueAt].At <= CueTime)
	{
		const FCue C = Cues[CueAt];
		if (C.Verb == TEXT("touche"))
		{
			FString Name = C.Arg, Rest;
			C.Arg.Split(TEXT(" "), &Name, &Rest);
			CueClip = Rest; // « touche Enter 12345 » : ce que contient le presse-papiers ; la touche n'est lue qu'a l'image suivante
			const FKey K(*Name);
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, IE_Pressed, 1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, IE_Released, 0.f));
		}
		else if (C.Verb == TEXT("souris"))
		{
			FString X, Y;
			const FViewport* W = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
			if (C.Arg.Split(TEXT(" "), &X, &Y) && W) { bPointed = true; Mouse = FVector2D(FCString::Atod(*X) * W->GetSizeXY().X, FCString::Atod(*Y) * W->GetSizeXY().Y); for (int32 K = 0; K < Boxes.Num(); ++K) if (Boxes[K].IsInside(Mouse)) Pick = K; }
		}
		else if (C.Verb == TEXT("clic")) Click();
		else if (C.Verb == TEXT("elle")) SwapRider();
		else if (C.Verb == TEXT("reveil")) Pilot.bHand = true; // le home trainer se reveille, comme au premier coup de pedale
		else if (C.Verb == TEXT("veille")) bDrowsy = true;
		else if (C.Verb == TEXT("poses")) // toutes les photos possibles, d'un coup, pour regler les cadrages
			for (int32 K = 0; K < Places().Num(); ++K)
			{
				for (Expo = 0; Expo < Exposure; ++Expo) Expose(Places()[K]);
				TArray<FColor> Px;
				Paper->GameThread_GetRenderTargetResource()->ReadPixels(Px);
				Folder = FPaths::ProjectSavedDir() / TEXT("Vues");
				Keep(MoveTemp(Px), FString::Printf(TEXT("pose%s-%02d.jpg"), *C.Arg, K));
				Expo = 0; Folder.Reset(); Prints.Reset();
			}
		else if (C.Verb == TEXT("oublie")) MsfStrava::Forget(); // les cles d'essai ne restent pas dans le trousseau
		else if (C.Verb == TEXT("va")) Goto(FCString::Atod(*C.Arg));
		else if (C.Verb == TEXT("photo")) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Vues") / C.Arg + TEXT(".png"), false, false);
		else if (C.Verb == TEXT("accelere")) { for (double Left = FCString::Atod(*C.Arg); Left > 0; Left -= 1 / 30.0) Ride(1 / 30.0); }
		else if (C.Verb == TEXT("fin")) { CueAt = Cues.Num(); FPlatformMisc::RequestExit(false); return; }
		static const TCHAR* Names[] = { TEXT("route"), TEXT("question"), TEXT("bilan"), TEXT("strava") };
		static const TCHAR* Feet[] = { TEXT("en selle"), TEXT("pose le pied"), TEXT("pied a terre"), TEXT("se penche"), TEXT("s'elance") };
		MsfNote(FString::Printf(TEXT("%5.1f s %s %s : page %s, bouton %s, %s, %.1f km/h, %.0f W, %.0f m, %s, rideau %.1f, photos %.2f, strava %d %s"), CueTime, *C.Verb, *C.Arg, Names[int32(Page)], Acts.IsValidIndex(Pick) ? *Word(Acts[Pick]) : TEXT("aucun"),
			Feet[int32(Stance.etat)], V * 3.6, Watts, Ridden, *MsfText(seance::duree(Clock)), Curtain, Develop, int32(Post.Step), *Post.Why));
		++CueAt;
	}
}
