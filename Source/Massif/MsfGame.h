#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "MsfGame.generated.h"

class UFont;
class UTexture2D;
class AMsfRider;

UCLASS()
class AMsfGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AMsfGameMode();
};

/** Affichage : puissance, profil, carte et nom des lieux, dans les couleurs de Massif. */
UCLASS()
class AMsfHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
private:
	double U = 1;
	UPROPERTY() TObjectPtr<UFont> Carrier; // le moteur ne dessine aucun texte sans objet police
	void Poly(TConstArrayView<FVector2D> P, const FLinearColor& C);
	void Round(double X, double Y, double W, double H, double R, const FLinearColor& C);
	void Disc(const FVector2D& P, double R, const FLinearColor& C, int32 N = 24);
	void Path(TConstArrayView<FVector2D> P, double Thick, const FLinearColor& C, bool bClosed);
	void Stripes(double X, double Y, double W, double H, float Alpha = 1);
	void Fill(double X0, double X1, int32 N, TFunctionRef<double(double)> Top, TFunctionRef<double(double)> Low, const FLinearColor& C);
	void Poster(const AMsfRider& R);
	void Palm(const FVector2D& Foot, const FVector2D& Head, double Size, const FLinearColor& C);
	double Lift = 0; // l'affiche se leve comme un rideau
	double Write(const FString& S, double X, double Y, double Size, const FLinearColor& C, double Align = 0);
	/** Largeur d'un texte de cette taille, en pixels. */
	double Wide(const FString& S, double Size) const;

	// --- Les pages de la seance (MsfPages.cpp)
	void Road(const AMsfRider& Me0);
	void Invite(const AMsfRider& R);
	void Ask(AMsfRider& R);
	void Sheet(AMsfRider& R);
	void Report(AMsfRider& R, double X, double Y, double W);
	void Post(AMsfRider& R, double X, double Y, double W);
	void Rows(AMsfRider& R, double X, double Y, double W);
	void Compose(AMsfRider& R);
	void Button(AMsfRider& R, int32 K, double X, double Y, double W, double H, bool bDark);
	void Relief(const AMsfRider& R, double X, double Y, double W, double H, const FLinearColor& Edge);
	double Flow(const FString& S, double X, double Y, double W, double Size, const FLinearColor& C, double Step = 1.34);
	void Card(const FVector2D& O, double W, double H, double Deg, const FLinearColor& C);
	void Picture(const UTexture2D* T, const FVector2D& O, double W, double H, double Deg, double R, double V0 = 0, double V1 = 1);
};
