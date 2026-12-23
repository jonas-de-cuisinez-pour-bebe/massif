// Essai des messages Bluetooth et de la boite de vitesses, sans jeu ni home trainer : des cyclistes simules pedalent sur une route qui monte et descend.
//   clang++ -std=c++20 -O2 Atelier/trainer.cpp -o /tmp/essai && /tmp/essai [detail]
#include "../Source/Massif/MsfFtms.h"
#include "../Source/Massif/MsfGearbox.h"
#include <cstdio>
#include <cstring>
#include <deque>
static int fautes = 0;
#define VRAI(x) do { if (!(x)) { ++fautes; std::printf("FAUX ligne %d : %s\n", __LINE__, #x); } } while (0)
static bool pres(double a, double b, double e = 0.01) { return std::fabs(a - b) < e; }

static void messages()
{
	{ const uint8_t d[] = { 0x44, 0x00, 0xC4, 0x09, 0xAA, 0x00, 0x96, 0x00 }; const auto m = ftms::velo(d, 8); VRAI(pres(m.kmh, 25)); VRAI(pres(m.cadence, 85)); VRAI(pres(m.watts, 150)); }
	{ const uint8_t d[] = { 0x44, 0x00, 0xC4, 0x09, 0xAA, 0x00, 0x96 }; const auto m = ftms::velo(d, 7); VRAI(m.watts < 0 && m.kmh < 0); } // tronque
	{ const uint8_t d[] = { 0xFF, 0x00, 1, 0, 0xB4, 0, 2, 0, 1, 2, 3, 5, 0, 0xFA, 0x00, 9, 9 }; const auto m = ftms::velo(d, 17); VRAI(m.kmh < 0); VRAI(pres(m.cadence, 90)); VRAI(pres(m.watts, 250)); } // sans vitesse, tous les autres champs
	{ const uint8_t d[] = { 0x40, 0x00, 0x1D, 0x0A, 0xAE, 0x00, 0x74, 0x06, 0x3D, 0x2C, 0xE7, 0x06, 0x1C, 0x00, 0xAD, 0x02 }; const auto m = ftms::velo(d, 16); VRAI(pres(m.kmh, 25.89)); VRAI(pres(m.watts, 174)); VRAI(m.cadence < 0); } // D100 : dix octets de plus que la norme
	{ const uint8_t d[] = { 0x40, 0x00, 0, 0, 0xFB, 0xFF }; VRAI(pres(ftms::velo(d, 6).watts, 0)); } // -5 W : zero
	{
		ftms::Manivelle c;
		const uint8_t a[] = { 0x20, 0, 0xC8, 0, 0xFF, 0xFF, 0x00, 0xFE }, b[] = { 0x20, 0, 0xC8, 0, 0x01, 0x00, 0x00, 0x04 }; // 2 tours en 1536/1024 s, compteurs revenus a zero
		ftms::puissance(a, 8, c, 0); const auto m = ftms::puissance(b, 8, c, 1.5); VRAI(pres(m.watts, 200)); VRAI(pres(m.cadence, 80));
		VRAI(pres(ftms::puissance(b, 8, c, 3).cadence, 80)); VRAI(pres(ftms::puissance(b, 8, c, 4.1).cadence, 0)); // arret des pedales
	}
	{ const uint8_t rien[] = { 0x23, 0x08, 0xFF, 0xFF, 0xFF, 0xFF, 0x0F }, plus[] = { 0x23, 0x08, 0xFF, 0xDF, 0xFF, 0xFF, 0x0F }; VRAI(ftms::boutons(rien, 7) == 0); VRAI(ftms::boutons(plus, 7) == 0x1000); VRAI(ftms::boutons(plus, 2) == 0); }
	uint8_t o[7]; ftms::pente(o, 0.055, 0.004, 0.51); VRAI(o[0] == 0x11 && o[3] == 0x26 && o[4] == 0x02 && o[5] == 40 && o[6] == 51);
	ftms::pente(o, -0.03, 0.004, 9); VRAI(o[3] == 0xD4 && o[4] == 0xFE && o[6] == 255);
	// Un frein aux limites courtes doit quand meme donner la force demandee a la vitesse du moment, s'il suit le reglage de l'air ; sinon il va au bout de sa pente
	for (double obei : { 0.0, 1.0 }) for (double voulue : { 0.0, 12.0, 30.0, 55.0, 80.0 }) for (double v : { 5.0, 8.0 })
	{
		boite::Loi L; L.obei = obei;
		const auto f = boite::traduit(voulue, v, L);
		const double bas = L.force({ 0, boite::CRR, 0 }, v), haut = L.force({ L.raide, boite::CRR, 2.55 }, v), plat = L.force({}, v);
		VRAI(pres(L.force(f, v), std::clamp(voulue, obei ? bas : plat, haut), 0.1));
		VRAI(f.pente >= 0 && f.pente <= 0.06); VRAI(obei || pres(f.air, boite::AIR));
	}
}

/** Un home trainer : sa loi, ce qu'il ecoute, son retard. */
struct Appareil { const char* nom; boite::Loi loi; double crr, air; bool ecouteAir; double haut; };
/** Un cycliste : la puissance qu'il aime, la cadence a laquelle il tient (0 : peu lui importe). */
struct Cycliste { const char* nom; double watts, cadence; };
struct Bilan { double bas = 999, haut = 0, moyenne = 0, watts = 0, wbas = 9999, whaut = 0; int changements = 0, allersRetours = 0; };

static Bilan route(const Appareil& A, const Cycliste& Q, bool automatique, int vitesse, bool detail, int appuis = 0)
{
	boite::Boite B; B.automatique = automatique; B.vitesse = vitesse;
	boite::Jambes J;
	const double dev = 5.0, dt = 1 / 60.0;
	double v = 0.5, V = 5, S = 0, frein = 5, mW = 0, mK = 0, tE = 0, tM = 0, dernier = 0, lisse = 0; int sens = 0, avant = B.vitesse, n = 0;
	boite::Frein F, R; std::deque<std::pair<double, boite::Frein>> fil; Bilan r;
	for (double t = 0; t < 460; t += dt)
	{
		// plat, montee a 9,4 %, replat, descente a 6 %, faux plat, puis bosses courtes
		auto g = [&](double s) { auto X = [&](double a, double b, double h) { return h * std::clamp((s - a) / (b - a), 0.0, 1.0); }; return X(500, 560, 0.094) - X(850, 900, 0.094) - X(1200, 1250, 0.06) + X(1900, 1960, 0.08) + (s > 2300 ? 0.03 * std::sin(s / 25) : 0); };
		const double pente = g(S), rpm = v / dev * 60, w = std::max(rpm, 8.0) * M_PI / 30;
		// Le cycliste pousse pour tenir sa puissance ; celui qui tient a sa cadence appuie comme il faut pour la garder, sans depasser ce qu'il peut.
		double couple = std::min(Q.watts / std::max(w, 45 * M_PI / 30), 62.0) * std::clamp((125 - rpm) / 18, 0.0, 1.0);
		if (Q.cadence > 0) { lisse += (Q.cadence - rpm) * dt * 0.25; lisse = std::clamp(lisse, -40.0, 60.0); couple = std::clamp(couple * 0.4 + lisse + 1.2 * (Q.cadence - rpm), 0.0, std::min(62.0, 1.35 * Q.watts / std::max(w, 4.0))); }
		if (rpm < 40) couple = std::max(couple, 32.0); // au depart, n'importe qui appuie de tout son poids
		if (appuis && t > 20 && t - dt <= 20) B.change(appuis); // bouton + ou - du guidon
		const bool pause = t > 300 && t < 306; // il s'arrete de pedaler six secondes
		const double Pr = pause ? 0 : couple * w * (1 + 0.12 * std::sin(4 * M_PI * rpm / 60 * t));
		fil.push_back({ t, R }); while (fil.size() > 1 && fil.front().first < t - 0.7) fil.pop_front();
		const boite::Frein& E = fil.front().second;
		const double force = A.loi.masse * 9.81 * (std::clamp(E.pente, 0.0, A.haut) + A.crr) + A.loi.frottement + 0.5 * (A.ecouteAir ? E.air : A.air) * v * v;
		frein += (force - frein) * dt / 0.35;
		v = std::max(0.0, v + (Pr / w * 2 * M_PI / dev - frein) / 15.5 * dt);
		if (t - tM > 0.27) { tM = t; mW = std::round(frein * v); mK = std::round(v * 360) / 100; J.mesure(t, mK, mW); }
		const double W = J.tournent ? mW : 0;
		F = B.pas(dt, W, J.cadence, mK / 3.6, dev, g(S + V * 0.9));
		if (t - tE > 0.5) { tE = t; R = F; }
		V = std::clamp(V + (W * 0.97 / std::max(V, 0.5) - 83 * 9.81 * (pente + 0.004) - 0.5 * 0.384 * V * V) / 83 * dt, 0.0, 25.0); S += V * dt;
		if (pause && t > 302) VRAI(!J.tournent);
		if (B.vitesse != avant) { const int d = B.vitesse > avant ? 1 : -1; if (d == -sens && t - dernier < 4) ++r.allersRetours; sens = d; dernier = t; avant = B.vitesse; ++r.changements; }
		if (t > 25 && !(t > 299 && t < 316)) { r.moyenne += rpm; r.watts += Pr; ++n; r.bas = std::min(r.bas, rpm); r.haut = std::max(r.haut, rpm); r.wbas = std::min(r.wbas, mW); r.whaut = std::max(r.whaut, mW); }
		if (detail && std::fmod(t, 10) < dt) std::printf("   %4.0f s  S %5.0f  %5.1f %%  %3.0f W  %3.0f tr/min (lu %3.0f)  %4.1f km/h  vitesse %2d  effort %3.0f  gout %.0f  masse %3.0f  frottement %3.1f  envoye %4.1f %%  air %.2f\n", t, S, pente * 100, mW, rpm, J.cadence, V * 3.6, B.vitesse + 1, B.effort, B.gout, B.loi.masse, B.loi.frottement, F.pente * 100, F.air);
	}
	r.moyenne /= n; r.watts /= n;
	std::printf("%-26s %-22s %-10s : cadence %3.0f (%3.0f a %3.0f), %3.0f W (%3.0f a %3.0f), %3d changements dont %d allers-retours, masse %3.0f frottement %.1f\n", A.nom, Q.nom, !automatique ? "a la main" : appuis < 0 ? "auto, - -" : appuis > 0 ? "auto, + +" : "auto", r.moyenne, r.bas, r.haut, r.watts, r.wbas, r.whaut, r.changements, r.allersRetours, B.loi.masse, B.loi.frottement);
	return r;
}

int main(int argc, char** argv)
{
	const bool detail = argc > 1 && !std::strcmp(argv[1], "detail");
	messages();
	VRAI(pres(boite::allure(200, 0) * 3.6, 34.8, 1.0)); VRAI(boite::allure(100, 0.094) > 1.1);
	const Appareil appareils[] = { { "D100", {}, 0.004, 0.40, false, 0.06 }, { "D100 s'il suivait l'air", {}, 0.004, 0.38, true, 0.06 }, { "autre, juste", { 83, 1.5 }, 0.004, 0.51, true, 0.2 }, { "autre, dur de 30 %", { 108, 5 }, 0.005, 0.5, false, 0.2 }, { "autre, mou de 30 %", { 50, 1 }, 0.004, 0.3, false, 0.2 } };
	const Cycliste cyclistes[] = { { "tranquille, 90 W", 90, 0 }, { "moyen, 160 W", 160, 0 }, { "fort, 270 W", 270, 0 }, { "tient 72 tr/min", 150, 72 }, { "tient 92 tr/min", 180, 92 } };
	for (const Appareil& A : appareils) for (const Cycliste& Q : cyclistes)
	{
		const Bilan b = route(A, Q, true, 13, detail && &A == appareils && (Q.watts == 160 || Q.cadence == 72));
		VRAI(b.bas > 42); VRAI(b.haut < 118); VRAI(b.watts > (Q.cadence ? 0.35 : 0.85) * Q.watts); VRAI(b.allersRetours < 10);
	}
	route(appareils[0], cyclistes[2], false, 11, false);
	// Un appui sur + ou - doit encore se sentir plusieurs minutes plus tard ; moins vers le souple, car le D100 freine toujours un peu en descente
	const double sans = route(appareils[0], cyclistes[1], true, 13, false).moyenne, moins = route(appareils[0], cyclistes[1], true, 13, false, -2).moyenne, plus = route(appareils[0], cyclistes[1], true, 13, false, 2).moyenne;
	VRAI(moins > sans * 1.04); VRAI(plus < sans * 0.92);
	std::printf(fautes ? "%d FAUTES\n" : "tout est juste\n", fautes);
	return fautes;
}
