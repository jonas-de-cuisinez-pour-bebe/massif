// Dessin des pages posees sur la route : l'invitation a partir, la question de fin, le bilan, la page Strava et l'affiche a partager. Ce qu'elles font est dans MsfFin.cpp.
#include "MsfGame.h"
#include "MsfIsland.h"
#include "MsfMesh.h"
#include "MsfRider.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"

namespace
{
	FLinearColor Thin(FLinearColor C, double A) { C.A *= float(A); return C; }
	const FLinearColor Sand = MsfCol::Hex(0xF4E3BE), Rust = MsfCol::Hex(0xA93A12), Sea = MsfCol::Hex(0x15505A), Brand = MsfCol::Hex(0xFC5200);
	const TCHAR* Link = TEXT("github.com/jonas-de-cuisinez-pour-bebe/massif");
	FString Num(double V, int32 D = 0) { return MsfText(seance::nombre(V, D)); }
	/** Couleur d'une pente, comme sur le profil du haut de l'ecran. */
	FLinearColor Steep(double G) { return G > 0.08 ? MsfCol::Terra : G > 0.05 ? MsfCol::Orange : G > 0.02 ? MsfCol::Moutarde : G > -0.02 ? MsfCol::Avocat : MsfCol::Petrole; }
}

/** Une image, droite ou penchee, aux coins ronds. V0 et V1 : la bande de l'image a montrer, en parts de sa hauteur. */
void AMsfHud::Picture(const UTexture2D* T, const FVector2D& O, double W, double H, double Deg, double R, double V0, double V1)
{
	if (!T || !T->GetResource()) return;
	TArray<FVector2D> P;
	const FVector2D C[4] = { {W / 2 - R, H / 2 - R}, {R - W / 2, H / 2 - R}, {R - W / 2, R - H / 2}, {W / 2 - R, R - H / 2} };
	for (int32 K = 0; K < 4; ++K)
		for (int32 I = 0; I <= 8; ++I) { const double A = (K + I / 8.0) * UE_DOUBLE_HALF_PI; P.Add(C[K] + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R); }
	const double Cs = FMath::Cos(FMath::DegreesToRadians(Deg)), Sn = FMath::Sin(FMath::DegreesToRadians(Deg));
	auto At = [&](const FVector2D& Q) { return FVector2D(O.X + Q.X * Cs - Q.Y * Sn, O.Y + Q.X * Sn + Q.Y * Cs - Lift); };
	auto Uv = [&](const FVector2D& Q) { return FVector2D(Q.X / W + 0.5, FMath::Lerp(V0, V1, Q.Y / H + 0.5)); };
	TArray<FCanvasUVTri> L;
	for (int32 I = 1; I + 1 < P.Num(); ++I)
	{
		FCanvasUVTri A;
		A.V0_Pos = At(P[0]); A.V1_Pos = At(P[I]); A.V2_Pos = At(P[I + 1]);
		A.V0_UV = Uv(P[0]); A.V1_UV = Uv(P[I]); A.V2_UV = Uv(P[I + 1]);
		A.V0_Color = A.V1_Color = A.V2_Color = FLinearColor::White;
		L.Add(A);
	}
	FCanvasTriangleItem It(L, T->GetResource());
	It.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(It);
}

/** Un rectangle penche, pour le bord blanc et l'ombre d'un tirage. */
void AMsfHud::Card(const FVector2D& O, double W, double H, double Deg, const FLinearColor& C)
{
	const double Cs = FMath::Cos(FMath::DegreesToRadians(Deg)), Sn = FMath::Sin(FMath::DegreesToRadians(Deg));
	FVector2D P[4] = { {-W / 2, -H / 2}, {W / 2, -H / 2}, {W / 2, H / 2}, {-W / 2, H / 2} };
	for (FVector2D& Q : P) Q = FVector2D(O.X + Q.X * Cs - Q.Y * Sn, O.Y + Q.X * Sn + Q.Y * Cs);
	Poly(P, C);
}

/** Un texte qui revient a la ligne ; rend la hauteur ou il finit. */
double AMsfHud::Flow(const FString& S, double X, double Y, double W, double Size, const FLinearColor& C, double Step)
{
	TArray<FString> Paragraphs, Words;
	S.ParseIntoArray(Paragraphs, TEXT("\n"), false);
	for (const FString& Par : Paragraphs)
	{
		TArray<FString> Raw;
		Par.ParseIntoArray(Raw, TEXT(" "));
		Words.Reset();
		// En francais, une ponctuation double ne commence jamais une ligne, et un guillemet ouvrant n'en finit jamais une.
		for (const FString& T : Raw) if (Words.Num() && (T == TEXT("?") || T == TEXT("!") || T == TEXT(":") || T == TEXT(";") || T == TEXT("»") || Words.Last().EndsWith(TEXT("«")))) Words.Last() += TEXT(" ") + T; else Words.Add(T);
		FString Line;
		for (const FString& T : Words)
		{
			const FString Next = Line.IsEmpty() ? T : Line + TEXT(" ") + T;
			if (!Line.IsEmpty() && Wide(Next, Size) > W) { Write(Line, X, Y, Size, C); Y += Size * Step * U; Line = T; }
			else Line = Next;
		}
		Write(Line, X, Y, Size, C);
		Y += Size * Step * U;
	}
	return Y;
}

/** Un bouton de la page ; Dark : sur fond sombre. */
void AMsfHud::Button(AMsfRider& R, int32 K, double X, double Y, double W, double H, bool bDark)
{
	if (!R.Acts.IsValidIndex(K)) return;
	if (R.Boxes.Num() != R.Acts.Num()) R.Boxes.Init(FBox2D(FVector2D(-9, -9), FVector2D(-8, -8)), R.Acts.Num());
	if (Lift < 1) R.Boxes[K] = FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H));
	const bool bOn = R.Pick == K, bJoin = R.Acts[K] == EMsfAct::Join, bSee = R.Acts[K] == EMsfAct::See;
	const double Half = H / 2, Pad = 3.5 * U;
	if (bOn) Round(X - Pad, Y - Pad, W + 2 * Pad, H + 2 * Pad, Half + Pad, bDark ? MsfCol::Moutarde : MsfCol::Cacao);
	Round(X, Y, W, H, Half, bJoin ? Brand : bOn ? MsfCol::Orange : bDark ? MsfCol::Hex(0x4A372C) : MsfCol::Hex(0xE6CFA0));
	const FString T = R.Word(R.Acts[K]);
	const double Size = FMath::Min(20.0, 20.0 * (W - 30 * U) / FMath::Max(1.0, Wide(T, 20)));
	Write(T, X + W / 2, Y + H / 2 - Size * 0.70 * U, Size, bJoin ? FLinearColor::White : bOn || bDark ? MsfCol::Creme : bSee ? Brand : MsfCol::Cacao, 0.5);
}

/** Le profil de ce qui a ete roule, colore selon la pente. */
void AMsfHud::Relief(const AMsfRider& R, double X, double Y, double W, double H, const FLinearColor& Edge)
{
	const std::vector<seance::Point>& L = R.Log.points;
	if (L.size() < 2 || L.back().dist < 5) return;
	constexpr int32 N = 180;
	const double Long = L.back().dist;
	TArray<double> Z;
	double Lo = 1e9, Hi = -1e9;
	size_t J = 0;
	for (int32 K = 0; K <= N; ++K)
	{
		const double D = Long * K / N;
		while (J + 2 < L.size() && L[J + 1].dist < D) ++J;
		const double Gap = L[J + 1].dist - L[J].dist;
		Z.Add(Gap > 1e-6 ? FMath::Lerp(L[J].alt, L[J + 1].alt, FMath::Clamp((D - L[J].dist) / Gap, 0.0, 1.0)) : L[J].alt);
		Lo = FMath::Min(Lo, Z[K]); Hi = FMath::Max(Hi, Z[K]);
	}
	const double Tall = FMath::Max(Hi - Lo, 40.0), Low = Y + H;
	auto Py = [&](int32 K) { return Low - (0.12 + 0.88 * (Z[K] - Lo) / Tall) * H; };
	TArray<FVector2D> Top;
	for (int32 K = 0; K < N; ++K)
	{
		const int32 A = FMath::Max(0, K - 1), B = FMath::Min(N, K + 2);
		const double G = (Z[B] - Z[A]) / FMath::Max(1.0, Long * (B - A) / N), X0 = X + W * K / N, X1 = X + W * (K + 1) / N;
		const FVector2D Q[4] = { {X0, Low}, {X0, Py(K)}, {X1, Py(K + 1)}, {X1, Low} };
		Poly(Q, Steep(G));
		Top.Add(FVector2D(X0, Py(K)));
	}
	Top.Add(FVector2D(X + W, Py(N)));
	Path(Top, 3 * U, Edge, false);
}

/** Sur la ligne de depart, et quand la batterie du Mac s'epuise. */
void AMsfHud::Invite(const AMsfRider& R)
{
	const double Cx = Canvas->SizeX / 2.0;
	if (R.Page == EMsfPage::Road && R.Fresh() && !R.bPaused)
	{
		const FString T = R.Pilot.bWait || R.Pilot.bHand ? TEXT("Pédale pour partir") : TEXT("Flèche Haut pour partir");
		const double Y = 130 * U, A = 0.88 + 0.12 * FMath::Sin(FPlatformTime::Seconds() * 2.6), L = Wide(T, 36);
		Round(Cx - L / 2 - 30 * U, Y, L + 60 * U, 80 * U, 20 * U, Thin(MsfCol::Cacao, 0.90));
		Write(T, Cx, Y + 8 * U, 36, Thin(MsfCol::Creme, A), 0.5);
		Stripes(Cx - L / 2, Y + 60 * U, L, 8 * U);
	}
	if (R.Battery() >= 0 && R.Battery() < 0.20)
	{
		const FString T = FString::Printf(TEXT("Batterie à %d %% : branche le Mac"), FMath::RoundToInt32(R.Battery() * 100));
		const double X = 22 * U, Y = 218 * U;
		Round(X, Y, FMath::Max(236 * U, Wide(T, 13) + 46 * U), 30 * U, 15 * U, Thin(MsfCol::Cacao, 0.90));
		Disc(FVector2D(X + 17 * U, Y + 15 * U), 5 * U, MsfCol::Terra);
		Write(T, X + 30 * U, Y + 5.5 * U, 13, MsfCol::Creme);
	}
}

/** La question, sur le cote : le cycliste et la route restent visibles. */
void AMsfHud::Ask(AMsfRider& R)
{
	const bool bNew = R.Fresh();
	const double In = FMath::SmoothStep(0.0, 0.22, R.PageAge), W = 330 * U, H = (bNew ? 226 : 282) * U, X = Canvas->SizeX - 22 * U - W + (1 - In) * (W + 40 * U), Y = 262 * U;
	Round(X, Y, W, H, 18 * U, Thin(MsfCol::Cacao, 0.94));
	Write(bNew ? TEXT("Tu pars déjà ?") : TEXT("On s'arrête là ?"), X + W / 2, Y + 14 * U, 30, MsfCol::Creme, 0.5);
	Stripes(X + 24 * U, Y + 60 * U, W - 48 * U, 7 * U);
	double Yb = Y + 84 * U;
	if (!bNew)
	{
		const FString V[3] = { Num(R.Ridden / 1000, 1) + TEXT(" km"), MsfText(seance::duree(R.Clock)), Num(R.Climbed) + TEXT(" m") };
		const TCHAR* L[3] = { TEXT("roulés"), TEXT("en selle"), TEXT("grimpés") };
		for (int32 K = 0; K < 3; ++K) { const double Xc = X + W * (0.19 + 0.31 * K); Write(V[K], Xc, Yb - 4 * U, 20, MsfCol::Creme, 0.5); Write(L[K], Xc, Yb + 23 * U, 14, Thin(MsfCol::Creme, 0.72), 0.5); }
		Yb += 58 * U;
	}
	for (int32 K = 0; K < R.Acts.Num(); ++K) Button(R, K, X + 24 * U, Yb + K * 52 * U, W - 48 * U, 42 * U, true);
	Write(R.bFoot ? TEXT("Pédale pour repartir") : TEXT("Entrée : choisir     Échap : fermer"), X + W / 2, Y + H - 29 * U, 14, Thin(MsfCol::Creme, 0.72), 0.5);
}

/** Le bilan et la page Strava, sur l'affiche de sable. */
void AMsfHud::Sheet(AMsfRider& R)
{
	const double W = Canvas->SizeX, H = Canvas->SizeY, Cx = W / 2, Now = FPlatformTime::Seconds();
	Lift = H * 1.09 * FMath::Square(1 - R.Curtain);
	auto Flat = [](double Y) { return [Y](double) { return Y; }; };
	Fill(0, W, 1, Flat(0), Flat(H * 1.09), Sand);
	const FVector2D Sun(Cx - 400 * U, 330 * U);
	const FLinearColor Ring[5] = { MsfCol::Hex(0xEBC9A0), MsfCol::Terra, MsfCol::Orange, MsfCol::Hex(0xE07A1F), MsfCol::Moutarde };
	for (int32 K = 0; K < 5; ++K) Disc(Sun, (286 - K * 34) * U, Ring[K], 110);
	const FLinearColor Wave[3] = { MsfCol::Turquoise, MsfCol::Petrole, Sea };
	for (int32 K = 0; K < 3; ++K) Fill(0, W, 120, [&](double X) { return (700 + 24 * K + 6 * FMath::Sin(X / U / 31 + K * 1.7 + Now * 0.6)) * U; }, Flat(H * 1.09), Wave[K]);

	// --- Les tirages, a gauche
	const double Pw = 376 * U, Ph = 470 * U;
	const FVector2D O(Cx - 372 * U, 286 * U);
	if (R.Prints.Num() && R.Prints[0])
	{
		Card(O + FVector2D(7, 10) * U, Pw, Ph, -3, Thin(MsfCol::Cacao, 0.28));
		Picture(R.Prints[0], O, Pw, Ph, -3, 3 * U);
	}
	else
	{
		Card(O + FVector2D(7, 10) * U, Pw, Ph, -3, Thin(MsfCol::Cacao, 0.28));
		Card(O, Pw, Ph, -3, MsfCol::Creme);
		Write(TEXT("Je développe tes photos"), O.X, O.Y - 26 * U, 22, MsfCol::Cacao, 0.5);
		Stripes(O.X - 120 * U, O.Y + 14 * U, 240 * U, 10 * U, 0.25f); Stripes(O.X - 120 * U, O.Y + 14 * U, 240 * U * R.Develop, 10 * U);
	}
	const double Tilt[3] = { 4, -5, 3 };
	for (int32 K = 1; K < R.Prints.Num() && K < 4; ++K)
	{
		const FVector2D Q = FVector2D(Cx + (-530 + 146 * (K - 1)) * U, (606 + 10 * (K % 2)) * U);
		Card(Q + FVector2D(4, 6) * U, 122 * U, 151 * U, Tilt[K - 1], Thin(MsfCol::Cacao, 0.30));
		Card(Q, 122 * U, 151 * U, Tilt[K - 1], MsfCol::Creme);
		Picture(R.Prints[K], Q, 112 * U, 140 * U, Tilt[K - 1], 2 * U);
	}

	// --- Le recit, a droite
	const double X = Cx - 104 * U, Wd = FMath::Min(660 * U, W / 2 + 104 * U - 40 * U);
	if (R.Page == EMsfPage::Strava) Post(R, X, 44 * U, Wd); else Report(R, X, 44 * U, Wd);
	Lift = 0;
}

void AMsfHud::Report(AMsfRider& R, double X, double Y, double W)
{
	const seance::Bilan& B = R.Sum;
	const FLinearColor Soft = Thin(MsfCol::Cacao, 0.74);
	Write(TEXT("Belle sortie !"), X, Y, 60, MsfCol::Cacao);
	Stripes(X, Y + 84 * U, W, 10 * U);
	Write(R.Title, X, Y + 106 * U, 25, MsfCol::Cacao);
	Write(R.When, X, Y + 140 * U, 17, Soft);
	const FString V[6] = { Num(B.km, 1), MsfText(seance::duree(B.roule)), Num(B.monte), Num(B.watts), Num(B.kmh, 1), Num(B.kcal) };
	const TCHAR* Unit[6] = { TEXT("km"), TEXT(""), TEXT("m"), TEXT("W"), TEXT("km/h"), TEXT("kcal") };
	const TCHAR* L[6] = { TEXT("distance"), TEXT("en selle"), TEXT("grimpés"), TEXT("de moyenne"), TEXT("de moyenne"), TEXT("brûlées") };
	for (int32 K = 0; K < 6; ++K)
	{
		const double Xc = X + W / 3 * (K % 3), Yc = Y + (176 + 88 * (K / 3)) * U, A = Write(V[K], Xc, Yc, 44, Rust);
		Write(Unit[K], Xc + A + 6 * U, Yc + 22 * U, 20, MsfCol::Cacao);
		Write(L[K], Xc, Yc + 55 * U, 16.5, Soft);
	}
	const double Yp = Y + 366 * U;
	Round(X, Yp, W, 116 * U, 16 * U, MsfCol::Cacao);
	Relief(R, X + 16 * U, Yp + 14 * U, W - 32 * U, 88 * U, MsfCol::Creme);
	Rows(R, X, Y + 502 * U, W);
	Write(R.Post.Step == MsfStrava::EStep::Online ? TEXT("Flèches : choisir     Entrée : valider") : TEXT("Flèches : choisir     Entrée : valider     Échap : reprendre la route"), Canvas->SizeX / 2.0, 761 * U, 15, MsfCol::Creme, 0.5);
}

/** Les boutons du bas de page : le premier en grand, les autres cote a cote ; et la remarque eventuelle. */
void AMsfHud::Rows(AMsfRider& R, double X, double Y, double W)
{
	const int32 N = R.Acts.Num();
	const bool bMain = N && R.Acts[0] != EMsfAct::Folder && R.Acts[0] != EMsfAct::Again && R.Acts[0] != EMsfAct::Back;
	if (!R.Said.IsEmpty()) { Write(R.Said, X, Y - 2 * U, 19, Rust); Y += 30 * U; }
	int32 K = 0;
	if (bMain) { Button(R, 0, X, Y, W, 50 * U, false); Y += 62 * U; K = 1; }
	const int32 Rest = N - K;
	const double Gap = 12 * U, Each = Rest > 0 ? (W - Gap * (Rest - 1)) / Rest : 0;
	for (int32 I = 0; I < Rest; ++I) Button(R, K + I, X + I * (Each + Gap), Y, Each, 42 * U, false);
}

/** La page Strava : a la main, ou envoi direct avec l'application du joueur. */
void AMsfHud::Post(AMsfRider& R, double X, double Y, double W)
{
	using EStep = MsfStrava::EStep;
	const MsfStrava::FState& P = R.Post;
	const FLinearColor Ink = MsfCol::Cacao, Soft = Thin(MsfCol::Cacao, 0.78);
	const bool bLate = R.bDirect && (P.Step == EStep::Online);
	Write(bLate ? (P.bAlready ? TEXT("Elle y était déjà") : TEXT("C'est en ligne !")) : TEXT("Partager sur Strava"), X, Y, 46, Ink);
	Stripes(X, Y + 68 * U, W, 10 * U);
	double T = Y + 96 * U;
	// Une etape numerotee, avec sa pastille
	auto Step = [&](int32 N, const FString& S, const FString& State, bool bDone)
	{
		Disc(FVector2D(X + 19 * U, T + 17 * U), 19 * U, bDone ? MsfCol::Avocat : Rust);
		Write(FString::FromInt(N), X + 19 * U, T + 2 * U, 21, MsfCol::Creme, 0.5);
		T = Flow(S, X + 54 * U, T, W - 54 * U, 21.5, Ink);
		if (!State.IsEmpty()) { Write(State, X + 54 * U, T, 18, bDone ? MsfCol::Avocat * 0.8f + FLinearColor(0, 0, 0, 1) * 0.2f : Rust); T += 26 * U; }
		T += 12 * U;
	};
	if (R.bByHand)
	{
		Step(1, TEXT("Dans la page de Strava qui vient de s'ouvrir, choisis le fichier seance.tcx du dossier de ta sortie."), TEXT(""), false);
		Step(2, TEXT("Écris le titre qui te plaît et colle la description : elle est déjà copiée."), TEXT(""), false);
		Step(3, TEXT("Une fois la sortie enregistrée, ajoute l'affiche et les photos du dossier."), TEXT(""), false);
		T = Flow(R.Words(), X + 54 * U, T + 4 * U, W - 54 * U, 16.5, Soft);
	}
	else if (!R.bDirect)
	{
		Write(TEXT("Envoi direct"), X, T, 28, Rust); T += 41 * U;
		T = Flow(TEXT("Massif envoie la sortie tout seul, avec son titre et sa description. À régler une seule fois : il faut un abonnement Strava et cinq minutes."), X, T, W, 21.5, Ink) + 16 * U;
		Write(TEXT("À la main"), X, T, 28, Rust); T += 41 * U;
		T = Flow(TEXT("Massif ouvre le dossier de ta sortie et la page d'envoi de Strava, et copie la description. Tu déposes le fichier. Rien à régler."), X, T, W, 21.5, Ink) + 16 * U;
		T = Flow(TEXT("Dans les deux cas, tu glisses toi-même l'affiche et les photos : Strava ne les accepte pas autrement."), X, T, W, 17, Soft);
	}
	else switch (P.Step)
	{
	case EStep::Locked:
		T = Flow(TEXT("Tes clés Strava sont dans le trousseau de macOS. Le jeu a été mis à jour depuis : macOS veut ton accord pour les relire."), X, T, W, 24, Ink) + 10 * U;
		T = Flow(P.Why, X, T, W, 21, Rust);
		break;
	case EStep::Keys:
		Step(1, TEXT("Ouvre la page de Strava et crée ton application. Domaine de rappel : localhost. Le reste est libre."), TEXT(""), false);
		Step(2, TEXT("Copie le Client ID, reviens ici, puis Coller."), P.Id.IsEmpty() ? TEXT("Pas encore reçu") : TEXT("Reçu : ") + P.Id, !P.Id.IsEmpty());
		Step(3, TEXT("Copie le Client Secret, reviens ici, puis Coller."), P.bSecret ? TEXT("Reçu, et gardé dans le trousseau de macOS") : TEXT("Pas encore reçu"), P.bSecret);
		T = Flow(TEXT("Ces clés sont à toi : elles restent sur ce Mac et ne servent qu'à envoyer tes sorties. Ne les montre à personne."), X, T, W, 17, Soft);
		break;
	case EStep::Link:
		T = Flow(TEXT("Tes clés sont prêtes. Il reste à donner ton accord à Strava, dans le navigateur. Laisse coché l'envoi d'activités."), X, T, W, 24, Ink) + 10 * U;
		T = Flow(P.Why, X, T, W, 21, Rust);
		break;
	case EStep::Browser: T = Flow(TEXT("J'attends ton accord dans le navigateur."), X, T, W, 26, Ink); Stripes(X, T + 14 * U, W * (0.5 + 0.5 * FMath::Sin(FPlatformTime::Seconds() * 1.4 - 1.57)), 10 * U); break;
	case EStep::Ready:
	{
		const double Box = T;
		Round(X, Box, W, 186 * U, 16 * U, MsfCol::Creme);
		Write(R.Title, X + 20 * U, Box + 12 * U, 26, Ink);
		T = Flow(R.Words(), X + 20 * U, Box + 56 * U, W - 40 * U, 19, Ink);
		T = Box + 204 * U;
		T = Flow(TEXT("Elle partira comme sortie virtuelle, visible selon tes réglages Strava. Sa trace est posée sur Swains, un atoll du Pacifique qui a la taille de notre île. L'affiche et les photos s'ajoutent juste après."), X, T, W, 18, Soft);
		break;
	}
	case EStep::Sending: case EStep::Cooking:
		T = Flow(P.Step == EStep::Sending ? TEXT("La sortie s'en va…") : TEXT("Strava prépare ta sortie…"), X, T, W, 26, Ink); Stripes(X, T + 14 * U, W * (0.5 + 0.5 * FMath::Sin(FPlatformTime::Seconds() * 1.4 - 1.57)), 10 * U);
		break;
	case EStep::Online:
		T = Flow(P.bAlready ? TEXT("Strava avait déjà cette sortie : rien n'a été envoyé en double.") : TEXT("Ta sortie est sur Strava, avec son titre et sa description."), X, T, W, 25, Ink) + 12 * U;
		if (R.Acts.Contains(EMsfAct::Pics))
		{
			T = Flow(TEXT("Il reste l'affiche et les photos, que Strava n'accepte que de ta main :"), X, T, W, 22, Ink) + 10 * U;
			Step(1, TEXT("Le bouton ouvre la page de ta sortie et te montre les images, déjà choisies."), TEXT(""), false);
			Step(2, TEXT("Glisse-les tout en bas de cette page, dans le cadre « Support ». La première sera la couverture."), TEXT(""), false);
			Step(3, TEXT("Enregistre, en haut de la page."), TEXT(""), false);
		}
		else T = Flow(TEXT("Il reste à y ajouter l'affiche et les photos : elles t'attendent dans le dossier."), X, T, W, 22, Ink);
		break;
	case EStep::Failed:
		T = Flow(P.Why, X, T, W, 26, Rust) + 12 * U;
		T = Flow(TEXT("Ta sortie est gardée dans son dossier, rien n'est perdu."), X, T, W, 22, Ink);
		break;
	default: Flow(TEXT("Un instant…"), X, T, W, 26, Ink);
	}
	Rows(R, X, Y + 502 * U, W);
	Write(TEXT("Flèches : choisir     Entrée : valider     Échap : retour"), Canvas->SizeX / 2.0, 761 * U, 15, MsfCol::Creme, 0.5);
}

/** L'affiche a partager, dessinee sur une image de 1 440 x 1 800. Elle est posee trois fois : les lettres jamais vues n'arrivent dans la planche du moteur qu'a l'image suivante. */
void AMsfHud::Compose(AMsfRider& R)
{
	UCanvas* C = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Ctx;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, R.Paper, C, Size, Ctx);
	if (C)
	{
		UCanvas* const Screen = Canvas;
		const double Unit = U;
		Canvas = C; U = 1; Lift = 0;
		const FVector2D Full[4] = { {0, 0}, {Size.X, 0}, {Size.X, Size.Y}, {0, Size.Y} };
		Poly(Full, Sand);
		const double M = 48, W = Size.X - 2 * M, Cx = Size.X / 2;
		Picture(R.Negative, FVector2D(Cx, M + 590), W, 1180, 0, 34, R.Crop, R.Crop + 1180 / W * 0.8);
		Write(TEXT("MASSIF"), Cx + 5, 27, 250, Thin(MsfCol::Cacao, 0.30), 0.5);
		Write(TEXT("MASSIF"), Cx, 22, 250, MsfCol::Creme, 0.5);
		Stripes(M, 1252, W, 34);
		FString T = R.Title;
		T.RemoveFromStart(TEXT("Massif : "));
		if (T.Len()) T[0] = FChar::ToUpper(T[0]);
		Write(T, M + 6, 1306, 62, MsfCol::Cacao);
		const FString V[3] = { Num(R.Sum.km, 1), MsfText(seance::duree(R.Sum.roule)), Num(R.Sum.monte) };
		const TCHAR* Ut[3] = { TEXT("km"), TEXT(""), TEXT("m") };
		const TCHAR* L[3] = { TEXT("sur l'île"), TEXT("en selle"), TEXT("grimpés") };
		double X = M + 6;
		for (int32 K = 0; K < 3; ++K)
		{
			const double A = Write(V[K], X, 1392, 96, Rust), B = *Ut[K] ? Write(Ut[K], X + A + 12, 1440, 44, MsfCol::Cacao) + 12 : 0;
			Write(L[K], X, 1508, 32, Thin(MsfCol::Cacao, 0.78));
			X += FMath::Max(A + B, 200.0) + 66;
		}
		if (X < Size.X - M - 260) Relief(R, X + 10, 1400, Size.X - M - X - 10, 140, MsfCol::Cacao);
		Write(TEXT("Arrêtez de payer pour Zwift"), M + 6, 1590, 68, MsfCol::Orange);
		Write(FString(TEXT("Un jeu de vélo libre et gratuit : ")) + Link, M + 6, 1690, 33, MsfCol::Cacao);
		Canvas = Screen; U = Unit;
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Ctx);
	if (++R.Coats >= 3) R.Framed();
}
