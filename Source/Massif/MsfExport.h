#pragma once
#include "MsfMesh.h"

class USceneComponent;

/** Met l'ile en fichiers pour la version navigateur (dossier Web) : « -exporte=<dossier> ». Le jeu construit tout comme d'habitude, chaque atelier
 *  depose ici ce qu'il vient de faire, puis le jeu se ferme. Sans cette option, rien de ceci ne tourne.
 *  Deux fichiers : monde.brut, les nombres a la suite ; monde.json, ce qu'ils sont et ou les trouver. Web/outils/alleger.mjs les range ensuite en petit. */
namespace MsfExport
{
	bool On();

	// --- De quoi ecrire
	FString Num(double X);
	FString Row(TConstArrayView<double> L);
	FString Text(const FString& S);
	/** [x, y, z, qx, qy, qz, qw, sx, sy, sz], en cm. */
	FString Where(const FTransform& X);
	/** Depose un tableau dans monde.brut ; rend « [debut en octets, nombre] ». */
	FString Lay(const void* Data, int64 Count, int64 Size);
	template<class T> FString Lay(const TArray<T>& A) { return Lay(A.GetData(), A.Num(), sizeof(T)); }
	FString Shape(const FMsfMesh& M);
	/** Ajoute une fiche a une liste de monde.json ; rend son numero dans la liste. */
	int32 Card(const TCHAR* List, const FString& Json);
	/** Une valeur seule. */
	void Set(const TCHAR* Name, const FString& Json);

	// --- Ce que les ateliers du jeu deposent
	void Model(const UStaticMesh* Id, const FMsfMesh& M, const TCHAR* Material);
	void Place(const USceneComponent* C, const UStaticMesh* Id, const FTransform& X, double Cull, bool bShadow, const USceneComponent* Parent);
	/** Numero du placement d'un composant, -1 s'il n'en a pas. */
	int32 Spot(const USceneComponent* C);
	void Bodies(const FString& Name, const TArray<FMsfMesh>& Kept);
	/** Route, relief, rivage et lieux ; et des reponses toutes faites, pour verifier le portage. */
	void Island();
	/** Ecrit monde.json et ferme tout. */
	void Close();
}
