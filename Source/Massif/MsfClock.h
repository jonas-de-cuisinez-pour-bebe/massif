#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineCustomTimeStep.h"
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
private:
	double Last = 0, Mean = 1.0 / 60, Debt = 0;
};
