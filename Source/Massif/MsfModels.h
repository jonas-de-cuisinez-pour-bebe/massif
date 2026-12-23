#pragma once
#include "MsfMesh.h"

/** Tous les modeles du decor, construits par le code. Cotes en cm, face avant vers +X. */
namespace MsfModel
{
	void Palm(FMsfMesh& M, int32 Seed, double H, bool bFar);
	void Fern(FMsfMesh& M, int32 Seed, bool bFar);
	void Banana(FMsfMesh& M, int32 Seed, bool bFar);
	void Pineapple(FMsfMesh& M, int32 Seed, bool bFar);
	/** Kind : 0 manguier, 1 letchi, 2 jacquier. */
	void FruitTree(FMsfMesh& M, int32 Seed, int32 Kind, bool bFar);
	void Papaya(FMsfMesh& M, int32 Seed, bool bFar);
	void Flamboyant(FMsfMesh& M, int32 Seed, bool bFar);
	void Ravenala(FMsfMesh& M, int32 Seed, bool bFar);
	void Jungle(FMsfMesh& M, int32 Seed, bool bFar);
	void Bush(FMsfMesh& M, int32 Kind, bool bFar);
	void Cane(FMsfMesh& M, int32 Seed, bool bFar);
	void Agave(FMsfMesh& M, int32 Seed);
	/** Seed 1 a 3 : herbe verte ; 4 et plus : herbe seche a epis. */
	void Grass(FMsfMesh& M, int32 Seed);
	void Boulder(FMsfMesh& M, int32 Seed, bool bGranite, bool bFar);

	void House(FMsfMesh& M, int32 Variant);
	void Stall(FMsfMesh& M, int32 Variant);
	void StrawHut(FMsfMesh& M);
	void BeachBar(FMsfMesh& M);
	void Parasol(FMsfMesh& M, FLinearColor A, FLinearColor B);
	void Towel(FMsfMesh& M, FLinearColor A, FLinearColor B);
	void Lounger(FMsfMesh& M, FLinearColor A, FLinearColor B);
	void Surfboard(FMsfMesh& M, FLinearColor A, FLinearColor B);
	void VolleyCourt(FMsfMesh& M);
	void Workout(FMsfMesh& M);
	void Pirogue(FMsfMesh& M, int32 Variant, bool bSail);
	void Lighthouse(FMsfMesh& M);
	void TheBox(FMsfMesh& M);
	void Barbell(FMsfMesh& M, const FVector& C, const FVector& Axis, FLinearColor Plate);
	void Kettlebell(FMsfMesh& M, const FVector& Handle, FLinearColor C);
	void Arch(FMsfMesh& M, const FString& Title);
	void Sign(FMsfMesh& M, const FString& Title, FLinearColor C);
	void Bunting(FMsfMesh& M, double Span);
	void Bird(FMsfMesh& M);
}
