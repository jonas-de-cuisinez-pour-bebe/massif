#pragma once
#include "CoreMinimal.h"

/** Publier la seance sur Strava, avec l'application que le joueur s'est creee. Ses cles restent dans le trousseau de macOS ; tout se passe hors du fil du jeu. */
namespace MsfStrava
{
	/** Locked : macOS veut l'accord du joueur pour relire les cles. Keys : il manque le numero ou le secret. Link : reste a relier le compte. Browser : on attend le navigateur. Cooking : Strava prepare la sortie. */
	enum class EStep : uint8 { None, Locked, Keys, Link, Browser, Ready, Sending, Cooking, Online, Failed };
	struct FState { EStep Step = EStep::None; FString Id, Why, Url; bool bSecret = false, bAlready = false; };
	/** Fake : cycliste imaginaire, rien ne part chez Strava. L'option « -strava=http://127.0.0.1:port » vise un faux serveur. */
	void Start(bool bFake);
	FState Read();
	void Unlock();
	/** Prend un numero d'application ou un secret dans ce texte ; faux si ce n'est ni l'un ni l'autre. */
	bool Take(const FString& Text);
	void Join();
	void Cancel();
	void Send(const FString& File, const FString& Title, const FString& Text, const FString& Mark);
	void Forget();
	/** Ouvre une page dans le navigateur. */
	void Browse(const FString& Url);
	/** Montre ces fichiers dans le Finder, deja selectionnes : il ne reste qu'a les glisser. Un instant plus tard, pour passer devant le navigateur qui s'ouvre. */
	void Show(const TArray<FString>& Files);
}
