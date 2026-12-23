#pragma once
#include "CoreMinimal.h"

/** Ce que l'ecran montre vraiment : macOS date chaque image au moment ou elle s'allume. Rien n'est envoye, tout reste dans le jeu. */
namespace MsfEcran
{
	double Hz();
	/** Vrai quand le jeu est au premier plan et sa fenetre visible (reponse de l'image precedente, sans attendre macOS). */
	bool Front();
	void Start();
	void Reset();
	FString Report();
}
