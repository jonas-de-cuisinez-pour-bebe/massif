#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MsfMesh.h"
#include "MsfPeople.h"
#include "MsfWorld.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** Suite de poses d'un personnage. Chaque modele sait aller jusqu'a la pose suivante : Part dit ou il en est, de 0 a 1. */
struct FMsfClip
{
	/** Instant, modele, sens (bBack : le chemin se fait a l'envers) et duree du passage, la pose etant tenue avant. */
	struct FNote { double At; int32 Id; bool bBack; double Len; };
	TArray<UStaticMesh*> Meshes;
	TArray<FNote> Notes;
	double Period = 1;
	int32 First = 0, Count = 0;
	bool bIdle = false; // une seule pose : la personne respire et regarde autour d'elle
	int32 At(double T, float& Part) const
	{
		if (bIdle) { Part = float(0.5 + 0.32 * FMath::Sin(T * 1.15) + 0.18 * FMath::Sin(T * 0.47 + 1)); return 0; }
		T = FMath::Fmod(FMath::Fmod(T, Period) + Period, Period);
		int32 K = 0;
		while (K + 1 < Notes.Num() && Notes[K + 1].At <= T) ++K;
		const double End = K + 1 < Notes.Num() ? Notes[K + 1].At : Period, Len = Notes[K].Len;
		Part = float(FMath::Clamp((T - End + Len) / FMath::Max(Len, 1e-4), 0.0, 1.0));
		if (Notes[K].bBack) Part = 1 - Part;
		return Notes[K].Id;
	}
};

struct FMsfActor
{
	UStaticMeshComponent* C = nullptr;
	int32 Clip = 0, Shown = -1, Role = -1; // Role : poste au volley
	double Phase = 0, Speed = 0, S = 0, S0 = 0, S1 = 0, Lat = 0;
};

/** Un autre cycliste sur la route. */
constexpr int32 PeerPoses = 24;
struct FMsfPeer
{
	USceneComponent* Root = nullptr;
	UStaticMeshComponent *Body = nullptr, *Wheel[2] = { nullptr, nullptr };
	int32 Clip = 0;
	double S = 0, V = 7, Watts = 170, Crank = 0, Angle = 0, Lean = 0, Lat = 1.4;
};

UCLASS()
class AMsfWorld : public AActor
{
	GENERATED_BODY()
public:
	AMsfWorld();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	/** Construit l'ile, une etape par appel. Vrai quand tout est pret. */
	bool Load();
	double Progress() const;
	const TCHAR* Doing() const;

	/** Baigneuses en une-piece, en deux-pieces. */
	int32 Bathers[2] = { 0, 0 };
	FVector Eye = FVector::ZeroVector; // point de vue courant, en cm
	bool bFrozen = false;
	void Sky();
	UMaterialInterface* Mat(const TCHAR* Name);
	/** Point du decor : abscisse, ecart lateral (m, positif a droite), orientation par rapport a la route. */
	static FTransform Spot(double S, double Lat, double Yaw, double Dz = 0, double Scale = 1);
	const TArray<FMsfPeer>& GetPeers() const { return Peers; }

private:
	void BuildTerrain();
	void BuildRoad();
	void BuildSea();
	void BuildSky();
	void BuildScenery();
	void BuildPeople();
	void DressPeople();
	void BuildPlants();
	void BuildPeers();
	void Export() const; // MsfExport.cpp

	UStaticMesh* Model(TFunctionRef<void(FMsfMesh&)> Fn, const TCHAR* Material = TEXT("M_Objets"));
	UStaticMeshComponent* Put(UStaticMesh* Mesh, const FTransform& X, double Cull = 0, bool bShadow = true, USceneComponent* Parent = nullptr);
	void Clear(double S, double Lat, double R);
	int32 Clip(const corps::Look& L, corps::Geste G, double Quality = 1.15);
	/** Place un personnage : X = position, en cm. */
	FMsfActor& Person(int32 ClipId, const FTransform& X, double Phase = 0);

	struct FDisc { FVector2D P; double R; };
	TArray<FDisc> Clears;
	MsfPeople::FStudio Studio;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Bodies;
	int32 Stage = 0;
	TArray<FMsfClip> Clips;
	TArray<FMsfActor> Actors;
	TArray<FMsfPeer> Peers;
	FTransform Court;
	double Time = 0, NextSky = 0.5, LavaYaw = 0, LavaR = 0;
	float LavaAt(double X, double Y, float& Flow) const;

	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Meshes;
	UPROPERTY() TMap<FString, TObjectPtr<UMaterialInterface>> Mats;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dome;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ball;
	struct FFloat { UStaticMeshComponent* C; FVector P; double Yaw, Phase, Speed; };
	TArray<FFloat> Boats, Birds, Smoke;
};
