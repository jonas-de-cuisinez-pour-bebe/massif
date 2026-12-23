#include "MsfGame.h"
#include "MsfIsland.h"
#include "MsfMesh.h"
#include "MsfRider.h"
#include "MsfWorld.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"

AMsfGameMode::AMsfGameMode()
{
	DefaultPawnClass = AMsfRider::StaticClass();
	HUDClass = AMsfHud::StaticClass();
}

static FLinearColor Fade(FLinearColor C, float A) { C.A *= A; return C; }
static FString Comma(double V, int32 D = 1) { return FString::Printf(TEXT("%.*f"), D, V).Replace(TEXT("."), TEXT(",")); }

void AMsfHud::Poly(TConstArrayView<FVector2D> P, const FLinearColor& C)
{
	TArray<FCanvasUVTri> T;
	for (int32 I = 1; I + 1 < P.Num(); ++I)
	{
		FCanvasUVTri A;
		const FVector2D Up(0, Lift);
		A.V0_Pos = P[0] - Up; A.V1_Pos = P[I] - Up; A.V2_Pos = P[I + 1] - Up;
		A.V0_Color = A.V1_Color = A.V2_Color = C;
		T.Add(A);
	}
	FCanvasTriangleItem It(T, GWhiteTexture);
	It.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(It);
}

void AMsfHud::Round(double X, double Y, double W, double H, double R, const FLinearColor& C)
{
	TArray<FVector2D> P;
	const FVector2D O[4] = { {X + W - R, Y + H - R}, {X + R, Y + H - R}, {X + R, Y + R}, {X + W - R, Y + R} };
	for (int32 K = 0; K < 4; ++K)
		for (int32 I = 0; I <= 8; ++I) { const double A = (K + I / 8.0) * UE_DOUBLE_HALF_PI; P.Add(O[K] + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R); }
	Poly(P, C);
}

void AMsfHud::Disc(const FVector2D& O, double R, const FLinearColor& C, int32 N)
{
	TArray<FVector2D> P;
	for (int32 I = 0; I < N; ++I) P.Add(O + FVector2D(FMath::Cos(I * UE_DOUBLE_TWO_PI / N), FMath::Sin(I * UE_DOUBLE_TWO_PI / N)) * R);
	Poly(P, C);
}

void AMsfHud::Path(TConstArrayView<FVector2D> P, double Thick, const FLinearColor& C, bool bClosed)
{
	const int32 N = P.Num();
	TArray<FCanvasUVTri> T;
	auto Off = [&](int32 I)
	{
		const FVector2D A = P[bClosed ? (I + N - 1) % N : FMath::Max(I - 1, 0)], B = P[bClosed ? (I + 1) % N : FMath::Min(I + 1, N - 1)];
		const FVector2D D = (B - A).GetSafeNormal();
		return FVector2D(-D.Y, D.X) * Thick * 0.5;
	};
	for (int32 I = 0; I + (bClosed ? 0 : 1) < N; ++I)
	{
		const int32 J = (I + 1) % N;
		const FVector2D A = Off(I), B = Off(J);
		FCanvasUVTri Q;
		Q.V0_Color = Q.V1_Color = Q.V2_Color = C;
		const FVector2D Up(0, Lift);
		Q.V0_Pos = P[I] - A - Up; Q.V1_Pos = P[I] + A - Up; Q.V2_Pos = P[J] + B - Up; T.Add(Q);
		Q.V0_Pos = P[I] - A - Up; Q.V1_Pos = P[J] + B - Up; Q.V2_Pos = P[J] - B - Up; T.Add(Q);
	}
	FCanvasTriangleItem It(T, GWhiteTexture);
	It.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(It);
}

void AMsfHud::Stripes(double X, double Y, double W, double H, float Alpha)
{
	const FLinearColor C[4] = { MsfCol::Orange, MsfCol::Moutarde, MsfCol::Avocat, MsfCol::Petrole };
	for (int32 I = 0; I < 4; ++I) { const double Y0 = Y + H * I / 4, Y1 = Y + H * (I + 1) / 4; const FVector2D P[4] = { {X, Y0}, {X + W, Y0}, {X + W, Y1}, {X, Y1} }; Poly(P, Fade(C[I], Alpha)); }
}

/** Caprasimo, police libre (Content/Polices/OFL.txt). */
static FSlateFontInfo Face(double Size)
{
	static const TSharedPtr<const FCompositeFont> Font = MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("Polices/Caprasimo-Regular.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	return FSlateFontInfo(Font, float(Size * 0.75));
}
double AMsfHud::Wide(const FString& S, double Size) const { return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, Face(Size * U)).X; }

/** Drop : de quoi poser la ligne de base a une hauteur de lettre sous Y. */
double AMsfHud::Write(const FString& S, double X, double Y, double Size, const FLinearColor& C, double Align)
{
	constexpr double Drop = 0.073;
	const FSlateFontInfo F = Face(Size * U);
	const double W = Wide(S, Size);
	FCanvasTextItem It(FVector2D(X - W * Align, Y - Lift + Drop * Size * U), FText::FromString(S), F, C);
	if (!Carrier) Carrier = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	It.Font = Carrier;
	Canvas->DrawItem(It);
	return W;
}

void AMsfHud::Fill(double X0, double X1, int32 N, TFunctionRef<double(double)> Top, TFunctionRef<double(double)> Low, const FLinearColor& C)
{
	TArray<FCanvasUVTri> T;
	for (int32 I = 0; I < N; ++I)
	{
		const double A = FMath::Lerp(X0, X1, double(I) / N), B = FMath::Lerp(X0, X1, double(I + 1) / N);
		const FVector2D P[4] = { {A, Low(A) - Lift}, {A, Top(A) - Lift}, {B, Top(B) - Lift}, {B, Low(B) - Lift} };
		if (P[1].Y >= P[0].Y && P[2].Y >= P[3].Y) continue;
		FCanvasUVTri Q;
		Q.V0_Color = Q.V1_Color = Q.V2_Color = C;
		Q.V0_Pos = P[0]; Q.V1_Pos = P[1]; Q.V2_Pos = P[2]; T.Add(Q);
		Q.V1_Pos = P[2]; Q.V2_Pos = P[3]; T.Add(Q);
	}
	if (!T.Num()) return;
	FCanvasTriangleItem It(T, GWhiteTexture);
	It.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(It);
}

/** Cocotier en ombre chinoise. */
void AMsfHud::Palm(const FVector2D& Foot, const FVector2D& Head, double Size, const FLinearColor& C)
{
	TArray<FVector2D> L, Rr;
	const FVector2D Mid(FMath::Lerp(Foot.X, Head.X, 0.25), FMath::Lerp(Foot.Y, Head.Y, 0.6));
	for (int32 I = 0; I <= 14; ++I)
	{
		const double T = I / 14.0, W = Size * FMath::Lerp(0.050, 0.024, T) * (I % 2 ? 1 : 0.88);
		const FVector2D P = Foot * (1 - T) * (1 - T) + Mid * 2 * T * (1 - T) + Head * T * T;
		L.Add(P - FVector2D(W, 0)); Rr.Add(P + FVector2D(W, 0));
	}
	for (int32 I = 0; I < 14; ++I) { const FVector2D Q[4] = { L[I], Rr[I], Rr[I + 1], L[I + 1] }; Poly(Q, C); }
	static const double Dir[9] = { -12, 14, 40, 66, 98, 122, 148, 172, 196 };
	for (int32 K = 0; K < 9; ++K)
	{
		const double A = FMath::DegreesToRadians(Dir[K]), Len = Size * (0.86 + 0.14 * FMath::Sin(K * 2.3));
		auto At = [&](double T) { return Head + FVector2D(FMath::Cos(A) * T, -FMath::Sin(A) * T * 0.80 + 0.62 * T * T) * Len; };
		// Palme : une nervure, et des folioles qui pendent en dents de peigne
		for (int32 I = 0; I < 15; ++I)
		{
			const double T0 = I / 15.0, T1 = (I + 0.86) / 15.0, W = Len * 0.20 * FMath::Sin(PI * FMath::Min(1.0, 0.12 + T0 * 0.92));
			const FVector2D P0 = At(T0), P1 = At(T1), N = FVector2D(P1.Y - P0.Y, P0.X - P1.X).GetSafeNormal();
			for (int32 Sd = -1; Sd <= 1; Sd += 2)
			{
				const FVector2D Tip = At(T0 + 0.13) + N * (W * Sd) + FVector2D(0, W * 0.55);
				const FVector2D Q[3] = { P0, P1, Tip };
				Poly(Q, C);
			}
		}
	}
	for (int32 K = 0; K < 4; ++K) Disc(Head + FVector2D((K - 1.5) * 0.055, 0.05 + 0.02 * (K % 2)) * Size, Size * 0.042, C);
}

/** Affiche d'accueil des annees 70 : la route arc-en-ciel sert de barre de chargement. */
void AMsfHud::Poster(const AMsfRider& R)
{
	const double W = Canvas->SizeX, H = Canvas->SizeY, Cx = W / 2, Sea = H * 0.70, Now = FPlatformTime::Seconds();
	Lift = H * 1.09 * FMath::Square(1 - R.Veil);
	auto Flat = [](double Y) { return [Y](double) { return Y; }; };
	const FLinearColor Sand = MsfCol::Hex(0xF4E3BE), Rust = MsfCol::Hex(0xA93A12), Deep = MsfCol::Hex(0x15505A);
	Fill(0, W, 1, Flat(0), Flat(H * 1.09), Sand);
	{
		const FLinearColor Sun[6] = { MsfCol::Hex(0xEBC9A0), MsfCol::Terra, MsfCol::Orange, MsfCol::Hex(0xE07A1F), MsfCol::Moutarde, MsfCol::Hex(0xF6D98B) };
		for (int32 K = 0; K < 6; ++K) Disc(FVector2D(Cx, Sea - H * 0.13), H * (0.50 - K * 0.075), Sun[K], 120);
	}
	// Volcan en strates
	auto Peak = [&](double X)
	{
		const double D = FMath::Abs(X - Cx) / H, Z = 0.47 * FMath::Exp(-FMath::Pow(D / 0.27, 1.25)), Rim = 0.335 + 0.006 * FMath::Sin(X / H * 60);
		return (Z > Rim ? Rim - 0.030 * (1 - FMath::Square(D / 0.092)) : Z) * H;
	};
	for (int32 K = 0; K < 8; ++K) Disc(FVector2D(Cx + H * (0.012 + 0.030 * K + 0.004 * K * K), Sea - H * (0.325 + 0.036 * K)), H * (0.020 + 0.0065 * K), MsfCol::Creme, 32);
	const FLinearColor Band[5] = { MsfCol::Avocat, MsfCol::Moutarde, MsfCol::Terra, Rust, MsfCol::Cacao };
	for (int32 K = 0; K < 5; ++K)
		Fill(Cx - H * 0.85, Cx + H * 0.85, 150, [&](double X) { return Sea - Peak(X); }, [&](double X) { return Sea - H * (K ? 0.022 + 0.062 * K + 0.007 * FMath::Sin(X / H * 34 + K) : 0); }, Band[K]);
	// Mer en vagues
	const FLinearColor Wave[4] = { MsfCol::Turquoise, MsfCol::Petrole, MsfCol::Hex(0x1A5F68), Deep };
	for (int32 K = 0; K < 4; ++K)
		Fill(0, W, 120, [&](double X) { return Sea + H * (0.034 * K + (K ? 0.0075 * FMath::Sin(X / H * 26 + K * 1.7 + Now * 0.6) : 0)); }, Flat(H * 1.09), Wave[K]);
	// Route arc-en-ciel : ce qui est fait, ce qui reste
	const double Road = H * 0.895, Th = H * 0.040, X = FMath::Lerp(W * 0.14, W * 0.86, R.Shown);
	Stripes(0, Road, W, Th, 0.28f); Stripes(0, Road, X, Th);
	{
		// Le cycliste avance avec le chargement. Unites : metres, au-dessus de la route.
		const double M = H * 0.115, Turn = Now * 7;
		auto At = [&](double A, double B) { return FVector2D(X + A * M, Road - B * M); };
		auto Line = [&](std::initializer_list<FVector2D> P, double T, const FLinearColor& C) { TArray<FVector2D> Q(P); for (FVector2D& V : Q) V = At(V.X, V.Y); Path(Q, T * M, C, false); };
		auto Leg = [&](double A, const FLinearColor& Skin, const FLinearColor& Cloth)
		{
			const FVector2D Hip(-0.15, 1.00), Foot = FVector2D(0.02, 0.32) + FVector2D(FMath::Cos(A), -FMath::Sin(A)) * 0.17, D = Foot - Hip;
			const double L = D.Size(), K = (0.46 * 0.46 - 0.45 * 0.45 + L * L) / (2 * L), Q = FMath::Sqrt(FMath::Max(0.0, 0.46 * 0.46 - K * K));
			const FVector2D Knee = Hip + D / L * K + FVector2D(-D.Y, D.X) / L * Q;
			Line({ Knee, Foot }, 0.095, Skin); Line({ Hip, FMath::Lerp(Hip, Knee, 0.8) }, 0.155, Cloth); Line({ FMath::Lerp(Hip, Knee, 0.78), Knee }, 0.125, Skin);
			Line({ Foot + FVector2D(-0.07, -0.02), Foot + FVector2D(0.15, -0.03) }, 0.075, MsfCol::Creme);
			Disc(At(Knee.X, Knee.Y), 0.060 * M, Skin);
		};
		Leg(Turn * 0.5 + PI, MsfCol::Hex(0x9A5A3E), MsfCol::Hex(0x1A100B));
		for (double Ax : { -0.41, 0.585 })
		{
			TArray<FVector2D> C;
			for (int32 I = 0; I < 40; ++I) C.Add(At(Ax + 0.325 * FMath::Cos(I * PI / 20), 0.338 + 0.325 * FMath::Sin(I * PI / 20)));
			Path(C, 0.045 * M, MsfCol::Cacao, true);
			for (int32 I = 0; I < 6; ++I) { const double A = Turn + I * PI / 6; Line({ {Ax + 0.30 * FMath::Cos(A), 0.338 - 0.30 * FMath::Sin(A)}, {Ax - 0.30 * FMath::Cos(A), 0.338 + 0.30 * FMath::Sin(A)} }, 0.009, MsfCol::Creme); }
		}
		const FLinearColor Fr = MsfCol::Creme;
		Line({ {-0.41, 0.338}, {0.02, 0.32}, {-0.13, 0.84}, {-0.41, 0.338} }, 0.030, Fr); Line({ {0.02, 0.32}, {0.44, 0.74}, {0.42, 0.86}, {-0.12, 0.82} }, 0.036, Fr);
		Line({ {0.44, 0.74}, {0.585, 0.338} }, 0.032, Fr); Line({ {0.42, 0.86}, {0.42, 0.93}, {0.57, 0.94}, {0.62, 0.84}, {0.54, 0.76} }, 0.028, Fr); Line({ {-0.13, 0.84}, {-0.16, 0.94} }, 0.026, Fr); Line({ {-0.29, 0.955}, {-0.02, 0.94} }, 0.045, MsfCol::Cacao);
		// Buste, bras, tete
		Line({ {-0.17, 1.03}, {0.03, 1.27}, {0.27, 1.40} }, 0.235, MsfCol::Orange); Line({ {-0.02, 1.33}, {0.14, 1.20} }, 0.055, MsfCol::Moutarde); Line({ {-0.08, 1.27}, {0.09, 1.13} }, 0.045, MsfCol::Creme);
		Disc(At(0.27, 1.39), 0.105 * M, MsfCol::Orange); Disc(At(-0.17, 1.02), 0.12 * M, MsfCol::Cacao);
		Line({ {0.27, 1.38}, {0.36, 1.14}, {0.58, 0.97} }, 0.085, MsfCol::Terra); Line({ {0.27, 1.38}, {0.33, 1.22} }, 0.11, MsfCol::Orange);
		Line({ {0.32, 1.45}, {0.40, 1.54} }, 0.10, MsfCol::Terra); Disc(At(0.43, 1.585), 0.100 * M, MsfCol::Terra);
		{ TArray<FVector2D> C; for (int32 I = 0; I <= 14; ++I) { const double A = PI * (-0.02 + 1.06 * I / 14); C.Add(At(0.42 + 0.145 * FMath::Cos(A), 1.61 + 0.125 * FMath::Sin(A))); } Poly(C, MsfCol::Creme); }
		Leg(Turn * 0.5, MsfCol::Terra, MsfCol::Cacao);
	}
	Palm(FVector2D(W * 0.5 - H * 0.72, H * 1.09), FVector2D(W * 0.5 - H * 0.60, H * 0.36), H * 0.30, MsfCol::Cacao);
	Palm(FVector2D(W * 0.5 + H * 0.78, H * 1.09), FVector2D(W * 0.5 + H * 0.63, H * 0.45), H * 0.25, MsfCol::Cacao);
	Write(TEXT("MASSIF"), Cx, 0, 150, MsfCol::Cacao, 0.5);
	Write(R.Doing, Cx, H * 0.945, 23, MsfCol::Creme, 0.5);
	Lift = 0;
}

void AMsfHud::DrawHUD()
{
	Super::DrawHUD();
	AMsfRider* R = Cast<AMsfRider>(GetOwningPawn());
	if (!R || !Canvas) return;
	U = Canvas->SizeY / 800.0;
	if (R->Veil > 0) { Poster(*R); return; }
	if (R->bCompose) Compose(*R);
	if (R->Curtain < 1) Road(*R);
	if (R->Page == EMsfPage::Ask) Ask(*R);
	if (R->Curtain > 0) Sheet(*R);
}

/** Tout ce qui s'affiche en roulant. */
void AMsfHud::Road(const AMsfRider& Me0)
{
	const AMsfRider* R = &Me0;
	if (!R->bHud) return;
	const FMsfIsland& I = FMsfIsland::Get();
	const double W = Canvas->SizeX, H = Canvas->SizeY, M = 22 * U;
	const FLinearColor Cacao = Fade(MsfCol::Cacao, 0.90f), Cream = MsfCol::Creme, Dim = Fade(MsfCol::Creme, 0.72f);

	// --- Puissance, vitesse, cadence
	{
		const double X = M, Y = M, Pw = 236 * U, Ph = 150 * U;
		Round(X, Y, Pw, Ph, 16 * U, Cacao);
		const double A = Write(FString::FromInt(FMath::RoundToInt32(R->Watts)), X + 18 * U, Y + 2 * U, 70, Cream);
		Write(TEXT("W"), X + 24 * U + A, Y + 40 * U, 28, MsfCol::Moutarde);
		Stripes(X + 18 * U, Y + 88 * U, Pw - 36 * U, 9 * U);
		const double B = Write(Comma(R->V * 3.6), X + 18 * U, Y + 104 * U, 27, Cream);
		Write(TEXT("km/h"), X + 24 * U + B, Y + 116 * U, 13.5, Dim);
		const double C = Write(TEXT("tr/min"), X + Pw - 18 * U, Y + 116 * U, 13.5, Dim, 1);
		Write(FString::FromInt(FMath::RoundToInt32(R->Cadence)), X + Pw - 23 * U - C, Y + 104 * U, 27, Cream, 1);
		int32 Mood = 0;
		const FString T = R->Pilot.Line(Mood);
		if (!T.IsEmpty())
		{
			Round(X, Y + Ph + 8 * U, FMath::Max(Pw, Wide(T, 13) + 46 * U), 30 * U, 15 * U, Cacao);
			Disc(FVector2D(X + 17 * U, Y + Ph + 23 * U), 5 * U, Mood > 0 ? MsfCol::Avocat * 1.8f : Mood < 0 ? MsfCol::Terra : Fade(MsfCol::Moutarde, 0.55f + 0.45f * float(FMath::Sin(FPlatformTime::Seconds() * 4))));
			Write(T, X + 30 * U, Y + Ph + 13.5 * U, 13, Cream);
		}
	}

	// --- Profil : 150 m derriere, 1 050 m devant
	{
		const double Pw = 400 * U, Ph = 92 * U, X = (W - Pw) / 2, Y = M, Gx = X + 14 * U, Gw = Pw - 118 * U, Gy = Y + Ph - 14 * U, Gh = Ph - 40 * U;
		Round(X, Y, Pw, Ph, 16 * U, Cacao);
		const int32 N = 72;
		double Lo = 1e9, Hi = -1e9;
		TArray<double> Z;
		for (int32 K = 0; K <= N; ++K) { Z.Add(I.At(R->S - 150 + 1200.0 * K / N).Z); Lo = FMath::Min(Lo, Z[K]); Hi = FMath::Max(Hi, Z[K]); }
		const double Span = FMath::Max(Hi - Lo, 30.0);
		auto Py = [&](int32 K) { return Gy - (0.10 + 0.90 * (Z[K] - Lo) / Span) * Gh; };
		for (int32 K = 0; K < N; ++K)
		{
			const double G = (Z[K + 1] - Z[K]) / (1200.0 / N), X0 = Gx + Gw * K / N, X1 = Gx + Gw * (K + 1) / N;
			const FLinearColor C = G > 0.08 ? MsfCol::Terra : G > 0.05 ? MsfCol::Orange : G > 0.02 ? MsfCol::Moutarde : G > -0.02 ? MsfCol::Avocat : MsfCol::Petrole;
			const FVector2D Q[4] = { {X0, Gy}, {X0, Py(K)}, {X1, Py(K + 1)}, {X1, Gy} };
			Poly(Q, K < 9 ? Fade(C, 0.45f) : C);
		}
		const FVector2D Me(Gx + Gw * 9 / N, Py(9));
		const FVector2D Bar[4] = { {Me.X - U, Y + 12 * U}, {Me.X + U, Y + 12 * U}, {Me.X + U, Gy}, {Me.X - U, Gy} };
		Poly(Bar, Dim); Disc(Me, 6.5 * U, Cream); Disc(Me, 4 * U, MsfCol::Orange);
		const double G = I.Grade(R->S) * 100;
		Write((G < -0.05 ? TEXT("-") : TEXT("")) + Comma(FMath::Abs(G)) + TEXT(" %"), X + Pw - 14 * U, Y + 14 * U, 27, Cream, 1);
		Write(FString::Printf(TEXT("%d m"), FMath::RoundToInt32(I.At(R->S).Z)), X + Pw - 14 * U, Y + 54 * U, 17, Dim, 1);
	}

	// --- Carte et compteurs
	{
		const double Pw = 186 * U, Ph = 226 * U, X = W - M - Pw, Y = M;
		Round(X, Y, Pw, Ph, 16 * U, Cacao);
		static TArray<FVector2D> Loop, Coast;
		if (!Loop.Num())
		{
			for (int32 K = 0; K < I.Num(); K += 6) Loop.Add(FVector2D(I.Pt(K)));
			for (int32 K = 0; K < 90; ++K) { const double A = K * UE_DOUBLE_TWO_PI / 90, Rr = I.ShoreRadius(A); Coast.Add(FVector2D(FMath::Cos(A), FMath::Sin(A)) * Rr); }
		}
		const FVector2D O(X + Pw / 2, Y + 84 * U);
		const double Sc = 72 * U / 1330;
		auto On = [&](const FVector2D& P) { return O + P * Sc; };
		TArray<FVector2D> A, B;
		for (const FVector2D& P : Coast) A.Add(On(P));
		for (const FVector2D& P : Loop) B.Add(On(P));
		TArray<FCanvasUVTri> T;
		for (int32 K = 0; K < A.Num(); ++K) { FCanvasUVTri Q; Q.V0_Pos = O; Q.V1_Pos = A[K]; Q.V2_Pos = A[(K + 1) % A.Num()]; Q.V0_Color = Q.V1_Color = Q.V2_Color = Fade(MsfCol::Avocat, 0.55f); T.Add(Q); }
		FCanvasTriangleItem It(T, GWhiteTexture); It.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(It);
		Path(B, 3.2 * U, Cream, true);
		if (R->GetIsland()) for (const FMsfPeer& P : R->GetIsland()->GetPeers()) Disc(On(FVector2D(I.At(P.S))), 3.2 * U, MsfCol::Moutarde);
		const FVector2D Me = On(FVector2D(I.At(R->S)));
		Disc(Me, 6.5 * U, Cream); Disc(Me, 4.5 * U, MsfCol::Orange);
		Write(Comma(R->Ridden / 1000) + TEXT(" km"), X + 14 * U, Y + 168 * U, 20, Cream);
		const int32 Sec = int32(R->Clock);
		Write(FString::Printf(TEXT("%d:%02d"), Sec / 60, Sec % 60), X + Pw - 14 * U, Y + 168 * U, 20, Cream, 1);
		Write(FString::Printf(TEXT("%d m grimpés"), FMath::RoundToInt32(R->Climbed)), X + 14 * U, Y + 198 * U, 13.5, Dim);
		Write(FString::Printf(TEXT("%d i/s"), FMath::RoundToInt32(R->Fps)), X + Pw - 14 * U, Y + 198 * U, 13.5, Dim, 1);
	}

	// --- Nom du lieu
	if (R->ZoneAge < 5.5)
	{
		const float A = float(FMath::Min(FMath::Clamp(R->ZoneAge / 0.5, 0.0, 1.0), FMath::Clamp((5.5 - R->ZoneAge) / 0.8, 0.0, 1.0)));
		const double Y = H - 150 * U + (1 - A) * 14 * U, X = 34 * U;
		Write(R->Zone, X + 2.5 * U, Y + 2.5 * U, 54, Fade(MsfCol::Cacao, 0.65f * A));
		const double L = Write(R->Zone, X, Y, 54, Fade(Cream, A));
		Stripes(X, Y + 74 * U, L, 10 * U, A);
	}

	// --- Touches
	if (R->bPaused || R->Clock < 14)
	{
		const bool bHand = R->Pilot.bHand;
		const FString T = (bHand ? FString(TEXT("Haut / Bas : vitesses     B : boîte automatique")) : FString(TEXT("Haut / Bas : watts"))) + TEXT("     C : caméra     N : lieu suivant     P : cycliste     H : affichage     F : plein écran     Espace : pause     Échap : terminer");
		const double L = Wide(T, 13) + 44 * U;
		Round((W - L) / 2, H - 44 * U, L, 28 * U, 14 * U, Fade(MsfCol::Cacao, 0.75f));
		Write(T, W / 2, H - 40 * U, 13, Cream, 0.5);
	}
	if (R->bPaused) { Write(TEXT("PAUSE"), W / 2, H * 0.42, 60, Cream, 0.5); }
	Invite(*R);
}
