#include "MsfWorld.h"
#include "MsfExport.h"
#include "MsfIsland.h"
#include "MsfModels.h"
#include "MsfPhysics.h"
#include "Async/ParallelFor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
using namespace MsfCol;
using Msf::Smooth;
using Msf::Noise;

static const FVector SunDir = FVector(-0.80, -0.42, 0.50).GetSafeNormal();

AMsfWorld::AMsfWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));

	auto* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Soleil"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation((-SunDir).Rotation());
	Sun->Intensity = 5.6f;
	Sun->LightColor = FColor(255, 222, 178);
	Sun->ContactShadowLength = 0.03f;
	Sun->LightSourceAngle = 1.2f;
	Sun->DynamicShadowDistanceMovableLight = 11000.f;
	Sun->DynamicShadowCascades = 3;
	Sun->CascadeDistributionExponent = 2.6f;
	Sun->FarShadowCascadeCount = 1;
	Sun->FarShadowDistance = 90000.f;

	auto* Ambient = CreateDefaultSubobject<USkyLightComponent>(TEXT("Ambiance"));
	Ambient->SetupAttachment(RootComponent);
	Ambient->SetMobility(EComponentMobility::Movable);
	Ambient->SetRelativeLocation(FVector(0, 0, 30000));
	Ambient->SourceType = SLS_CapturedScene;
	Ambient->bRealTimeCapture = false;
	Ambient->SkyDistanceThreshold = 600000.f;
	Ambient->Intensity = 1.10f;
	Ambient->LightColor = FColor(255, 195, 220); // le ciel est bleu-vert : sans cela les ombres virent au canard
	// Rebond du sable et de l'herbe, a defaut d'illumination globale.
	Ambient->bLowerHemisphereIsBlack = true;
	Ambient->LowerHemisphereColor = FLinearColor(0.44f, 0.33f, 0.20f);

	auto* Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Brume"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogDensity(0.0021f);
	Fog->SetFogHeightFalloff(0.012f);
	Fog->SetFogInscatteringColor(FLinearColor(0.52f, 0.72f, 0.66f));
	Fog->SetDirectionalInscatteringColor(FLinearColor(0.75f, 0.38f, 0.12f));
	Fog->SetDirectionalInscatteringExponent(7.f);
	Fog->SetDirectionalInscatteringStartDistance(20000.f);
	Fog->SetStartDistance(9000.f);
	Fog->SetFogMaxOpacity(0.50f);
	Fog->SetFogCutoffDistance(2500000.f);

	auto* Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Image"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;
	FPostProcessSettings& P = Post->Settings;
	P.bOverride_AutoExposureMethod = true; P.AutoExposureMethod = AEM_Manual;
	P.bOverride_AutoExposureApplyPhysicalCameraExposure = true; P.AutoExposureApplyPhysicalCameraExposure = false;
	P.bOverride_AutoExposureBias = true; P.AutoExposureBias = 0.0f;
	P.bOverride_BloomIntensity = true; P.BloomIntensity = 0.45f;
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = 0.28f;
	P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(1.10, 1.10, 1.10, 1);
	P.bOverride_ColorContrast = true; P.ColorContrast = FVector4(1.04, 1.04, 1.04, 1);
	P.bOverride_ColorGainHighlights = true; P.ColorGainHighlights = FVector4(1.03, 1.0, 0.94, 1);
	P.bOverride_FilmGrainIntensity = true; P.FilmGrainIntensity = 0.10f;
	P.bOverride_AmbientOcclusionIntensity = true; P.AmbientOcclusionIntensity = 0.65f;
	P.bOverride_AmbientOcclusionRadius = true; P.AmbientOcclusionRadius = 90.f;
}

UMaterialInterface* AMsfWorld::Mat(const TCHAR* Name)
{
	if (const TObjectPtr<UMaterialInterface>* M = Mats.Find(Name)) return *M;
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
	if (!M) UE_LOG(LogTemp, Error, TEXT("MSF matiere absente : %s"), Name);
	Mats.Add(Name, M);
	return M;
}

FTransform AMsfWorld::Spot(double S, double Lat, double Yaw, double Dz, double Scale)
{
	const FMsfIsland& I = FMsfIsland::Get();
	FVector P = I.At(S) + I.Right(S) * Lat;
	P.Z = (FMath::Abs(Lat) < 13 ? P.Z + FMsfIsland::VergeZ(Lat) : I.Surface(P.X, P.Y)) + Dz;
	return FTransform(FRotator(0, I.Dir(S).Rotation().Yaw + Yaw, 0), P * 100, FVector(Scale));
}

UStaticMesh* AMsfWorld::Model(TFunctionRef<void(FMsfMesh&)> Fn, const TCHAR* Material)
{
	FMsfMesh M;
	Fn(M);
	UStaticMesh* R = M.Build(this, Mat(Material));
	Meshes.Add(R);
	if (MsfExport::On()) MsfExport::Model(R, M, Material);
	return R;
}

UStaticMeshComponent* AMsfWorld::Put(UStaticMesh* Mesh, const FTransform& X, double Cull, bool bShadow, USceneComponent* Parent)
{
	auto* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	C->SetupAttachment(Parent ? Parent : RootComponent.Get());
	C->SetRelativeTransform(X);
	if (Cull > 0) C->SetCullDistance(Cull * 100);
	C->SetWorldPositionOffsetDisableDistance(12000);
	C->RegisterComponent();
	if (MsfExport::On()) MsfExport::Place(C, Mesh, X, Cull, bShadow, Parent);
	return C;
}

void AMsfWorld::Clear(double S, double Lat, double R)
{
	const FMsfIsland& I = FMsfIsland::Get();
	const FVector P = I.At(S) + I.Right(S) * Lat;
	Clears.Add({ FVector2D(P.X, P.Y), R });
}

float AMsfWorld::LavaAt(double X, double Y, float& Flow) const
{
	const FVector V = FMsfIsland::Volcano();
	const double Dx = X - V.X, Dy = Y - V.Y, R = FMath::Sqrt(Dx * Dx + Dy * Dy);
	const double A = FMath::FindDeltaAngleRadians(LavaYaw, FMath::Atan2(Dy, Dx)), N = Noise(X, Y, 130);
	const double Off = R * A + 24 * FMath::Sin(R / 47) + 12 * FMath::Sin(R / 19 + 1);
	Flow = (1 - Smooth(5, 13, FMath::Abs(Off))) * Smooth(48, 66, R) * (1 - Smooth(LavaR - 75, LavaR - 45, R));
	return (1 - Smooth(0.27, 0.42, FMath::Abs(A + 0.12 * N))) * Smooth(42, 80, R) * (1 - Smooth(LavaR + 45, LavaR + 120, R + 60 * N));
}

/** Sable : toute la plage a droite de la route, un lisere seulement cote terre ; ailleurs, au ras de l'eau. */
static double Dune(const FMsfIsland& I, double X, double Y)
{
	int32 Q;
	const double B = I.Beach(X, Y), D = I.RoadDist(X, Y, Q);
	if (B < 0.02) return 0;
	const double Low = B * (1 - Smooth(2.6, 4.2, I.Ground(X, Y)));
	if (D > 190) return Low;
	const double T = I.TAt(Q * I.Step()), K = Smooth(0.85, 1.25, T) * (1 - Smooth(3.5, 3.85, T));
	const FVector P = I.Pt(Q), R = I.Right(Q * I.Step());
	const bool bSea = (X - P.X) * R.X + (Y - P.Y) * R.Y > 0;
	return FMath::Max(Low * (bSea || D > 20 ? 1.0 : 0.0), K * (bSea ? 1.0 : 1 - Smooth(4.5, 12, D)));
}

/** Pour la version navigateur : une dalle de relief, un troncon de route ou un quartier de mer, tel qu'il part a la carte graphique. */
static void Keep(const TCHAR* List, const TArray<FVector>& Vs, const TArray<FVector>& Ns, const TArray<int32>& Tris, const TArray<FVector2D>& U0, const TArray<FVector2D>& U1, const TArray<FLinearColor>& Cs)
{
	if (!MsfExport::On()) return;
	using MsfExport::Lay;
	MsfExport::Card(List, FString::Printf(TEXT("{\"p\":%s,\"n\":%s,\"t\":%s,\"u0\":%s,\"u1\":%s,\"c\":%s}"), *Lay(Vs), *Lay(Ns), *Lay(Tris), *Lay(U0), *Lay(U1), *Lay(Cs)));
}

static double Ocre(double T, double D)
{
	const double Fields = Smooth(5.0, 5.35, T) * (1 - Smooth(6.45, 6.8, T)), Market = Smooth(3.2, 3.4, T) * (1 - Smooth(4.25, 4.5, T));
	return FMath::Max3(0.8 * (1 - Smooth(5, 14, D)), Fields * (1 - Smooth(40, 62, D)), Market * (1 - Smooth(18, 34, D)));
}

void AMsfWorld::BuildTerrain()
{
	const FMsfIsland& I = FMsfIsland::Get();
	constexpr int32 Tile = 58;
	for (int32 TJ = 0; TJ < Msf::Side - 1; TJ += Tile)
		for (int32 TI = 0; TI < Msf::Side - 1; TI += Tile)
		{
			const int32 W = Tile + 1;
			TArray<FVector> Vs, Ns; TArray<int32> Tris; TArray<FVector2D> U0, U1; TArray<FLinearColor> Cs; TArray<FProcMeshTangent> Ts;
			Vs.SetNum(W * W); Ns.SetNum(W * W); U0.Init(FVector2D(100, 0), W * W); U1.Init(FVector2D::ZeroVector, W * W); Cs.SetNum(W * W); Ts.Init(FProcMeshTangent(1, 0, 0), W * W);
			ParallelFor(W, [&](int32 J)
			{
				for (int32 K = 0; K < W; ++K)
				{
					const int32 A = TI + K, B = TJ + J;
					const double X = A * Msf::Cell - Msf::Half, Y = B * Msf::Cell - Msf::Half;
					Vs[J * W + K] = FVector(X, Y, I.H(A, B)) * 100;
					Ns[J * W + K] = FVector(I.H(A - 1, B) - I.H(A + 1, B), I.H(A, B - 1) - I.H(A, B + 1), 2 * Msf::Cell).GetSafeNormal();
					int32 Q;
					const double D = I.RoadDist(X, Y, Q);
					float Flow;
					const float Lava = LavaAt(X, Y, Flow);
					Cs[J * W + K] = FLinearColor(Dune(I, X, Y), Lava, Flow, D < 190 ? Ocre(I.TAt(Q * I.Step()), D) * (1 - Dune(I, X, Y)) : 0);
				}
			});
			for (int32 J = 0; J < Tile; ++J)
				for (int32 K = 0; K < Tile; ++K)
				{
					const int32 A = J * W + K;
					if (Vs[A].Z < -1300 && Vs[A + W + 1].Z < -1300 && Vs[A + 1].Z < -1300 && Vs[A + W].Z < -1300) continue;
					Tris.Append({ A, A + W, A + 1, A + 1, A + W, A + W + 1 });
				}
			if (!Tris.Num()) continue;
			auto* M = NewObject<UProceduralMeshComponent>(this);
			M->SetupAttachment(RootComponent);
			M->RegisterComponent();
			M->CreateMeshSection_LinearColor(0, Vs, Tris, Ns, U0, U1, U1, U1, Cs, Ts, false, false);
			M->SetMaterial(0, Mat(TEXT("M_Sol")));
			M->SetCastFarShadow(true);
			Keep(TEXT("sol"), Vs, Ns, Tris, U0, U1, Cs);
		}
	// Lac de lave au fond du cratere
	const FVector V = FMsfIsland::Volcano();
	UStaticMesh* Lake = Model([](FMsfMesh& M) { static const FVector2D P[4] = { {6600, -300}, {6500, 0}, {3000, 70}, {1, 100} }; M.Lathe(P, 40, false); }, TEXT("M_Lave"));
	Put(Lake, FTransform(FVector(V.X, V.Y, 298.5) * 100), 0, false);
}

void AMsfWorld::BuildRoad()
{
	const FMsfIsland& I = FMsfIsland::Get();
	static const double L[13] = { -17, -14, -9.5, -5, -3.6, -1.8, 0, 1.8, 3.6, 5, 9.5, 14, 17 };
	const int32 Chunk = 60, W = 13;
	for (int32 Start = 0; Start < I.Num(); Start += Chunk)
	{
		const int32 N = FMath::Min(Chunk, I.Num() - Start);
		TArray<FVector> Vs, Ns; TArray<int32> Tris; TArray<FVector2D> U0, U1, U2; TArray<FLinearColor> Cs; TArray<FProcMeshTangent> Ts;
		for (int32 K = 0; K <= N; ++K)
		{
			const int32 Q = Start + K;
			const double S = Q * I.Step(), T = I.TAt(S), Kv = (I.Curve(S - 6) + I.Curve(S) * 2 + I.Curve(S + 6)) / 4;
			const FVector P = I.Pt(Q), R = I.Right(S);
			const double Kerb = FMath::Sign(Kv) * Smooth(0.009, 0.020, FMath::Abs(Kv)), Petal = Smooth(12.7, 13.0, T) * (1 - Smooth(14.0, 14.4, T));
			// Cote interieur d'un lacet : on resserre le talus pour qu'il ne se replie pas.
			const double Room = 0.82 / FMath::Max(1e-4, FMath::Abs(Kv));
			for (int32 J = 0; J < W; ++J)
			{
				double Lat = L[J];
				if (Lat * Kv > 0) Lat = FMath::Sign(Lat) * FMath::Min(FMath::Abs(Lat), Room);
				const FVector O = P + R * Lat + FVector(0, 0, FMath::Abs(L[J]) > 16 ? -1.9 : FMsfIsland::VergeZ(L[J]));
				float Flow;
				const float Lava = LavaAt(O.X, O.Y, Flow);
				Vs.Add(O * 100); U0.Add(FVector2D(L[J], S)); U1.Add(FVector2D(Kerb, Petal)); Ts.Add(FProcMeshTangent(1, 0, 0));
				Cs.Add(FLinearColor(Dune(I, O.X, O.Y), Lava, Flow, Ocre(T, FMath::Abs(L[J])) * (1 - Dune(I, O.X, O.Y))));
			}
		}
		for (int32 K = 0; K <= N; ++K)
			for (int32 J = 0; J < W; ++J)
			{
				const int32 A = K * W + J, Lo = FMath::Max(K - 1, 0) * W + J, Hi = FMath::Min(K + 1, N) * W + J;
				FVector X = Vs[Hi] - Vs[Lo], Y = Vs[K * W + FMath::Min(J + 1, W - 1)] - Vs[K * W + FMath::Max(J - 1, 0)];
				FVector Nn = FVector::CrossProduct(X, Y).GetSafeNormal();
				if (Nn.Z < 0) Nn = -Nn;
				// Au bord du ruban, l'eclairage est celui du terrain : pas de pli visible.
				if (FMath::Abs(L[J]) > 9)
				{
					const FVector O = Vs[A] / 100;
					const FVector G = FVector(I.Ground(O.X - 5, O.Y) - I.Ground(O.X + 5, O.Y), I.Ground(O.X, O.Y - 5) - I.Ground(O.X, O.Y + 5), 10).GetSafeNormal();
					Nn = FMath::Lerp(Nn, G, FMath::Abs(L[J]) > 12 ? 1.0 : 0.5).GetSafeNormal();
				}
				Ns.Add(Nn);
			}
		for (int32 K = 0; K < N; ++K)
			for (int32 J = 0; J + 1 < W; ++J) { const int32 A = K * W + J; Tris.Append({ A, A + 1, A + W, A + 1, A + W + 1, A + W }); }
		auto* M = NewObject<UProceduralMeshComponent>(this);
		M->SetupAttachment(RootComponent);
		M->RegisterComponent();
		M->CreateMeshSection_LinearColor(0, Vs, Tris, Ns, U0, U1, U2, U2, Cs, Ts, false, false);
		M->SetMaterial(0, Mat(TEXT("M_Sol")));
		M->SetCastShadow(false);
		Keep(TEXT("route"), Vs, Ns, Tris, U0, U1, Cs);
	}
}

void AMsfWorld::BuildSea()
{
	const FMsfIsland& I = FMsfIsland::Get();
	static const double O[] = { -16, -8, -3, 0, 3, 7, 12, 18, 26, 36, 48, 62, 78, 96, 116, 138, 162, 188, 216, 246, 280, 320, 370, 430, 510, 620, 780, 1000, 1400, 2200, 4000, 8000, 16000 };
	const int32 NR = UE_ARRAY_COUNT(O), NA = 72, Parts = 10;
	const FVector Is[3] = { FVector(3 * Msf::K, 43.5 * Msf::K, 46), FVector(-14 * Msf::K, 47 * Msf::K, 34), FVector(17.5 * Msf::K, 37.5 * Msf::K, 27) };
	for (int32 Pt = 0; Pt < Parts; ++Pt)
	{
		TArray<FVector> Vs, Ns; TArray<int32> Tris; TArray<FVector2D> U; TArray<FLinearColor> Cs; TArray<FProcMeshTangent> Ts;
		for (int32 A = 0; A <= NA; ++A)
		{
			const double An = UE_DOUBLE_TWO_PI * (Pt + double(A) / NA) / Parts, R0 = I.ShoreRadius(An);
			for (int32 J = 0; J < NR; ++J)
			{
				const double R = FMath::Lerp(R0 + O[J], O[J] + 1150, Smooth(500, 2200, O[J])), X = R * FMath::Cos(An), Y = R * FMath::Sin(An);
				double B = I.Beach(X, Y), D = -I.Shore(X, Y) + FMath::Lerp(0.8, 4.5, B);
				for (const FVector& Q : Is) { const double E = FMath::Sqrt(FMath::Square(X - Q.X) + FMath::Square(Y - Q.Y)) - Q.Z; if (E < D) { B = FMath::Lerp(1.0, B, Smooth(10, 60, E)); D = E; } }
				Vs.Add(FVector(X, Y, 0) * 100); Ns.Add(FVector::UpVector); U.Add(FVector2D(D, B)); Cs.Add(FLinearColor::White); Ts.Add(FProcMeshTangent(1, 0, 0));
			}
		}
		for (int32 A = 0; A < NA; ++A)
			for (int32 J = 0; J + 1 < NR; ++J) { const int32 K = A * NR + J; Tris.Append({ K, K + NR, K + 1, K + 1, K + NR, K + NR + 1 }); }
		auto* M = NewObject<UProceduralMeshComponent>(this);
		M->SetupAttachment(RootComponent);
		M->RegisterComponent();
		M->CreateMeshSection_LinearColor(0, Vs, Tris, Ns, U, Cs, Ts, false, false);
		M->SetMaterial(0, Mat(TEXT("M_Mer")));
		M->SetCastShadow(false);
		Keep(TEXT("mer"), Vs, Ns, Tris, U, U, Cs);
	}
}

void AMsfWorld::BuildSky()
{
	Dome = Put(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")), FTransform(FQuat::Identity, FVector::ZeroVector, FVector(60000)), 0, false);
	Dome->SetMaterial(0, Mat(TEXT("M_Ciel")));
	Dome->bNeverDistanceCull = true;
	// Panache du volcan
	const FVector V = FMsfIsland::Volcano();
	UStaticMesh* Puff = Model([](FMsfMesh& M) { M.Paint(FLinearColor(1, 1, 1), 1.f); M.Blob(FVector::ZeroVector, FVector(3000, 3000, 2500), 3, 0.16, 5, false); }, TEXT("M_Fumee"));
	for (int32 I = 0; I < 15; ++I) Smoke.Add({ Put(Puff, FTransform(V * 100), 0, false), FVector(V.X, V.Y, 300) * 100, I * 47.0, I / 15.0, 1 });
}

/** Un coin de plage : parasol, serviettes. Faux s'il y a deja le volley, le bar ou les agres. */
static constexpr int32 Nests = 84;
static bool Nest(int32 K, double& T, double& Lat)
{
	T = 1.33 + K * 0.0225;
	Lat = 11.0 + ((K * 7) % 5) * 5.4 + (K % 3) * 0.8;
	for (const FVector2D& P : { FVector2D(1.52, 0.035), FVector2D(1.61, 0.03), FVector2D(1.74, 0.02), FVector2D(1.83, 0.02), FVector2D(2.05, 0.05), FVector2D(2.38, 0.02), FVector2D(2.72, 0.035), FVector2D(3.02, 0.02) }) if (FMath::Abs(T - P.X) < P.Y) return false;
	return true;
}

void AMsfWorld::BuildScenery()
{
	const FMsfIsland& I = FMsfIsland::Get();
	auto S = [&](double T) { return I.SAtT(T); };
	FRandomStream R(1970);

	// --- Arches et panneaux
	Put(Model([](FMsfMesh& M) { MsfModel::Arch(M, TEXT("MASSIF")); }), Spot(S(1.0), 0, 0));
	Put(Model([](FMsfMesh& M) { MsfModel::Arch(M, TEXT("LE COL")); }), Spot(S(9.05), 0, 0));
	const FLinearColor Sc[4] = { Orange, Moutarde, Turquoise, Avocat };
	int32 Ns = 0;
	for (const FMsfIsland::FZone& Z : FMsfIsland::Zones())
	{
		const FString Name = FString(Z.Name).ToUpper();
		Put(Model([&](FMsfMesh& M) { MsfModel::Sign(M, Name, Sc[Ns++ % 4]); }), Spot(S(Z.T) + 16, 7.2, 8), 420);
		Clear(S(Z.T) + 16, 7.2, 5);
	}

	// --- Anse Mangue : bar, paillotes, parasols, volley, agres, pirogues
	Put(Model([](FMsfMesh& M) { MsfModel::BeachBar(M); }), Spot(S(1.52), 17.5, -90)); Clear(S(1.52), 17.5, 9);
	UStaticMesh* Hut = Model([](FMsfMesh& M) { MsfModel::StrawHut(M); });
	for (const FVector2D P : { FVector2D(1.74, 19), FVector2D(1.83, 27), FVector2D(2.38, 19), FVector2D(3.02, 20) }) { Put(Hut, Spot(S(P.X), P.Y, P.Y * 7)); Clear(S(P.X), P.Y, 6); }
	Court = Spot(S(2.05), 22, 0, 0.02);
	Put(Model([](FMsfMesh& M) { MsfModel::VolleyCourt(M); }), Court); Clear(S(2.05), 22, 13);
	Put(Model([](FMsfMesh& M) { MsfModel::Workout(M); }), Spot(S(2.72), 19, 0)); Clear(S(2.72), 19, 8);
	UStaticMesh *Para[4], *Tow[4], *Lou[3], *Surf[4], *Pir[4], *Sail[4];
	const FLinearColor A4[4] = { Orange, Turquoise, Moutarde, Petrole }, B4[4] = { Creme, Creme, Terra, Moutarde };
	for (int32 K = 0; K < 4; ++K)
	{
		Para[K] = Model([&](FMsfMesh& M) { MsfModel::Parasol(M, A4[K], B4[K]); });
		Tow[K] = Model([&](FMsfMesh& M) { MsfModel::Towel(M, A4[(K + 1) % 4], B4[(K + 2) % 4]); });
		Surf[K] = Model([&](FMsfMesh& M) { MsfModel::Surfboard(M, A4[K], A4[(K + 2) % 4]); });
		Pir[K] = Model([&](FMsfMesh& M) { MsfModel::Pirogue(M, K, false); });
		Sail[K] = Model([&](FMsfMesh& M) { MsfModel::Pirogue(M, K, true); });
		if (K < 3) Lou[K] = Model([&](FMsfMesh& M) { MsfModel::Lounger(M, A4[K], Creme); });
	}
	for (int32 K = 0; K < Nests; ++K)
	{
		double T, Lat;
		if (!Nest(K, T, Lat)) continue;
		const double Sx = S(T);
		Put(Para[K % 4], Spot(Sx, Lat, R.FRandRange(0, 360)), 450); Clear(Sx, Lat, 4);
		if (K % 4 == 1) { Put(Lou[K % 3], Spot(Sx - 1.9, Lat + 0.6, 78), 260); Put(Lou[(K + 1) % 3], Spot(Sx + 1.9, Lat + 0.6, 100), 260); }
		else { Put(Tow[K % 4], Spot(Sx - 1.7, Lat + 0.7, 84, 0.015), 200, false); Put(Tow[(K + 1) % 4], Spot(Sx + 1.6, Lat + 0.5, 97, 0.015), 200, false); }
	}
	for (int32 K = 0; K < 5; ++K) Put(Surf[K % 4], Spot(S(1.60) + K * 1.1, 21.5 + (K % 2) * 0.3, -90 + R.FRandRange(-10, 10)), 300);
	Clear(S(1.60) + 2, 21.5, 5);
	for (int32 K = 0; K < 6; ++K) { const double T = K < 3 ? 1.86 + K * 0.035 : 2.50 + K * 0.035; Put(Pir[K % 4], Spot(S(T), 55.5 + (K % 2) * 2, 74 + K * 9, 0.18)); }

	// --- Marche aux fruits
	UStaticMesh *St[6], *Hs[5];
	for (int32 K = 0; K < 6; ++K) St[K] = Model([&](FMsfMesh& M) { MsfModel::Stall(M, K); });
	for (int32 K = 0; K < 5; ++K) Hs[K] = Model([&](FMsfMesh& M) { MsfModel::House(M, K); });
	UStaticMesh* Flags = Model([](FMsfMesh& M) { MsfModel::Bunting(M, 1500); });
	const double M0 = S(3.42);
	for (int32 K = 0; K < 14; ++K) { const int32 Sd = K % 2 ? 1 : -1; Put(St[K % 6], Spot(M0 + (K / 2) * 13 + (K % 2) * 6.5, Sd * 9.6, Sd > 0 ? -90 : 90)); Clear(M0 + (K / 2) * 13 + (K % 2) * 6.5, Sd * 9.6, 5); }
	for (int32 K = 0; K < 6; ++K) Put(Flags, Spot(M0 - 8 + K * 20, 0, 0), 500);
	for (int32 K = 0; K < 10; ++K) { const int32 Sd = K % 2 ? 1 : -1; Put(Hs[K % 5], Spot(M0 - 4 + (K / 2) * 21 + (K % 2) * 9, Sd * 24, Sd > 0 ? -90 : 90, -0.1)); Clear(M0 - 4 + (K / 2) * 21 + (K % 2) * 9, Sd * 24, 9); }
	for (const FVector2D P : { FVector2D(1.30, -22), FVector2D(1.95, -24), FVector2D(2.55, -23), FVector2D(3.05, -26), FVector2D(4.95, -24), FVector2D(12.95, -20), FVector2D(13.3, 22), FVector2D(13.65, -21), FVector2D(14.05, 21), FVector2D(14.75, -24), FVector2D(0.45, 24) })
	{
		Put(Hs[FMath::RoundToInt32(P.X * 7) % 5], Spot(S(P.X), P.Y, P.Y > 0 ? -90 : 90, -0.1)); Clear(S(P.X), P.Y, 10);
	}
	Put(St[0], Spot(S(1.95) + 11, -10, 90)); Clear(S(1.95) + 11, -10, 5);
	Put(St[3], Spot(S(5.9), 10, -90)); Clear(S(5.9), 10, 5);

	// --- La Box
	Put(Model([](FMsfMesh& M) { MsfModel::TheBox(M); }), Spot(S(4.62), 30.5, -90, 0.05)); Clear(S(4.62), 30.5, 20); Clear(S(4.62) - 12, 28, 14); Clear(S(4.62) + 12, 28, 14);
	for (int32 K = 0; K < 3; ++K) Put(Flags, Spot(S(4.62) - 17 + K * 17, 0, 0), 500);

	// --- Phare
	const FVector Ph(-56 * Msf::K, 19 * Msf::K, 0);
	Put(Model([](FMsfMesh& M) { MsfModel::Lighthouse(M); }), FTransform(FRotator(0, 20, 0), FVector(Ph.X, Ph.Y, I.Surface(Ph.X, Ph.Y)) * 100));
	Clears.Add({ FVector2D(Ph.X, Ph.Y), 12 });

	// --- Voiles au large, oiseaux
	for (int32 K = 0; K < 11; ++K)
	{
		const double T = K < 7 ? 1.3 + K * 0.42 : 9.9 + (K - 7) * 0.5, Off = (K < 7 ? 66 : 90) + 90 + (K * 73 % 190);
		const FTransform X = Spot(S(T), K < 7 ? Off : -Off, 0);
		FVector P = X.GetLocation(); P.Z = 0;
		if (I.Shore(P.X / 100, P.Y / 100) > -30) continue;
		Boats.Add({ Put(Sail[K % 4], FTransform(FRotator(0, K * 67, 0), P)), P, X.Rotator().Yaw + (K % 2 ? 12 : 192), K * 1.7, 90.0 + K * 9 });
	}
	UStaticMesh* Bird = Model([](FMsfMesh& M) { MsfModel::Bird(M); });
	for (int32 K = 0; K < 14; ++K)
	{
		const FTransform X = Spot(S(K < 6 ? 1.8 : K < 10 ? 10.4 : 13.6), K < 6 ? 45 : 30, 0);
		Birds.Add({ Put(Bird, X, 420, false), X.GetLocation() + FVector(0, 0, 1700 + K * 160), K * 51.0, K * 0.9, 1.0 + (K % 3) * 0.22 });
	}
}

int32 AMsfWorld::Clip(const corps::Look& L, corps::Geste G, double Quality)
{
	const corps::Anim A = corps::anim(G);
	const int32 U = A.miroir ? A.n / 2 : A.n; // un geste en miroir revient par le meme chemin
	FMsfClip C;
	C.Period = A.duree; C.First = Studio.Shots.Num(); C.Count = U; C.bIdle = A.n == 1;
	for (int32 I = 0; I < U; ++I)
	{
		const corps::Pose P = corps::geste(L, G, double(I) / A.n);
		Studio.Shots.Add({ L, P, C.bIdle ? corps::souffle(P, G) : corps::geste(L, G, double((I + 1) % A.n) / A.n), Quality, G });
	}
	for (int32 I = 0; I < A.n; ++I) C.Notes.Add({ I * A.duree / A.n, I < U ? I : A.n - 1 - I, I >= U, A.duree / A.n });
	return Clips.Add(C);
}

FMsfActor& AMsfWorld::Person(int32 ClipId, const FTransform& X, double Phase)
{
	FMsfActor A;
	A.Clip = ClipId; A.Phase = Phase + (Clips[ClipId].bIdle ? Actors.Num() * 2.3 : 0); // personne ne respire en choeur
	A.C = Put(nullptr, X, 380);
	return Actors[Actors.Add(A)];
}

void AMsfWorld::BuildPeople()
{
	using namespace corps;
	const FMsfIsland& I = FMsfIsland::Get();
	auto S = [&](double T) { return I.SAtT(T); };
	auto L = [](int32 Seed, bool bW, Tenue T) { return MsfPeople::Look(Seed, bW, T); };

	// --- Volley : deux equipes mixtes
	const double Q = 1.15;
	for (int32 K = 0; K < 4; ++K)
	{
		const bool bAttack = K % 2 == 0, bW = K == 0 || K == 3;
		const corps::Look Lk = L(21 + K * 5, bW, !bW ? BAIN_H : K == 3 ? BIKINI : MAILLOT);
		const Partition P = volley(Lk, bAttack);
		FMsfClip C;
		C.Period = ECHANGE; C.First = Studio.Shots.Num();
		TMap<TPair<int32, int32>, FIntPoint> Ways; // passages deja sculptes : premier modele, nombre d'etapes
		for (size_t J = 0; J < P.notes.size(); ++J)
		{
			const int32 From = P.notes[J].second, To = P.notes[(J + 1) % P.notes.size()].second;
			const bool bBack = Ways.Contains({ To, From });
			FIntPoint& W = Ways.FindOrAdd(bBack ? TPair<int32, int32>(To, From) : TPair<int32, int32>(From, To), FIntPoint(C.Count, 0));
			if (!W.Y)
			{
				const Pose &A = P.poses[From], &B = P.poses[To];
				W.Y = etapes(A, B);
				for (int32 E = 0; E < W.Y; ++E) Studio.Shots.Add({ Lk, entre(A, B, double(E) / W.Y), entre(A, B, double(E + 1) / W.Y), Q, DEBOUT });
				C.Count += W.Y;
			}
			// La pose est tenue, puis le passage se fait d'un trait
			const double At = P.notes[J].first, End = J + 1 < P.notes.size() ? P.notes[J + 1].first : ECHANGE, Len = FMath::Min(End - At, 0.26);
			for (int32 E = 0; E < W.Y; ++E) C.Notes.Add({ E ? End - Len + Len * E / W.Y : At, W.X + (bBack ? W.Y - 1 - E : E), bBack, Len / W.Y });
		}
		FMsfActor& A = Person(Clips.Add(C), Court, K >= 2 ? 2.6 : 0);
		A.Role = K;
	}
	Ball = Put(Model([](FMsfMesh& M)
	{
		M.Paint(Creme, 0.5f); M.Blob(FVector::ZeroVector, FVector(10.6), 3, 0, 0, false);
		for (FMsfMesh::FVert& W : M.V) { const float A = FMath::Atan2(W.P.Y, W.P.X); const int32 B = FMath::FloorToInt32((A + PI) / (2 * PI) * 6) % 3; const FLinearColor C = B == 0 ? Moutarde : B == 1 ? Petrole : Creme; W.C = FLinearColor(C.R, C.G, C.B, 0.5f); }
	}), Court, 300);

	// --- Clips partages de la plage, du marche et du bord de route
	const int32 Sun1 = Clip(L(3, true, MAILLOT), ASSIS), Sun2 = Clip(L(8, true, BIKINI), ASSIS), Read1 = Clip(L(5, false, BAIN_H), ALLONGE), Read2 = Clip(L(10, true, MAILLOT), ALLONGE);
	const int32 Hip1 = Clip(L(63, true, BIKINI), HANCHE), Hip2 = Clip(L(17, false, BAIN_H), HANCHE), Surf1 = Clip(L(14, true, MAILLOT), PLANCHE), Surf2 = Clip(L(9, false, BAIN_H), PLANCHE);
	const int32 Wave1 = Clip(L(16, true, BIKINI), SALUT), Clap1 = Clip(L(19, false, BAIN_H), APPLAUDIT), Drink1 = Clip(L(69, true, BIKINI), BOIT), Drink2 = Clip(L(2, false, ETE_H), BOIT), Stand1 = Clip(L(11, false, BAIN_H), DEBOUT);
	const int32 Walk1 = Clip(L(20, true, BIKINI), MARCHE), Walk2 = Clip(L(23, false, BAIN_H), MARCHE), Walk3 = Clip(L(7, true, ETE_F), MARCHE), Walk4 = Clip(L(4, false, ETE_H), MARCHE);
	const int32 Sell1 = Clip(L(1, true, ETE_F), VENDEUR), Sell2 = Clip(L(13, false, ETE_H), VENDEUR), Shop1 = Clip(L(15, true, ETE_F), DEBOUT), Shop2 = Clip(L(24, false, ETE_H), HANCHE), Shop3 = Clip(L(27, true, ETE_F), HANCHE);
	const int32 Cheer1 = Clip(L(18, true, ETE_F), ACCLAME), Cheer2 = Clip(L(22, false, ETE_H), ACCLAME), Clap2 = Clip(L(25, true, ETE_F), APPLAUDIT), Clap3 = Clip(L(28, false, ETE_H), APPLAUDIT), Wave2 = Clip(L(29, true, ETE_F), SALUT), Board1 = Clip(L(31, true, ETE_F), PANCARTE), Board2 = Clip(L(30, false, ETE_H), PANCARTE);
	const int32 Run1 = Clip(L(33, true, COURSE_F), COURSE), Run2 = Clip(L(26, false, COURSE_H), COURSE);

	// --- Plage
	FRandomStream R(12);
	const int32 Sun3 = Clip(L(49, true, MAILLOT), ASSIS), Sun4 = Clip(L(52, false, BAIN_H), ASSIS), Read3 = Clip(L(54, true, BIKINI), ALLONGE), Stand2 = Clip(L(57, true, MAILLOT), DEBOUT);
	const int32 Sun5 = Clip(L(65, true, BIKINI), ASSIS), Sun6 = Clip(L(67, false, BAIN_H), ASSIS), Read4 = Clip(L(70, true, MAILLOT), ALLONGE), Read5 = Clip(L(73, false, BAIN_H), ALLONGE);
	const int32 Sit[6] = { Sun1, Sun4, Sun2, Sun6, Sun3, Sun5 }, Lie[5] = { Read2, Read1, Read3, Read5, Read4 }, Up[6] = { Stand2, Hip2, Wave1, Hip1, Clap1, Stand1 };
	for (int32 K = 0; K < Nests; ++K)
	{
		double T, Lat;
		if (!Nest(K, T, Lat)) continue;
		const double Sx = S(T);
		// Tournes vers la mer, sur leurs serviettes ; un voisin debout de temps en temps.
		if (K % 4 != 1 && K % 5 != 4) Person(Sit[(K * 5 / 3) % 6], Spot(Sx - 1.7, Lat + 0.4, 84, -0.01), R.FRand() * 3);
		if (K % 4 != 1 && K % 3 != 1) Person(Lie[(K * 3 / 2) % 5], Spot(Sx + 1.6, Lat + 0.4, 97, 0.01), R.FRand() * 3);
		if (K % 3 == 2) { const double A = R.FRandRange(0, 360); Person(Up[(K / 3) % 6], Spot(Sx + 4.2, Lat - 1.5, A), R.FRand()); Person(Up[(K / 3 + 1) % 6], Spot(Sx + 4.2, Lat - 1.5, A + 180, 0), R.FRand()).C->AddLocalOffset(FVector(-115, 0, 0)); }
	}
	Person(Hip1, Spot(S(1.93), 27, 60)); Person(Clap1, Spot(S(2.05) - 3, 14.4, 90)); Person(Hip2, Spot(S(2.05) + 1.5, 14.1, 90)); Person(Stand2, Spot(S(2.05) + 2.6, 14.3, 70)); Person(Wave1, Spot(S(2.05) + 5, 14.4, -90));
	Person(Surf1, Spot(S(1.66) + 6, 26, 82)); Person(Surf2, Spot(S(1.66) + 8.2, 24.6, 86)); Person(Stand1, Spot(S(1.60) - 1.6, 20, -80));
	Person(Drink1, Spot(S(1.52) + 1.0, 14.9, 100)); Person(Drink2, Spot(S(1.52) - 1.4, 14.7, 75)); Person(Sell2, Spot(S(1.52), 18.2, -90));
	Person(Hip1, Spot(S(2.38), 69, 30, -0.02)); Person(Wave1, Spot(S(2.40), 71, -90, -0.02), 0.4); Person(Stand1, Spot(S(1.75), 70, 20)); Person(Clap1, Spot(S(1.78), 68.6, 200), 0.2);
	Person(Walk1, FTransform::Identity).Speed = 1.25; { FMsfActor& A = Actors.Last(); A.S0 = S(1.5); A.S1 = S(3.0); A.S = S(1.9); A.Lat = 60; }
	Person(Walk2, FTransform::Identity).Speed = 1.25; { FMsfActor& A = Actors.Last(); A.S0 = S(1.5); A.S1 = S(3.0); A.S = S(1.9) - 0.7; A.Lat = 61.1; A.Phase = 0.5; }
	// Jeu de raquettes au bord de l'eau
	Person(Clip(L(34, true, BIKINI), RAQUETTE), Spot(S(2.47), 56, 0)); Person(Clip(L(35, false, BAIN_H), RAQUETTE), Spot(S(2.47) + 9, 56, 180), 0.85);
	// Agres
	const FTransform Wk = Spot(S(2.72), 19, 0);
	Person(Clip(L(36, false, BAIN_H), TRACTE), FTransform(FRotator(0, 180, 0), FVector(-1, 95, 0)) * Wk); Person(Clip(L(37, true, SPORT), POMPE), FTransform(FRotator(0, 90, 0), FVector(-260, -40, 0)) * Wk);
	Person(Clip(L(38, true, COURSE_F), HANCHE), FTransform(FRotator(0, 200, 0), FVector(150, -210, 0)) * Wk);

	// --- Marche aux fruits : vendeurs derriere, clients devant
	const double M0 = S(3.42);
	const int32 Sellers[2] = { Sell1, Sell2 }, Shoppers[4] = { Shop1, Shop2, Shop3, Clap2 };
	for (int32 K = 0; K < 14; ++K)
	{
		const int32 Sd = K % 2 ? 1 : -1;
		const double Sx = M0 + (K / 2) * 13 + (K % 2) * 6.5;
		Person(Sellers[(K / 2) % 2], Spot(Sx + (K % 3 - 1) * 0.9, Sd * 10.7, Sd > 0 ? -90 : 90));
		if (K % 3 != 2) Person(Shoppers[K % 4], Spot(Sx + (K % 3 ? 0.9 : -0.8), Sd * 7.3, (Sd > 0 ? 90 : -90) + R.FRandRange(-25, 25)), R.FRand());
	}
	Person(Walk3, FTransform::Identity).Speed = 1.25; { FMsfActor& A = Actors.Last(); A.S0 = M0 - 20; A.S1 = M0 + 95; A.S = M0 + 5; A.Lat = -5.8; }
	Person(Walk4, FTransform::Identity).Speed = 1.25; { FMsfActor& A = Actors.Last(); A.S0 = M0 - 25; A.S1 = M0 + 90; A.S = M0 + 60; A.Lat = 5.9; A.Phase = 0.4; }

	// --- La Box : seance sur le parvis
	const FTransform Bx = Spot(S(4.62), 30.5, -90, 0.05);
	auto InBox = [&](int32 C, double X, double Y, double Yaw, double Ph = 0) { Person(C, FTransform(FRotator(0, Yaw, 0), FVector(X, Y, 6)) * Bx, Ph); };
	InBox(Clip(L(40, false, COURSE_H), SQUAT), 1120, -330, 0); InBox(Clip(L(41, true, SPORT), SOULEVE), 1120, 40, 0, 0.6);
	InBox(Clip(L(42, true, SPORT), KETTLE), 1120, 380, 0, 0.3); InBox(Clip(L(43, false, COURSE_H), WALLBALL), 1040, 720, 180);
	InBox(Clip(L(44, true, SPORT), SQUAT), 1120, -700, 0, 1.4); InBox(Clip(L(45, false, COURSE_H), TRAINEAU), 1250, 980, -90);
	InBox(Clip(L(46, true, SPORT), HANCHE), 1290, -140, 195); InBox(Clip(L(47, false, COURSE_H), APPLAUDIT), 1300, 210, 170); InBox(Clip(L(48, true, SPORT), WALLBALL), 1040, 860, 180, 1.1);
	Person(Clap3, Spot(S(4.62) - 9, 6.6, -90)); Person(Cheer1, Spot(S(4.62) - 7.6, 6.9, -95), 0.2); Person(Board2, Spot(S(4.62) + 8, 6.8, -90));

	// --- Bord de route : depart, champs, lacets, col, baie
	auto Fan = [&](double Sx, double Sd, int32 K)
	{
		static const double Dx[5] = { 0, 1.15, -1.25, 2.35, -2.5 }, Dy[5] = { 0, 0.35, 0.2, -0.05, 0.5 };
		const int32 C[7] = { Cheer1, Clap3, Board1, Wave2, Cheer2, Clap2, Board2 };
		for (int32 J = 0; J < 5; ++J) Person(C[(K + J) % 7], Spot(Sx + Dx[J], Sd * (6.3 + Dy[J]), Sd > 0 ? -90 : 90), J * 0.17);
	};
	Fan(S(1.0) + 5, 1, 0); Fan(S(1.0) + 9, -1, 2);
	Person(Sell1, Spot(S(5.9), 11.1, -90)); Person(Shop2, Spot(S(5.9) + 0.6, 7.6, 80)); Person(Drink2, Spot(S(5.6), -16, 90)); Person(Walk4, Spot(S(6.1), 17, 20)).Speed = 0;
	int32 Fans = 1;
	double Last = 0;
	for (double Sx = S(6.8); Sx < S(8.9); Sx += 8)
	{
		// Au plus fort de chaque lacet, a l'exterieur du virage
		const double K0 = FMath::Abs(I.Curve(Sx));
		if (K0 < 0.014 || K0 < FMath::Abs(I.Curve(Sx - 8)) || K0 < FMath::Abs(I.Curve(Sx + 8)) || Sx - Last < 90) continue;
		Fan(Sx, I.Curve(Sx) > 0 ? -1 : 1, Fans++);
		Clear(Sx, I.Curve(Sx) > 0 ? -7 : 7, 7);
		Last = Sx;
	}
	Fan(S(9.05) + 5, 1, 3); Fan(S(9.05) + 9, -1, 5); Fan(S(13.5), 1, 4);

	// --- Coureurs, le long de la route
	Person(Run1, FTransform::Identity).Speed = 3.3; { FMsfActor& A = Actors.Last(); A.S = S(1.12); A.Lat = -4.6; }
	Person(Run2, FTransform::Identity).Speed = 3.3; { FMsfActor& A = Actors.Last(); A.S = S(1.12) - 1.6; A.Lat = -5.5; A.Phase = 0.31; }
	Person(Run1, FTransform::Identity).Speed = 3.1; { FMsfActor& A = Actors.Last(); A.S = S(11.6); A.Lat = -4.9; }

	// --- Deux cyclistes de rencontre
	for (int32 K = 0; K < 2; ++K)
	{
		const corps::Look Lk = L(K ? 53 : 50, K == 0, VELO);
		FMsfPeer P;
		FMsfClip C;
		C.First = Studio.Shots.Num(); C.Count = MsfExport::On() ? PeerPoses / 2 : PeerPoses;
		for (int32 J = 0; J < C.Count; ++J) { const double T = double(J) / C.Count; const double T1 = double((J + 1) % C.Count) / C.Count; Studio.Shots.Add({ Lk, pedalage(Lk, T), pedalage(Lk, T1), 1.15, DEBOUT, T, T1 }); }
		P.Clip = Clips.Add(C);
		P.Root = NewObject<USceneComponent>(this); P.Root->SetupAttachment(RootComponent); P.Root->RegisterComponent();
		P.Body = Put(nullptr, FTransform::Identity, 600, true, P.Root);
		Put(Model([&](FMsfMesh& M) { MsfPeople::Bike(M, Lk); }), FTransform::Identity, 600, true, P.Root);
		UStaticMesh* Wh = Model([](FMsfMesh& M) { MsfPeople::Wheel(M); });
		P.Wheel[0] = Put(Wh, FTransform(MsfPeople::RearAxle), 300, true, P.Root); P.Wheel[1] = Put(Wh, FTransform(MsfPeople::FrontAxle), 300, true, P.Root);
		P.S = S(0.9) + 16 + K * 26; P.Watts = K ? 196 : 172; P.Lat = K ? 1.0 : 2.1; P.Crank = K * 0.37;
		Peers.Add(P);
	}

	// Controle : autant de une-piece que de deux-pieces sur la plage
	Bathers[0] = Bathers[1] = 0;
	for (const FMsfActor& A : Actors) { const Tenue T = Studio.Shots[Clips[A.Clip].First].L.tenue; if (T == MAILLOT) ++Bathers[0]; else if (T == BIKINI) ++Bathers[1]; }

	Studio.Name = TEXT("habitants");
	Studio.FarScreen = 0.085f;
}

/** Une fois les corps sculptes, chacun prend sa place. */
void AMsfWorld::DressPeople()
{
	for (FMsfClip& C : Clips) for (int32 K = 0; K < C.Count; ++K) C.Meshes.Add(Bodies[C.First + K]);
	for (FMsfActor& A : Actors) { float Part; A.Shown = Clips[A.Clip].At(A.Phase, Part); A.C->SetStaticMesh(Clips[A.Clip].Meshes[A.Shown]); }
	for (FMsfPeer& P : Peers) P.Body->SetStaticMesh(Clips[P.Clip].Meshes[0]);
}

void AMsfWorld::BuildPlants()
{
	const FMsfIsland& I = FMsfIsland::Get();
	struct FSpecies { TArray<UHierarchicalInstancedStaticMeshComponent*> H; TArray<TArray<FTransform>> X; double Radius; };
	TArray<FSpecies> Sp;
	auto Add = [&](int32 Variants, double Radius, double Cull, float Screen, bool bShadow, TFunctionRef<void(FMsfMesh&, int32, bool)> Fn)
	{
		FSpecies S;
		S.Radius = Radius;
		TArray<FMsfMesh> N, F;
		N.SetNum(Variants); F.SetNum(Variants);
		ParallelFor(Variants, [&](int32 K) { Fn(N[K], K, false); if (Screen > 0) Fn(F[K], K, true); });
		for (int32 K = 0; K < Variants; ++K)
		{
			UStaticMesh* M = N[K].Build(this, Mat(TEXT("M_Vegetal")), Screen > 0 ? &F[K] : nullptr, Screen, N[K].F.Num() ? Mat(TEXT("M_Feuilles")) : nullptr);
			Meshes.Add(M);
			auto* C = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			C->SetStaticMesh(M);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(bShadow);
			C->SetCullDistances(Cull * 80, Cull * 100);
			C->SetWorldPositionOffsetDisableDistance(9000);
			C->SetupAttachment(RootComponent);
			C->RegisterComponent();
			S.H.Add(C);
			if (MsfExport::On())
			{
				const FString Far = Screen > 0 ? MsfExport::Shape(F[K]) : FString(TEXT("null"));
				MsfExport::Card(TEXT("plantes"), FString::Printf(TEXT("{\"espece\":%d,\"variante\":%d,\"rayon\":%s,\"loin\":%s,\"ecran\":%s,\"ombre\":%d,\"proche\":%s,\"lointain\":%s}"),
					Sp.Num(), K, *MsfExport::Num(Radius), *MsfExport::Num(Cull), *MsfExport::Num(Screen), int32(bShadow), *MsfExport::Shape(N[K]), *Far));
			}
			if (K == 0) UE_LOG(LogTemp, Display, TEXT("MSF plante %d : %d triangles, au loin %d"), Sp.Num(), (N[K].T.Num() + N[K].F.Num()) / 3, (F[K].T.Num() + F[K].F.Num()) / 3);
		}
		S.X.SetNum(Variants);
		return Sp.Add(S);
	};
	const int32 Palm = Add(6, 2.2, 1600, 0.16f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Palm(M, K * 7 + 1, 640 + K * 95, F); });
	const int32 Fern = Add(3, 2.0, 700, 0.14f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Fern(M, K + 1, F); });
	const int32 Banana = Add(3, 1.6, 700, 0.12f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Banana(M, K + 1, F); });
	const int32 Pine = Add(2, 0.4, 190, 0.05f, false, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Pineapple(M, K + 1, F); });
	const int32 Mango = Add(6, 4.2, 1500, 0.20f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::FruitTree(M, K + 1, K < 3 ? 0 : K < 5 ? 1 : 2, F); });
	const int32 Papaya = Add(2, 1.5, 700, 0.12f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Papaya(M, K + 1, F); });
	const int32 Flam = Add(3, 5.0, 1500, 0.22f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Flamboyant(M, K + 1, F); });
	const int32 Rave = Add(2, 2.4, 1000, 0.16f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Ravenala(M, K + 1, F); });
	const int32 Jungle = Add(4, 3.6, 3000, 0.16f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Jungle(M, K + 1, F); });
	const int32 Bush = Add(4, 1.0, 260, 0.07f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Bush(M, K, F); });
	const int32 Cane = Add(2, 0.9, 420, 0.09f, false, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Cane(M, K + 1, F); });
	const int32 Agave = Add(2, 1.0, 260, 0, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Agave(M, K); });
	const int32 Tuft = Add(4, 0.3, 80, 0, false, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Grass(M, K + 1); });
	const int32 Rock = Add(3, 1.4, 900, 0.10f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Boulder(M, K + 1, false, F); });
	const int32 Granite = Add(2, 2.2, 900, 0.12f, true, [](FMsfMesh& M, int32 K, bool F) { MsfModel::Boulder(M, K + 1, true, F); });

	// Grille d'occupation : deux grands arbres ne poussent pas l'un dans l'autre.
	constexpr double Gc = 1.0;
	const int32 Gn = FMath::CeilToInt32(2 * Msf::Half / Gc);
	TBitArray<> Used(false, Gn * Gn);
	FRandomStream R(451);
	auto Busy = [&](double X, double Y) { return Used[FMath::Clamp(int32((Y + Msf::Half) / Gc), 0, Gn - 1) * Gn + FMath::Clamp(int32((X + Msf::Half) / Gc), 0, Gn - 1)]; };
	auto Free = [&](double X, double Y, double Rad)
	{
		if (Busy(X, Y)) return false;
		for (int32 K = 0; K < 6; ++K) if (Busy(X + Rad * 0.8 * FMath::Cos(K * 1.047), Y + Rad * 0.8 * FMath::Sin(K * 1.047))) return false;
		for (const FDisc& C : Clears) if (FMath::Square(X - C.P.X) + FMath::Square(Y - C.P.Y) < FMath::Square(C.R + Rad * 0.6)) return false;
		return true;
	};
	int32 Count = 0;
	auto Grow = [&](int32 Id, double X, double Y, double Scale, double Sink = 0.12, int32 Var = -1, double Yaw = -1)
	{
		FSpecies& S = Sp[Id];
		const double Rad = S.Radius * Scale;
		if (!Free(X, Y, Rad)) return false;
		const int32 Rc = FMath::FloorToInt32(Rad * 0.75 / Gc), Cx = int32((X + Msf::Half) / Gc), Cy = int32((Y + Msf::Half) / Gc);
		for (int32 J = -Rc; J <= Rc; ++J) for (int32 K = -Rc; K <= Rc; ++K) { const int32 A = Cx + K, B = Cy + J; if (A >= 0 && B >= 0 && A < Gn && B < Gn) Used[B * Gn + A] = true; }
		const int32 V = Var >= 0 ? Var % S.H.Num() : R.RandRange(0, S.H.Num() - 1);
		S.X[V].Add(FTransform(FRotator(0, Yaw >= 0 ? Yaw : R.FRandRange(0, 360), 0), FVector(X, Y, I.Surface(X, Y) - Sink) * 100, FVector(Scale)));
		++Count;
		return true;
	};
	auto Side = [&](double Sx, double Lat) { const FVector P = I.At(Sx) + I.Right(Sx) * Lat; return FVector2D(P.X, P.Y); };

	// --- 1. Plantations en ligne : cocotiers, flamboyants, ananas
	for (double T = 14.45; T < 16.2; T += 0.001)
	{
		const double Sx = I.SAtT(T);
		static double Next = -1;
		if (T < 14.4501) Next = -1;
		const double Run = T >= 15 ? Sx + I.Length() : Sx;
		if (Run < Next) continue;
		Next = Run + 12.5;
		for (int32 Sd = -1; Sd <= 1; Sd += 2) { const FVector2D P = Side(Sx + (Sd > 0 ? 6 : 0), Sd * 8.6); Grow(Palm, P.X, P.Y, R.FRandRange(0.92f, 1.15f), 0.2); }
	}
	for (double Sx = I.SAtT(12.75), E = I.SAtT(14.3); Sx < E; Sx += 17)
		for (int32 Sd = -1; Sd <= 1; Sd += 2) { const FVector2D P = Side(Sx + (Sd > 0 ? 8 : 0), Sd * R.FRandRange(9.5f, 12.f)); Grow(Flam, P.X, P.Y, R.FRandRange(0.85f, 1.2f), 0.2); }
	for (double Sx = I.SAtT(5.25), E = I.SAtT(6.55); Sx < E; Sx += 1.35)
		for (int32 Sd = -1; Sd <= 1; Sd += 2)
			for (double Lat = 7.4; Lat < 36; Lat += 2.1)
			{
				if (FMath::Fmod(Lat - 7.4, 12.6) > 10.4) continue; // allees
				const FVector2D P = Side(Sx, Sd * Lat);
				int32 Q;
				if (I.RoadDist(P.X, P.Y, Q) < Lat - 2.5) continue;
				Grow(Pine, P.X, P.Y, R.FRandRange(0.9f, 1.15f), 0.03);
			}

	// --- 2. Bord de route : herbes, hibiscus, agaves
	for (double Sx = 0; Sx < I.Length(); Sx += 0.85)
	{
		const double T = I.TAt(Sx), High = I.At(Sx).Z;
		for (int32 Sd = -1; Sd <= 1; Sd += 2)
		{
			const bool bSand = T > 1.2 && T < 3.6 && Sd > 0, bMarket = T > 3.35 && T < 4.3, bBox = T > 4.45 && T < 4.8;
			const double Lat = Sd * (5.0 + 8.5 * FMath::Square(R.FRand()));
			const FVector2D P = Side(Sx + R.FRand(), Lat);
			float Flow;
			if (LavaAt(P.X, P.Y, Flow) > 0.45f) continue;
			// Herbe verte en bas, seche sur les hauteurs et en lisiere du sable
			for (int32 K = 0; K < 3; ++K)
			{
				if (bMarket || bBox || (bSand && R.FRand() > 0.10f)) continue;
				const FVector2D O = Side(Sx + R.FRand() * 0.85, Sd * (4.7 + 10.5 * FMath::Pow(R.FRand(), 1.7f)));
				if (Busy(O.X, O.Y) || Noise(O.X, O.Y, 5) < -0.42) continue;
				const bool bDry = bSand || R.FRand() < Smooth(95, 190, High) + 0.10;
				Sp[Tuft].X[bDry ? 3 : R.RandRange(0, 2)].Add(FTransform(FRotator(0, R.FRandRange(0, 360), 0), FVector(O.X, O.Y, I.Surface(O.X, O.Y) - 0.03) * 100, FVector(R.FRandRange(0.7f, 1.35f)))); ++Count;
			}
			if (!bMarket && !bBox && R.FRand() < (bSand ? 0.012f : 0.05f)) { const FVector2D O = Side(Sx, Sd * R.FRandRange(6.6f, 9.5f)); Grow(T > 7 && T < 10 ? Agave : Bush, O.X, O.Y, R.FRandRange(0.7f, 1.2f), 0.05); }
		}
	}

	// --- 3. Le reste de l'ile
	for (int32 K = 0; K < 210000; ++K)
	{
		const double X = R.FRandRange(-1330, 1330), Y = R.FRandRange(-1330, 1330), Sh = I.Shore(X, Y);
		if (Sh < -7) continue;
		const double B = I.Beach(X, Y), P = R.FRand();
		int32 Q;
		const double D = I.RoadDist(X, Y, Q);
		if (D < 7.5) continue;
		const double T = D < 190 ? I.TAt(Q * I.Step()) : -1;
		if (Sh < 6) { if (B < 0.4 && P < 0.35) Grow(P < 0.12 ? Granite : Rock, X, Y, R.FRandRange(0.8f, 2.6f), 0.5); continue; }
		const FVector Rt = FVector::CrossProduct(FVector::UpVector, I.Pt(Q + 1) - I.Pt(Q - 1));
		const bool bRight = (FVector(X, Y, 0) - I.Pt(Q)).X * Rt.X + (FVector(X, Y, 0) - I.Pt(Q)).Y * Rt.Y > 0;
		if (T > 1.1 && T < 3.75 && bRight) { if (D > 8 && D < 22 && P < 0.20) Grow(Palm, X, Y, R.FRandRange(0.8f, 1.15f), 0.2); else if (D < 12 && P < 0.5) Grow(Bush, X, Y, R.FRandRange(0.8f, 1.2f), 0.05, 1); continue; }
		float Flow;
		const float Lava = LavaAt(X, Y, Flow);
		if (Lava > 0.3f) { if (P < 0.10) Grow(Rock, X, Y, R.FRandRange(0.5f, 1.9f), 0.4); continue; }
		const double Z = I.Ground(X, Y), Slope = FMath::Max(FMath::Abs(I.Ground(X + 5, Y) - Z), FMath::Abs(I.Ground(X, Y + 5) - Z)) / 5;
		if (Slope > 1.5) continue;
		const double Wood = Noise(X, Y, 95);
		if (T > 5.0 && T < 6.75 && D < 125)
		{
			if (D < 38) continue;
			if (Noise(X, Y, 160) > 0) { if (P < 0.55) Grow(Banana, X, Y, R.FRandRange(0.8f, 1.2f)); }
			else if (P < 0.75) Grow(Cane, X, Y, R.FRandRange(0.9f, 1.2f), 0.05);
			continue;
		}
		if (T > 11.2 && T < 12.85 && D < 120) { if (P < 0.62) Grow(Fern, X, Y, R.FRandRange(0.75f, 1.35f)); else if (P < 0.70) Grow(Rave, X, Y, R.FRandRange(0.8f, 1.2f)); else if (P < 0.78 && D > 18) Grow(Jungle, X, Y, R.FRandRange(0.7f, 1.2f)); continue; }
		if (T > 12.65 && T < 14.4 && D < 70) { if (P < 0.10 && D > 13) Grow(Flam, X, Y, R.FRandRange(0.8f, 1.2f)); else if (P < 0.24) Grow(Palm, X, Y, R.FRandRange(0.8f, 1.2f), 0.2); else if (P < 0.40) Grow(Bush, X, Y, R.FRandRange(0.8f, 1.4f), 0.05); continue; }
		if ((T > 14.2 || (T >= 0 && T < 1.25)) && D < 130) { if (P < 0.34) Grow(Palm, X, Y, R.FRandRange(0.8f, 1.2f), 0.2); else if (P < 0.42) Grow(Bush, X, Y, R.FRandRange(0.8f, 1.4f), 0.05); else if (P < 0.45) Grow(Agave, X, Y, R.FRandRange(0.8f, 1.3f), 0.05); continue; }
		if (T > 1.1 && T < 5.05 && D < 120)
		{
			if (P < 0.13 && D > 12) Grow(Mango, X, Y, R.FRandRange(0.8f, 1.2f)); else if (P < 0.19) Grow(Papaya, X, Y, R.FRandRange(0.8f, 1.2f)); else if (P < 0.36) Grow(Banana, X, Y, R.FRandRange(0.8f, 1.2f));
			else if (P < 0.46) Grow(Palm, X, Y, R.FRandRange(0.8f, 1.2f), 0.2); else if (P < 0.56) Grow(Bush, X, Y, R.FRandRange(0.8f, 1.4f), 0.05); else if (P < 0.59 && D > 25) Grow(Rave, X, Y, R.FRandRange(0.8f, 1.1f));
			continue;
		}
		const double Line = 128 + 45 * Noise(X, Y, 210);
		if (Z < Line && Wood > -0.32) { if (P < 0.50 && D > 12) Grow(Jungle, X, Y, R.FRandRange(0.7f, 1.45f), 0.3); else if (P < 0.56) Grow(Palm, X, Y, R.FRandRange(0.8f, 1.2f), 0.2); else if (P < 0.60) Grow(Rave, X, Y, R.FRandRange(0.8f, 1.2f)); else if (P < 0.66) Grow(Fern, X, Y, R.FRandRange(0.8f, 1.2f)); }
		else if (Z < Line + 90) { if (P < 0.12) Grow(Bush, X, Y, R.FRandRange(0.8f, 1.6f), 0.05, 3); else if (P < 0.20) Grow(Agave, X, Y, R.FRandRange(0.8f, 1.6f), 0.05); else if (P < 0.23) Grow(Rock, X, Y, R.FRandRange(0.5f, 1.5f), 0.4); }
		else if (P < 0.04) Grow(Rock, X, Y, R.FRandRange(0.6f, 1.9f), 0.4);
	}
	for (int32 K = 0; K < Sp.Num(); ++K)
	{
		int32 N = 0;
		for (int32 V = 0; V < Sp[K].H.Num(); ++V)
		{
			N += Sp[K].X[V].Num();
			Sp[K].H[V]->AddInstances(Sp[K].X[V], false);
			if (!MsfExport::On()) continue;
			TArray<double> L; // place, tour, taille
			for (const FTransform& X : Sp[K].X[V]) { const FVector P = X.GetLocation(); L.Append({ P.X, P.Y, P.Z, X.Rotator().Yaw, X.GetScale3D().X }); }
			MsfExport::Card(TEXT("exemplaires"), MsfExport::Lay(L));
		}
		UE_LOG(LogTemp, Display, TEXT("MSF plante %d : %d exemplaires"), K, N);
	}
	UE_LOG(LogTemp, Display, TEXT("MSF %d plantes"), Count);
}

void AMsfWorld::BeginPlay()
{
	Super::BeginPlay();
	const FMsfIsland& I = FMsfIsland::Get();
	const FVector V = FMsfIsland::Volcano(), P = I.At(I.SAtT(9.25));
	LavaYaw = FMath::Atan2(P.Y - V.Y, P.X - V.X);
	LavaR = FVector::Dist2D(P, V);
}

static constexpr int32 Stages = 5;

bool AMsfWorld::Load()
{
	const double T0 = FPlatformTime::Seconds();
	switch (Stage)
	{
	case 0: BuildTerrain(); BuildRoad(); BuildSea(); BuildSky(); break;
	case 1: BuildScenery(); break;
	case 2: BuildPeople(); BuildPlants(); break;
	case 3: if (!Studio.Step(this, Mat(TEXT("M_Corps")), Bodies)) return false; break;
	case 4: DressPeople(); if (MsfExport::On()) Export(); break;
	default: return true;
	}
	UE_LOG(LogTemp, Display, TEXT("MSF etape %d : %.2f s"), Stage, FPlatformTime::Seconds() - T0);
	return ++Stage >= Stages;
}

double AMsfWorld::Progress() const { return Stage < 3 ? Stage * 0.08 : Stage == 3 ? 0.24 + 0.74 * Studio.Progress() : 1; }
const TCHAR* AMsfWorld::Doing() const
{
	static const TCHAR* Say[4] = { TEXT("L'île sort de la mer"), TEXT("Le marché s'installe"), TEXT("On plante les cocotiers"), TEXT("Les habitants arrivent sur la plage") };
	return Say[FMath::Min(Stage, 3)];
}

/** La lumiere du ciel, prise sur le ciel lui-meme. A faire derriere l'affiche. */
void AMsfWorld::Sky() { FindComponentByClass<USkyLightComponent>()->RecaptureSky(); }

void AMsfWorld::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Stage < Stages) return;
	const FMsfIsland& I = FMsfIsland::Get();
	Time += Dt;
#if WITH_EDITOR
	// Dans l'editeur les matieres se preparent en route : on reprend la lumiere du ciel de temps en temps. Pas dans le jeu : la capture arrete tout 0,2 s.
	if (Time > NextSky) { Sky(); NextSky = Time * 2 + 1; }
#endif
	Dome->SetWorldLocation(FVector(Eye.X, Eye.Y, 0));
	for (FFloat& S : Smoke)
	{
		const double A = FMath::Frac(S.Phase + Time * 0.006), K = (0.40 + 1.7 * A) * FMath::Min(1.0, A * 9);
		S.C->SetWorldTransform(FTransform(FRotator(0, S.Yaw + Time * 3, 0), S.P + FVector(52000 * A * A, 20000 * A * A, 34000 * A), FVector(K * FMath::Min(1.0, (1 - A) * 3.5))));
	}
	for (FFloat& B : Boats)
	{
		// Aller-retour tranquille le long de la cote
		const double A = Time * B.Speed / 9000 + B.Phase, U = FMath::Sin(A), Yaw = B.Yaw + (FMath::Cos(A) > 0 ? 0 : 180);
		B.C->SetWorldLocationAndRotation(B.P + FRotator(0, B.Yaw, 0).Vector() * U * 9000 + FVector(0, 0, 12 * FMath::Sin(Time * 1.1 + B.Phase)), FRotator(2.2 * FMath::Sin(Time * 0.9 + B.Phase), Yaw, 7 + 3 * FMath::Sin(Time * 0.7 + B.Phase)));
	}
	for (FFloat& B : Birds)
	{
		const double A = Time * 0.22 * B.Speed + B.Phase, Rr = 1900 + 900 * FMath::Sin(B.Phase * 3);
		B.C->SetWorldLocationAndRotation(B.P + FVector(FMath::Cos(A) * Rr, FMath::Sin(A) * Rr * 1.5, 260 * FMath::Sin(A * 1.7 + B.Phase)), FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(FMath::Cos(A) * 1.5, -FMath::Sin(A))), -24));
	}
	for (FMsfActor& A : Actors)
	{
		const FMsfClip& C = Clips[A.Clip];
		if (A.Speed != 0)
		{
			A.S += A.Speed * Dt;
			if (A.S1 > A.S0 && ((A.Speed > 0 && A.S > A.S1) || (A.Speed < 0 && A.S < A.S0))) A.Speed = -A.Speed;
			A.C->SetWorldTransform(Spot(A.S, A.Lat, A.Speed > 0 ? 0 : 180, 0));
		}
		const double T = Time + A.Phase;
		if (A.Role >= 0)
		{
			// Volley : l'attaquant recule pour la reception puis monte au filet.
			const double U = FMath::Fmod(T, corps::ECHANGE);
			FVector P(-150, 135, 0);
			if (A.Role % 2 == 0) { const double K = Smooth(0.35, 1.62, U) * (1 - Smooth(2.5, 4.7, U)); P = FVector(FMath::Lerp(-560.0, -175.0, K), FMath::Lerp(-120.0, -50.0, K), 0); }
			else { const double K = U < 0.7 ? 0.6 * (1 - Smooth(0, 0.7, U)) : Smooth(2.5, 3.9, U) * (1 - 0.4 * Smooth(4.9, 5.2, U)); P = FVector(FMath::Lerp(-170.0, -62.0, K), FMath::Lerp(135.0, 40.0, K), 0); }
			A.C->SetWorldTransform(FTransform(P) * (A.Role >= 2 ? FTransform(FRotator(0, 180, 0)) : FTransform::Identity) * Court);
		}
		const double D = FVector::DistSquared(A.C->GetComponentLocation(), Eye);
		if (C.Meshes.IsEmpty() || D > FMath::Square(24000.0)) continue;
		float Part;
		const int32 Id = C.At(T, Part);
		if (Id != A.Shown) { A.Shown = Id; A.C->SetStaticMesh(C.Meshes[Id]); }
		if (D < FMath::Square(12000.0)) A.C->SetCustomPrimitiveDataFloat(0, Part);
	}
	{
		// Le ballon, d'une main a l'autre
		struct FHit { double T; FVector P; };
		static const FHit H[7] = { {0, FVector(-498, -120, 78)}, {1.05, FVector(-140, 130, 212)}, {2.05, FVector(-128, -36, 268)}, {2.6, FVector(498, 120, 78)}, {3.65, FVector(140, -130, 212)}, {4.65, FVector(128, 36, 268)}, {5.2, FVector(-498, -120, 78)} };
		const double U = FMath::Fmod(Time, corps::ECHANGE);
		int32 K = 0;
		while (K < 5 && U > H[K + 1].T) ++K;
		const double Tt = H[K + 1].T - H[K].T, S = U - H[K].T;
		FVector P = FMath::Lerp(H[K].P, H[K + 1].P, S / Tt);
		P.Z += 0.5 * 981 * S * (Tt - S);
		Ball->SetWorldTransform(FTransform(FRotator(Time * 400, Time * 170, 0), P) * Court);
	}
	if (bFrozen) return;
	for (FMsfPeer& P : Peers)
	{
		const double G = I.Grade(P.S), Kv = I.Curve(P.S);
		const FMsfPhysics F;
		P.V = F.Step(P.V, P.Watts, G, Dt);
		P.V = FMath::Min(P.V, FMsfPhysics::CornerLimit(I.Curve(P.S + P.V * 0.8)) + 0.5);
		P.S += P.V * Dt;
		P.Crank = FMath::Frac(P.Crank + FMsfPhysics::CadenceFor(P.Watts, G) / 60 * Dt);
		P.Angle = FMath::Fmod(P.Angle + P.V / MsfPeople::WheelRadius * Dt, UE_DOUBLE_TWO_PI);
		P.Lean = FMath::FInterpTo(P.Lean, FMath::Atan(P.V * P.V * Kv / 9.81), Dt, 3);
		const FVector D = I.Dir(P.S);
		FRotator Rt = D.Rotation();
		Rt.Roll = FMath::RadiansToDegrees(P.Lean);
		P.Root->SetWorldLocationAndRotation((I.At(P.S) + I.Right(P.S) * P.Lat + FVector(0, 0, FMsfIsland::VergeZ(P.Lat) + 0.005)) * 100, Rt);
		for (UStaticMeshComponent* W : P.Wheel) W->SetRelativeRotation(FQuat(FVector::RightVector, P.Angle));
		const int32 Turn = Clips[P.Clip].Count, Id = FMath::FloorToInt32(P.Crank * Turn) % Turn;
		if (FVector::DistSquared(P.Root->GetComponentLocation(), Eye) > FMath::Square(30000.0)) continue;
		P.Body->SetStaticMesh(Clips[P.Clip].Meshes[Id]);
		P.Body->SetCustomPrimitiveDataFloat(0, float(FMath::Frac(P.Crank * Turn)));
	}
}
