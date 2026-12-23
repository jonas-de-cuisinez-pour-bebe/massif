#pragma once
#include "MsfMesh.h"
#include "MsfPoses.h"

class UStaticMesh;
class UMaterialInterface;

/** Habitants, athletes et cyclistes de l'ile. Le corps vient de MsfBody.h, on ajoute ici accessoires et velo. */
namespace MsfPeople
{
	/** Distribution : peau, coiffure et couleurs tirees d'un numero. */
	corps::Look Look(int32 Seed, bool bWoman, corps::Tenue Outfit);
	/** Cadre, guidon, selle et transmission. Origine au sol, sous le boitier de pedalier. */
	void Bike(FMsfMesh& M, const corps::Look& L);
	void Wheel(FMsfMesh& M);
	void Cranks(FMsfMesh& M, double T);
	const FVector RearAxle(-41, 0, 33.8), FrontAxle(58.5, 0, 33.8);
	constexpr double WheelRadius = 0.338;

	/** Une prise de vue : un corps dans la pose P, qui va vers la pose Q. Crank >= 0 ajoute les manivelles. Le materiau M_Corps fait le chemin entre les deux. */
	struct FShot { corps::Look L; corps::Pose P, Q; double Quality = 1.15; corps::Geste G = corps::DEBOUT; double Crank = -1, CrankQ = -1; };
	/** Corps complet et accessoires du geste : une seule sculpture (Quality 1 = la plus fine), allegee pour le premier plan puis pour le lointain. */
	void Sculpt(FMsfMesh& Near, FMsfMesh& Far, const FShot& S);
	/** Atelier : sculpte les poses par lots, en parallele, et les garde sur le disque pour les lancements suivants. */
	struct FStudio
	{
		FString Name; // fichier de cache ; vide : pas de cache
		float FarScreen = 0.08f;
		TArray<FShot> Shots;
		/** Une etape. Les modeles s'ajoutent a Out dans l'ordre des prises de vue. Vrai quand tout est pret. */
		bool Step(UObject* Outer, UMaterialInterface* Mat, TArray<TObjectPtr<UStaticMesh>>& Out);
		double Progress() const { return Shots.Num() ? double(Done) / Shots.Num() : 0; }
	private:
		int32 Done = 0;
		double Time = 0;
		TSharedPtr<TArray<FMsfMesh>, ESPMode::ThreadSafe> Kept; // proche, lointain, proche, lointain...
		FString File() const;
		int64 Stamp() const;
	};
	inline FVector V(const corps::V3& P) { return FVector(P.x, P.y, P.z); }
}
