// Fait tourner les fichiers C++ du jeu Unreal sur des suites de nombres au hasard, et ecrit ce qu'ils rendent.
// Web/essais/banc.mjs refait la meme chose avec le JavaScript et compare. Voir Web/essais/tout.sh.
#include "../../Source/Massif/MsfArret.h"
#include "../../Source/Massif/MsfFtms.h"
#include "../../Source/Massif/MsfGearbox.h"
#include "../../Source/Massif/MsfSeance.h"
#include <cstdio>
#include <string>
#include <vector>
static uint32_t H = 12345;
static double al() { H = H * 1664525u + 1013904223u; return (H >> 8) / 16777216.0; }
static bool Premier = true;
static void dit(double x) { printf("%s%.17g", Premier ? "" : ",", x); Premier = false; }
static void liste(const char* nom) { printf("],\"%s\":[", nom); Premier = true; }

int main()
{
	printf("{\"rien\":[");
	liste("ftms");
	ftms::Manivelle c;
	for (int k = 0; k < 4000; ++k)
	{
		uint8_t b[16]; const int n = 2 + int(al() * 14); for (int i = 0; i < 16; ++i) b[i] = uint8_t(al() * 256);
		b[1] = 0; const ftms::Mesure m = ftms::velo(b, n); dit(m.watts); dit(m.cadence); dit(m.kmh);
		const ftms::Mesure p = ftms::puissance(b, n, c, k * 0.3); dit(p.watts); dit(p.cadence);
		b[0] = 0x23; b[1] = 0x08; dit(ftms::boutons(b, n));
		uint8_t o[7]; ftms::pente(o, al() * 1.2 - 0.6, al() * 0.03, al() * 3); for (int i = 0; i < 7; ++i) dit(o[i]);
	}
	liste("boite");
	{
		boite::Boite B; boite::Jambes J; const boite::Loi vrai; double v = 0, tire = 5, dit_ = 0, t = 0, pente = 0, cible = 0, watts = 160; boite::Frein f;
		for (int k = 0; k < 60 * 900; ++k)
		{
			t = k / 60.0;
			if (k % 600 == 0) { cible = al() * 0.13 - 0.05; watts = 60 + al() * 260; if (al() < 0.15) watts = 0; }
			if (k % 1500 == 700) B.change(al() < 0.5 ? 1 : -1);
			if (k % 9000 == 8000) B.automatique = !B.automatique;
			pente += (cible - pente) * 0.01;
			for (int i = 0; i < 2; ++i)
			{
				const double tr = v / 5 * 60, w = tr * 3.14159265358979323846 / 30, couple = t < 5 || watts <= 0 ? 0 : tr < 40 ? 32 : std::min(watts / w, 62.0) * std::clamp((125 - tr) / 18, 0.0, 1.0);
				tire += (vrai.force(f, v) - tire) * 0.01; v = std::max(0.0, v + (couple * 6.283185307179586 / 5 - tire) / 15.5 / 120);
			}
			if (t - dit_ > 0.27) { dit_ = t; J.mesure(t, v * 3.6, tire * v); }
			f = B.pas(1 / 60.0, J.tournent ? tire * v : 0, J.cadence, v, J.developpement, pente);
			if (k % 97 == 0) { dit(v); dit(J.cadence); dit(J.tournent); dit(B.vitesse); dit(B.effort); dit(B.gout); dit(B.loi.masse); dit(B.loi.frottement); dit(B.loi.obei); dit(f.pente); dit(f.air); }
		}
	}
	liste("arret");
	{
		arret::Cycliste C; C.enPlace(); double v = 0; bool pousse = false; double g = 0;
		for (int k = 0; k < 60 * 600; ++k)
		{
			if (k % 240 == 0) { pousse = al() < 0.6; g = al() * 0.1 - 0.04; }
			if (C.roule()) v = std::max(0.0, v + (pousse ? 0.9 - v * 0.09 : -0.7) / 60);
			v = C.pas(1 / 60.0, v, pousse, 70 + 20 * g, g);
			if (k % 13 == 0) { dit(v); dit(int(C.etat)); dit(C.geste); dit(C.redresse); dit(C.tour); dit(C.allure); }
		}
	}
	liste("seance");
	std::string texte;
	{
		seance::Journal L; seance::Instant e{}; bool roule = false; double v = 0, x = 0, y = 0;
		for (int k = 0; k < 60 * 700; ++k)
		{
			if (k % 1800 == 0) roule = al() < 0.75;
			const double dt = 1 / 60.0; v = roule ? 4 + al() * 6 : 0; e.dist += v * dt; e.monte += v * dt * 0.02; e.alt = 20 + e.monte; x += v * dt * 0.8; y -= v * dt * 0.6; e.x = x; e.y = y; e.v = v; e.watts = roule ? 100 + al() * 200 : 0; e.cadence = k % 3000 < 1500 ? 60 + al() * 40 : -1; e.place = e.dist;
			if (!L.points.empty() || roule) L.pas(dt, roule, k > 6000, e);
		}
		L.ferme(e);
		const auto b = L.bilan();
		for (double q : { b.km, b.roule, b.monte, b.watts, b.pointe, b.kmh, b.kmhMax, b.kcal, b.haut, double(L.points.size()), L.vrai, L.t }) dit(q);
		texte = seance::tcx(L, 1766518331.25);
	}
	printf("],\"textes\":[");
	for (const char* s : { "" }) printf("\"%s\"", s);
	for (double s : { 0.4, 59.9, 61.0, 3599.0, 3600.0, 3661.5, 36000.0 }) printf(",\"%s\"", seance::duree(s).c_str());
	for (double q : { 0.0, 1.25, 12.349, 190.49 }) printf(",\"%s\",\"%s\"", seance::nombre(q, 1).c_str(), seance::nombre(q, 0).c_str());
	for (double q : { 1.0, 6.6, 6.75, 13.6, 21.0 }) { seance::Bilan b; b.km = q; b.haut = q < 3 ? 100 : 40; printf(",\"%s\"", seance::titre(b, 6719.8).c_str()); }
	{ seance::Bilan b; b.km = 2; b.haut = 50; printf(",\"%s\"", seance::titre(b, 6719.8).c_str()); }
	printf("],\"tcx\":\"");
	for (char q : texte) { if (q == '"') printf("\\\""); else if (q == '\n') printf("\\n"); else putchar(q); }
	printf("\"}\n");
}
