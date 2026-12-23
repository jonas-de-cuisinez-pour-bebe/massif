#pragma once
#include "CoreMinimal.h"

/** Ce que l'ecran montre vraiment : macOS date chaque image au moment ou elle s'allume. Rien n'est envoye, tout reste dans le jeu. */
namespace MsfEcran
{
	double Hz();
	/** Vrai quand le jeu est au premier plan et sa fenetre visible (reponse de l'image precedente, sans attendre macOS). */
	bool Front();
	/** Vrai si un bout de la fenetre se voit, meme derriere une autre application. */
	bool Seen();
	/** Rallume l'ecran endormi : on repedale. */
	void Wake();
	void Start();
	void Reset();
	FString Report();
	/** Charge de la batterie, de 0 a 1, si le Mac tourne dessus ; negative s'il est branche. */
	double Battery();
}
