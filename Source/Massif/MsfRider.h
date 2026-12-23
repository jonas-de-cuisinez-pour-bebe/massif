#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "MsfArret.h"
#include "MsfPeople.h"
#include "MsfPilot.h"
#include "MsfRider.generated.h"

class AMsfWorld;
class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;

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
	void Pause() { bPaused = !bPaused; }
	void NextView() { View = (View + 1) % 4; }
	void SwapRider() { bWoman = !bWoman; Dress(); }
	void ToggleHud() { bHud = !bHud; }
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
	int32 FpsCount = 0;
	int32 Looks = 0; bool bSaddled = false; // demandes de camera du Zwift Click ; deja monte en selle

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
