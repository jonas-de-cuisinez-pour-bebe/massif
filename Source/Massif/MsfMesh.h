#pragma once
#include "CoreMinimal.h"
#include "StaticMeshResources.h"

class UMaterialInterface;
class UStaticMesh;

/** Palette de la maquette Massif. */
namespace MsfCol
{
	inline FLinearColor Hex(uint32 H) { return FLinearColor(FColor((H >> 16) & 255, (H >> 8) & 255, H & 255)); }
	const FLinearColor Creme = Hex(0xF4E9D5), Cacao = Hex(0x2B1A12), Orange = Hex(0xC8450F), Moutarde = Hex(0xE3A72F), Avocat = Hex(0x6B7A2A),
		Petrole = Hex(0x1F6F78), Terra = Hex(0xD98A6A), Turquoise = Hex(0x2EC4B6), Bois = Hex(0x5A3A22), Paille = Hex(0xC9A35A), Noir = Hex(0x1A1412);
}

/** Grains poses par les materiaux M_Objets, M_Corps et M_Vegetal. GPlanche : bois dont les veines courent a l'horizontale. 8 a 10 : le corps, voir M_Corps. */
enum EGrain : int32 { Lisse = 0, GBois = 1, GToile = 2, GEcorce = 3, GCrepi = 4, GTole = 5, GPaille = 6, GPierre = 7, GPlanche = 11, GStipe = 12 }; // GStipe : tronc a anneaux des palmiers et papayers

/** Cases de la planche T_Feuilles, dans l'ordre de Atelier/textures.cpp. */
enum class EFeuille : int32 { Mangue, Letchi, Jacquier, Jungle, Grande, Flamboyant, FlamboyantFleur, Bougainvillee, Buisson, Fougere, Palme, Bananier, Herbe, HerbeSeche };

/** Petit atelier de modelage : on empile des formes colorees, puis on en fait un modele Unreal. Unites : cm, Z en haut. */
struct FMsfMesh
{
	/** UV : vent et transparence ; UW : genre de matiere, ou place dans la planche de feuilles ; X, Hand : sens de la feuille. */
	struct FVert { FVector3f P, N; FLinearColor C; FVector2f UV; FVector2f UW = FVector2f::ZeroVector; FVector3f X = FVector3f::ZeroVector; float Hand = 1; FVector2f UX = FVector2f::ZeroVector; };
	TArray<FVert> V;
	TArray<int32> T; // formes pleines
	TArray<int32> F; // feuilles decoupees, second materiau

	FLinearColor Color = FLinearColor(0.5f, 0.5f, 0.5f, 0.85f); // l'alpha porte la rugosite
	float Wind = 0; // amplitude du vent, en cm
	float Glow = 0; // lumiere propre, ou transparence des feuilles
	int32 Kind = 0; // grain de la surface, voir EGrain
	int32 Usual = 0; // grain pris quand Paint n'en dit rien, voir FGrain
	bool bMoves = false; // chaque sommet sait ou il va dans la pose suivante : UW.Y, UX.X, UX.Y, en cm
	FTransform Xf = FTransform::Identity;

	void Paint(FLinearColor C, float Rough = 0.85f, float InGlow = 0, int32 InKind = -1) { Color = C; Color.A = Rough; Glow = InGlow; Kind = InKind < 0 ? Usual : InKind; }
	int32 AddC(const FVector& P, const FVector& N, const FLinearColor& C);
	int32 Add(const FVector& P, const FVector& N) { return AddC(P, N, Color); }
	void Push(int32 A, int32 B, int32 C, const FVector& Out);
	void Face(const FVector& A, const FVector& B, const FVector& C, const FVector& Out);
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out);
	void Box(const FVector& Center, const FVector& Size);
	/** Poutre de section W x H entre deux points. */
	void Beam(const FVector& A, const FVector& B, double W, double H, const FVector& Up = FVector::UpVector);
	/** Boule a facettes, bosselee selon Rough. */
	void Blob(const FVector& Center, const FVector& Radius, int32 Sub, double Rough = 0, int32 Seed = 0, bool bFlat = true);
	/** Fuseau : banane, gousse, piquant... */
	void Spindle(const FVector& A, const FVector& B, double R, int32 Sides = 4);
	void Loft(const TArray<TArray<FVector>>& Rings, bool bFlat, bool bCapA = false, bool bCapB = false, const TArray<TArray<FLinearColor>>* Cols = nullptr);
	/** Tour : profil (rayon, hauteur) autour de Z. */
	void Lathe(TConstArrayView<FVector2D> Profile, int32 Sides, bool bFlat, const FVector& Base = FVector::ZeroVector);
	void Tube(TConstArrayView<FVector> Path, TConstArrayView<double> Radii, int32 Sides, bool bFlat);
	/** Feuille ou rameau decoupe dans la planche : part de Base vers D, large de W, long de L, courbe de Bend autour de S (radians).
	 *  Fold : pliure le long de la nervure. Out : normale d'ensemble de la couronne, melangee a celle de la feuille selon Soft.
	 *  Tint : teinte, l'alpha porte l'ombre du feuillage ; Tip : ombre au bout. */
	struct FCard { EFeuille Cell; double W, L; int32 N = 1; double Bend = 0, Fold = 0, Soft = 0.7, Tip = 1; bool bMirror = false; };
	void Card(const FVector& Base, FVector D, FVector S, const FVector& Out, const FLinearColor& Tint, const FCard& C);
	void Append(const FMsfMesh& O, const FTransform& X);
	/** Degrade vertical applique aux sommets ajoutes depuis From. */
	/** Recalcule des normales douces pour les formes pleines ajoutees depuis FromV, FromT. */
	void Soften(int32 FromV, int32 FromT);
	void Shade(int32 From, double Z0, double Z1, FLinearColor Low, FLinearColor High);
	/** Le vent augmente avec la hauteur, pour les sommets ajoutes depuis From. */
	void Sway(int32 From, double Z0, double Z1, double Amp);
	/** Texte en relief : U = sens de lecture, W = haut des lettres. */
	void Text(const FString& S, const FVector& Center, const FVector& U, const FVector& W, double Height, double Thick, double Depth);

	/** Tampons du moteur, avec un second niveau de detail pour le lointain. Peut tourner hors du fil principal. */
	TUniquePtr<FStaticMeshRenderData> Bake(const FMsfMesh* Far = nullptr, float FarScreen = 0.1f) const;
	static UStaticMesh* Mount(UObject* Outer, UMaterialInterface* Mat, TUniquePtr<FStaticMeshRenderData> Data, UMaterialInterface* Leaves = nullptr);
	UStaticMesh* Build(UObject* Outer, UMaterialInterface* Mat, const FMsfMesh* Far = nullptr, float FarScreen = 0.1f, UMaterialInterface* Leaves = nullptr) const { return Mount(Outer, Mat, Bake(Far, FarScreen), Leaves); }
	/** Ecriture et lecture compactes, pour garder les corps sculptes sur le disque. */
	void Store(FArchive& A);
};

/** Grain habituel d'un objet, le temps d'un bloc : tout ce qu'on y peint est en bois, en toile, en tole... */
struct FGrain
{
	FMsfMesh& M;
	int32 Old;
	FGrain(FMsfMesh& In, int32 K) : M(In), Old(In.Usual) { M.Usual = K; }
	~FGrain() { M.Usual = Old; }
	FGrain(const FGrain&) = delete;
};
