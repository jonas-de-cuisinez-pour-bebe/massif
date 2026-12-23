#include "MsfExport.h"
#include "MsfIsland.h"
#include "MsfRider.h"
#include "MsfWorld.h"
#include "Camera/CameraComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"

namespace
{
	FString Dir;
	TUniquePtr<FArchive> Raw;
	TMap<const void*, int32> Ids, Spots, Roots;
	TArray<TPair<FString, TArray<FString>>> Lists;
	TArray<TPair<FString, FString>> Values;
}

bool MsfExport::On()
{
	static const bool bOn = FParse::Value(FCommandLine::Get(), TEXT("exporte="), Dir) && !Dir.IsEmpty();
	return bOn;
}

FString MsfExport::Num(double X) { return FMath::IsFinite(X) ? FString::Printf(TEXT("%.17g"), X) : FString(TEXT("null")); }

FString MsfExport::Row(TConstArrayView<double> L)
{
	FString S = TEXT("[");
	for (int32 I = 0; I < L.Num(); ++I) S += (I ? TEXT(",") : TEXT("")) + Num(L[I]);
	return S + TEXT("]");
}

FString MsfExport::Text(const FString& S) { return TEXT("\"") + S.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\"")) + TEXT("\""); }

FString MsfExport::Where(const FTransform& X)
{
	const FVector P = X.GetLocation(), Z = X.GetScale3D();
	const FQuat Q = X.GetRotation();
	const double L[10] = { P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W, Z.X, Z.Y, Z.Z };
	return Row(L);
}

FString MsfExport::Lay(const void* Data, int64 Count, int64 Size)
{
	if (!Raw)
	{
		IFileManager::Get().MakeDirectory(*Dir, true);
		Raw.Reset(IFileManager::Get().CreateFileWriter(*(Dir / TEXT("monde.brut"))));
	}
	const int64 At = Raw->Tell();
	if (Count) Raw->Serialize(const_cast<void*>(Data), Count * Size);
	return FString::Printf(TEXT("[%lld,%lld]"), At, Count);
}

/** Un sommet fait vingt nombres de quatre octets : place, normale, couleur, UV, UW, X, Hand, UX. */
FString MsfExport::Shape(const FMsfMesh& M)
{
	static_assert(sizeof(FMsfMesh::FVert) == 80, "alleger.mjs attend vingt nombres par sommet");
	return FString::Printf(TEXT("{\"v\":%s,\"t\":%s,\"f\":%s,\"bouge\":%d}"), *Lay(M.V), *Lay(M.T), *Lay(M.F), int32(M.bMoves));
}

int32 MsfExport::Card(const TCHAR* List, const FString& Json)
{
	for (auto& L : Lists) if (L.Key == List) return L.Value.Add(Json);
	return Lists.Emplace_GetRef(List, TArray<FString>()).Value.Add(Json);
}

void MsfExport::Set(const TCHAR* Name, const FString& Json) { Values.Emplace(Name, Json); }

void MsfExport::Model(const UStaticMesh* Id, const FMsfMesh& M, const TCHAR* Material)
{
	Ids.Add(Id, Card(TEXT("modeles"), FString::Printf(TEXT("{\"matiere\":%s,\"proche\":%s}"), *Text(Material), *Shape(M))));
}

void MsfExport::Place(const USceneComponent* C, const UStaticMesh* Id, const FTransform& X, double Cull, bool bShadow, const USceneComponent* Parent)
{
	const int32* M = Ids.Find(Id);
	if (!M) return;
	const int32 Root = !Parent ? -1 : Roots.Contains(Parent) ? Roots[Parent] : Roots.Add(Parent, Roots.Num());
	Spots.Add(C, Card(TEXT("places"), FString::Printf(TEXT("{\"modele\":%d,\"ou\":%s,\"loin\":%s,\"ombre\":%d,\"sur\":%d}"), *M, *Where(X), *Num(Cull), int32(bShadow), Root)));
}

int32 MsfExport::Spot(const USceneComponent* C) { const int32* S = Spots.Find(C); return S ? *S : -1; }

void MsfExport::Bodies(const FString& Name, const TArray<FMsfMesh>& Kept)
{
	for (int32 I = 0; I + 1 < Kept.Num(); I += 2) Card(*Name, FString::Printf(TEXT("{\"proche\":%s,\"loin\":%s}"), *Shape(Kept[I]), *Shape(Kept[I + 1])));
}

void MsfExport::Island()
{
	const FMsfIsland& I = FMsfIsland::Get();
	Set(TEXT("ile"), FString::Printf(TEXT("{\"tour\":%s,\"minZ\":%s,\"maxZ\":%s,\"route\":%s,\"T\":%s,\"rivage\":%s,\"rivageK\":%s,\"plage\":%s,\"hauteurs\":%s,\"distances\":%s,\"proches\":%s}"),
		*Num(I.Total), *Num(I.MinZ), *Num(I.MaxZ), *Lay(I.Pts), *Lay(I.Ts), *Lay(I.ShoreR), *Lay(I.ShoreK), *Lay(I.BeachF), *Lay(I.Heights), *Lay(I.RD), *Lay(I.RI)));
	for (const FMsfIsland::FZone& Z : FMsfIsland::Zones()) Card(TEXT("lieux"), FString::Printf(TEXT("{\"T\":%s,\"nom\":%s}"), *Num(Z.T), *Text(Z.Name)));

	// Des questions au hasard, et les reponses du jeu
	FRandomStream R(7);
	for (int32 K = 0; K < 400; ++K)
	{
		const double S = R.FRandRange(-500, 14000), T = R.FRandRange(0, 15), X = R.FRandRange(-1400, 1400), Y = R.FRandRange(-1400, 1400), Lat = R.FRandRange(-20, 20);
		const FVector A = I.At(S), D = I.Dir(S), Rt = I.Right(S), N = A + Rt * Lat;
		int32 Q, Qn;
		const double Rd = I.RoadDist(X, Y, Q), Rn = I.RoadDist(N.X, N.Y, Qn);
		const double L[] = { S, T, X, Y, Lat, A.X, A.Y, A.Z, D.X, D.Y, D.Z, Rt.X, Rt.Y, I.Grade(S), I.Curve(S), I.TAt(S - FMath::FloorToDouble(S / I.Length()) * I.Length()), I.SAtT(T), I.Ground(X, Y), I.Surface(X, Y), Rd, double(Q),
			I.Surface(N.X, N.Y), Rn, double(Qn), I.Shore(X, Y), I.Beach(X, Y), FMsfIsland::VergeZ(Lat) };
		Card(TEXT("reponses"), Row(L));
	}
}

void MsfExport::Close()
{
	FString S = TEXT("{\n");
	for (const auto& V : Values) S += Text(V.Key) + TEXT(":") + V.Value + TEXT(",\n");
	for (int32 K = 0; K < Lists.Num(); ++K) S += Text(Lists[K].Key) + TEXT(":[\n") + FString::Join(Lists[K].Value, TEXT(",\n")) + (K + 1 < Lists.Num() ? TEXT("\n],\n") : TEXT("\n]\n"));
	S += TEXT("}\n");
	const int64 Size = Raw ? Raw->Tell() : 0;
	Raw.Reset();
	FFileHelper::SaveStringToFile(S, *(Dir / TEXT("monde.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogTemp, Display, TEXT("MSF export : %.0f Mo dans %s"), Size / 1e6, *Dir);
}

/** Habitants, bateaux, oiseaux, fumee : qui bouge, d'ou et comment. A faire avant la premiere image, quand chacun est a sa place de depart. */
void AMsfWorld::Export() const
{
	using namespace MsfExport;
	for (const FMsfClip& C : Clips)
	{
		FString N;
		for (const FMsfClip::FNote& K : C.Notes) { const double L[4] = { K.At, double(K.Id), K.bBack ? 1.0 : 0.0, K.Len }; N += (N.IsEmpty() ? TEXT("") : TEXT(",")) + Row(L); }
		Card(TEXT("gestes"), FString::Printf(TEXT("{\"premier\":%d,\"nombre\":%d,\"duree\":%s,\"souffle\":%d,\"notes\":[%s]}"), C.First, C.Count, *Num(C.Period), int32(C.bIdle), *N));
	}
	for (const FMsfActor& A : Actors)
	{
		const double L[7] = { A.Phase, A.Speed, A.S, A.S0, A.S1, A.Lat, double(A.Role) };
		Card(TEXT("gens"), FString::Printf(TEXT("{\"geste\":%d,\"ou\":%s,\"vie\":%s}"), A.Clip, *Where(A.C->GetComponentTransform()), *Row(L)));
	}
	for (const FMsfPeer& P : Peers) { const double L[6] = { P.S, P.V, P.Watts, P.Crank, P.Lat, double(P.Clip) }; Card(TEXT("cyclistesCroises"), Row(L)); }
	auto Drift = [](const TCHAR* Name, const TArray<FFloat>& From)
	{
		for (const FFloat& F : From) { const double L[7] = { double(MsfExport::Spot(F.C)), F.P.X, F.P.Y, F.P.Z, F.Yaw, F.Phase, F.Speed }; Card(Name, Row(L)); }
	};
	Drift(TEXT("bateaux"), Boats); Drift(TEXT("oiseaux"), Birds); Drift(TEXT("fumee"), Smoke);
	Set(TEXT("terrain"), Where(Court));
	Set(TEXT("ballon"), FString::FromInt(MsfExport::Spot(Ball)));
	Set(TEXT("echange"), Num(corps::ECHANGE));
	Set(TEXT("loinHabitants"), Num(Studio.FarScreen));
}

void AMsfRider::Export()
{
	using namespace MsfExport;
	Set(TEXT("penchePied"), Row(DownTilt)); Set(TEXT("pencheElan"), Row(PushTilt));
	Set(TEXT("loinCyclistes"), Num(Studio.FarScreen));
	MsfExport::Island();

	// Une sortie jouee sans image, par les vraies fonctions du jeu : la version navigateur doit retrouver les memes nombres.
	static const double Plan[][2] = { {0, 0}, {2, 180}, {70, 0}, {170, 240}, {400, 90}, {520, 420}, {600, 0}, {660, 150}, {1500, 300}, {1800, 0} };
	{
		FString P;
		for (const auto& L : Plan) P += (P.IsEmpty() ? TEXT("") : TEXT(",")) + Row(L);
		Set(TEXT("sortiePlan"), TEXT("[") + P + TEXT("]"));
	}
	Stand();
	TArray<double> Told;
	const double Dt = 1.0 / 60;
	int32 Next = 0;
	for (int32 K = 0; K < 60 * 1840; ++K)
	{
		if (Next < int32(UE_ARRAY_COUNT(Plan)) && K >= Plan[Next][0] * 60) Target = Plan[Next++][1];
		Ride(Dt);
		if (K % 20) continue;
		View = K / 20 % 4;
		Place(); Film();
		const FVector P = GetActorLocation(), Cp = Camera->GetComponentLocation();
		const FQuat Q = GetActorQuat(), Cq = Camera->GetComponentQuat();
		Told.Append({ double(K), S, V, Watts, Cadence, Ridden, Climbed, Clock, Spin, Lean, double(Stance.etat), Stance.geste, Stance.redresse, Stance.tour, Stance.allure, double(Poses.IndexOfByKey(Body->GetStaticMesh())),
			double(Body->GetCustomPrimitiveData().Data[0]), P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W, Cp.X, Cp.Y, Cp.Z, Cq.X, Cq.Y, Cq.Z, Cq.W, double(Camera->FieldOfView) });
	}
	Set(TEXT("sortie"), Lay(Told));
	Log.ferme(Here());
	const seance::Bilan B = Log.bilan();
	const double L[] = { B.km, B.roule, B.monte, B.watts, B.pointe, B.kmh, B.kmhMax, B.kcal, B.haut, double(Log.points.size()) };
	Set(TEXT("sortieBilan"), Row(L));
	Close();
	FPlatformMisc::RequestExit(false);
}
