#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "MsfArret.h"
#include "MsfPeople.h"
#include "MsfPilot.h"
#include "MsfSeance.h"
#include "MsfStrava.h"
#include "MsfRider.generated.h"

class AMsfWorld;
class UCameraComponent;
class USceneCaptureComponent2D;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
class UTextureRenderTarget2D;

/** Par-dessus la route : la question de fin, le bilan, puis l'envoi sur Strava. */
enum class EMsfPage : uint8 { Road, Ask, Sum, Strava };
/** Ce que font leurs boutons. */
enum class EMsfAct : uint8 { Stay, Finish, Quit, Publish, Folder, Again, Back, Direct, ByHand, Site, Paste, Join, Cancel, Send, Motto, See, Unlock, Retry, Upload, Pics };

/** Les textes de MsfSeance.h, en texte d'Unreal. */
inline FString MsfText(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
/** Une ligne dans le journal des essais, mesure.txt. */
void MsfNote(const FString& Line);

/** Le cycliste du joueur : watts, physique, cameras, mesure de fluidite et prises de vue. */
UCLASS()
class AMsfRider : public APawn
{
	GENERATED_BODY()
public:
	AMsfRider();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	virtual void Tick(float Dt) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

	double S = 0, V = 6, Watts = 150, Target = 180, Cadence = 80, Climbed = 0, Ridden = 0, Clock = 0, ZoneAge = 100, Fps = 0;
	FString Zone;
	int32 View = 0;
	bool bPaused = false, bHud = true, bWoman = false;
	// Chargement : l'affiche reste devant tant que l'ile n'est pas prete, puis se leve (Veil de 1 a 0).
	double Progress = 0, Veil = 1, Shown = 0; // Shown : ce que l'affiche montre, attente des dessins comprise
	FString Doing;
	FMsfPilot Pilot; // le home trainer
	arret::Cycliste Stance; // en selle, pied a terre ou entre les deux ; et la position des manivelles
	bool bPush = false; // quelqu'un pedale
	const AMsfWorld* GetIsland() const { return Island; }

	// --- La seance et ses pages (MsfFin.cpp ; dessin dans MsfPages.cpp)
	EMsfPage Page = EMsfPage::Road;
	TArray<EMsfAct> Acts;            // boutons de la page, dans l'ordre
	TArray<FBox2D> Boxes;            // ou l'affichage les a dessines, en pixels
	int32 Pick = 0;                  // celui qui est choisi
	double PageAge = 0, Curtain = 0; // secondes passees sur la page ; rideau du bilan : 0 leve, 1 baisse
	bool bByHand = false, bDirect = false, bMotto = true; // chemins de la page Strava ; la phrase sur Zwift
	bool bFoot = false;              // la question vient du pied a terre, pas de la touche Echap
	FString Said;                    // une remarque sous les boutons
	seance::Journal Log;
	seance::Bilan Sum;
	MsfStrava::FState Post;
	FString Title, When, Folder;
	double Develop = 0;              // photos : 0 rien, 1 tout est tire
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Prints; // l'affiche, puis les photos, en petit
	UPROPERTY() TObjectPtr<UTexture2D> Negative;       // la photo de l'affiche, en grand
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Paper;
	bool bCompose = false; int32 Coats = 0; // a l'affichage de composer l'affiche sur Paper, en plusieurs couches
	double Crop = 0.183;             // haut de la bande de photo gardee sur l'affiche, en part de sa hauteur
	FString Word(EMsfAct A) const;
	FString Words() const;           // la description de la sortie
	/** L'affiche est composee. */
	void Framed();
	bool Fresh() const { return Log.vide(); } // pas encore parti
	/** Assez longue, et a la force des jambes : la sortie vaut d'etre publiee. */
	bool Worth() const { return Sum.km >= 0.5 && Log.vrai > 0.95 * Sum.km * 1000; }

private:
	bool Load();
	void Dress();
	void Ride(double Dt);
	void Place();
	void Stand();
	double Fidget() const;
	void Film();
	void Measure(double Real);
	void Scan(double Real);
	void Tour(double Real);
	void Apply(const TArray<FString>& Set);
	void Goto(double T);
	void NextZone();
	void More();
	void Less();
	void Gears() { Pilot.Auto(); }
	void Pause() { if (Page == EMsfPage::Road) bPaused = !bPaused; else Confirm(); }
	void NextView() { View = (View + 1) % 4; }
	void SwapRider() { bWoman = !bWoman; Dress(); }
	void ToggleHud() { bHud = !bHud; }
	void Turn(EMsfPage P);
	void Deal();
	void Choose(int32 D);
	void ChooseBack() { Choose(-1); }
	void ChooseNext() { Choose(1); }
	void Confirm();
	void Escape();
	void Click();
	void PasteKey();
	void Do(EMsfAct A);
	void Finish();
	void Resume();
	void Renew();
	void Begin();
	void Pages(double Real);
	bool Shoot();
	void Expose(const struct FMsfPlace& P);
	void Keep(TArray<FColor>&& Pixels, const FString& Name);
	void Store(bool bWait);
	bool Closed() const { return Page == EMsfPage::Sum || Page == EMsfPage::Strava; }
	seance::Instant Here() const;
	void Play(double Real);
	void Doze(double Real);
	void Export(); // MsfExport.cpp
	void FullScreen();
	void Keys(double Real);
	void Diary(double Real, bool bEnd = false);

	UPROPERTY() TObjectPtr<AMsfWorld> Island;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bike;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Wheels[2];
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Poses; // celles du cycliste, puis celles de la cycliste
	UPROPERTY() TObjectPtr<UStaticMesh> Bikes[2];
	MsfPeople::FStudio Studio;
	bool bReady = false;
	double Hold = 0; // temps passe derriere l'affiche une fois l'ile prete
	int32 Skies = 0;
	int32 Frames = 0;
	double Spin = 0, Lean = 0, Last = 0, FpsTime = 0;
	double Cruise = 180;                        // au clavier : la puissance a retrouver en repartant
	TArray<double> DownTilt, PushTilt;          // inclinaison du velo a chaque etape des deux gestes
	double Idle = 0; int32 Whim = 0;            // a l'arret : temps du petit geste en cours, et lequel
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Lens;
	UPROPERTY() TObjectPtr<class UMsfClock> Pulse;
	TArray<int32> Roll; int32 Frame = -1, Expo = 0; double Home2 = 0; int32 View2 = 0; // la pellicule : lieux choisis, photo en cours, images accumulees ; ou reprendre la route ensuite
	FDateTime Born = FDateTime(0);              // premier coup de pedale, heure universelle
	double Saved = 0, Still = 0;                // secondes depuis la derniere sauvegarde ; secondes sans bouger
	bool bAsked = false, bAwake = true, bSent = false, bDrowsy = false; // bDrowsy : essai de la veille
	FVector2D Mouse = FVector2D(-1, -1); bool bPointed = false; // souris : derniere position ; tenue par un essai
	struct FCue { double At = 0; FString Verb, Arg; };
	TArray<FCue> Cues; int32 CueAt = 0; double CueTime = 0; bool bCues = false; // « -joue=fichier » : une partie jouee toute seule, pour les essais
	FString CueClip;
	int32 FpsCount = 0;
	int32 Looks = 0; bool bSaddled = false; // demandes de camera du Zwift Click ; deja monte en selle
	double Charge = -1, Checked = 0; // batterie du Mac, relue de temps en temps
public:
	double Battery() const { return Charge; }
private:

	// Mesure de fluidite et prises de vue, lancees en ligne de commande
	struct FStop { FString Name; double T = 1; int32 Cam = -1; bool bAbs = false, bBike = false; TArray<double> N; TArray<FString> Set; };
	TArray<FStop> Stops;
	TArray<double> Times;
	TArray<FString> Slows;
	bool bMeasure = false, bTour = false, bKeys = false, bFree = false, bShot = false, bWide = false, bPlay = true;
	int32 StopAt = -1;
	int32 PageFrames = 0, PageSlow = 0; double PageTime = 0, PageWorst = 0, PageSharp = 0; // carnet de bord, une page par minute
	int32 Uneven = 0; double Paced = 0; // regularite des pas de temps, pour les essais
	int32 Most = 1; double Brew = 0; // attente des dessins que la carte prepare en arriere-plan (tout premier lancement)
	int32 Scout = 0; double Home = 0; // reconnaissance derriere l affiche
	double Lap = 0; // tour de controle : vitesse ajoutee, en m/s
	double Wait = 0, Warm = 1.6, Span = 4.2, CostGpu = 0, CostGame = 0, CostDraw = 0, WorstGpu = 0, Sharp = 0, Softest = 100;
	TArray<TPair<class IConsoleVariable*, FString>> Undo;
	FVector FreeA = FVector::ZeroVector, FreeB = FVector::ZeroVector;
	double FreeFov = 60;
};
