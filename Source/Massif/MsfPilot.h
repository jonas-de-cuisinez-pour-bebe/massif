#pragma once
#include "CoreMinimal.h"
#include "MsfGearbox.h"
#include "MsfTrainer.h"

/** Relie le home trainer au cycliste : ses watts, sa cadence, la boite de vitesses, la pente rendue au frein, et le journal de la sortie. */
struct FMsfPilot
{
	MsfTrainer::FSense Sense;
	boite::Boite Box;
	boite::Jambes Legs;
	bool bHand = false;            // vrai depuis le premier coup de pedale : le cycliste suit le home trainer
	bool bWait = false;            // relie, mais personne ne pedale encore : le cycliste se laisse rouler
	double Watts = 0, Cadence = 0; // ce que le cycliste donne en ce moment
	bool bPush = false;            // il pedale
	bool bMenu = false;            // une page est ouverte : les boutons du Zwift Click y choisissent au lieu de changer de vitesse
	int32 Moves = 0, Oks = 0;      // ce qu'ils y ont fait
	double Age = 0;                // secondes depuis cette prise en main

	void Start(bool bPlay);
	void Stop();
	void Tick(double Dt, double S, double V, bool bPaused);
	int32 Views = 0;               // demandes de camera du Zwift Click
	/** Une vitesse de plus ou de moins ; faux si le home trainer ne mene pas le jeu. */
	bool Shift(int32 D);
	void Auto() { Box.automatique = !Box.automatique; }
	/** Une ligne pour l'ecran, vide s'il n'y a rien a dire ; Mood : 1 tout va bien, 0 en attente, -1 a regler. */
	FString Line(int32& Mood) const;

private:
	void Log(double Dt, double V, const boite::Frein& F);
	bool bOn = false, bWheel = false, bFriend = false, bKeys = false;
	double Slope = 0, Second = 0;
	int32 Heard = 0, Shifts = 0, Autos = 0, Looks = 0, Lines = 0;
	FString Page;
};
