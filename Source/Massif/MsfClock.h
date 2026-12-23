#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineCustomTimeStep.h"
#include "Engine/GameEngine.h"
#include "MsfClock.generated.h"

/** Horloge calee sur l'ecran : tant que le jeu tient la cadence, le monde avance d'un nombre entier de rafraichissements.
 *  Une image calculee 5 ms en retard, mais affichee a l'heure, ne fait donc plus sursauter le decor. */
UCLASS()
class UMsfClock : public UEngineCustomTimeStep
{
	GENERATED_BODY()
public:
	virtual bool Initialize(UEngine*) override { return true; }
	virtual void Shutdown(UEngine*) override {}
	virtual bool UpdateTimeStep(UEngine*) override;
	virtual ECustomTimeStepSynchronizationState GetSynchronizationState() const override { return ECustomTimeStepSynchronizationState::Synchronized; }
	double Beat = 1.0 / 60; // duree d'un rafraichissement, en secondes
	double Rest = 0; // cycliste a l'arret : duree la plus courte d'une image, en secondes ; 0 en temps normal
private:
	double Last = 0, Mean = 1.0 / 60, Debt = 0;
};

/** Le moteur d'Unreal, qui sait en plus s'arreter de dessiner : jeu cache et cycliste a l'arret, le monde continue mais la carte graphique se repose.
 *  Choisi dans Config/DefaultEngine.ini. */
UCLASS()
class UMsfEngine : public UGameEngine
{
	GENERATED_BODY()
public:
	virtual bool IsRenderingSuspended() const override { return bAsleep; }
	bool bAsleep = false;
};
