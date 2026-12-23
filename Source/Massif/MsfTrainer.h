#pragma once
#include "CoreMinimal.h"

/** Le home trainer en Bluetooth, par la norme commune FTMS (a defaut, un simple capteur de puissance), et les boutons du Zwift Click. Rien ne sort du Mac. */
namespace MsfTrainer
{
	enum class EState : uint8 { Off, Asking, Denied, Search, Join, Ready, Lost };
	struct FSense
	{
		EState State = EState::Off;
		FString Name, Id;                        // Id : numero que macOS lui donne, pour retrouver le meme la fois suivante
		double Watts = 0, Kmh = 0, Cadence = -1; // cadence negative : l'appareil ne la donne pas
		double Age = 1e9, Since = 0;             // secondes depuis la derniere mesure, secondes dans cet etat
		double Steepest = 0.2;                   // pente la plus forte que son frein sait imiter
		bool bBrake = false;                     // il accepte qu'on lui envoie la pente
		int32 Drops = 0, Heard = 0;              // coupures et mesures depuis le depart
		int32 Pods = 0, Shifts = 0, Looks = 0, Autos = 0; // Zwift Click : boitiers relies, vitesses montees moins descendues, appuis sur les lettres et sur les fleches
		uint32 Press = 0;                        // les derniers boutons enfonces, tels que le boitier les donne
	};
	/** Fake : puissance d'un cycliste imaginaire, pour essayer le jeu sans home trainer ; 0 pour ecouter le vrai. */
	void Start(const FString& Known, double Fake);
	void Stop();
	FSense Read();
	/** Ce que le frein doit imiter. Transmis au plus deux fois par seconde. */
	void Feel(double Grade, double Rolling, double Air);
	/** macOS attend la reponse du joueur : ce n'est pas le moment de passer en plein ecran. */
	bool Asking();
}
