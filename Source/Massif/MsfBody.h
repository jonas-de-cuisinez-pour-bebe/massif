#pragma once
// Corps humains de Massif : un seul volume continu par personnage (champ de distance), puis un maillage lisse.
// Fichier independant d'Unreal, pour pouvoir regarder les silhouettes sans lancer le moteur. Cotes en cm, X devant, Y a droite, Z en haut.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace corps
{
struct V3
{
	float x = 0, y = 0, z = 0;
	V3() {}
	V3(double a, double b, double c) : x(float(a)), y(float(b)), z(float(c)) {}
};
inline V3 operator+(V3 a, V3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline V3 operator-(V3 a, V3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline V3 operator*(V3 a, double k) { return V3(a.x * k, a.y * k, a.z * k); }
inline V3 operator-(V3 a) { return V3(-a.x, -a.y, -a.z); }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) { const float l = len(a); return l > 1e-6f ? a * (1.0 / l) : V3(0, 0, 1); }
inline V3 mix(V3 a, V3 b, double t) { return a + (b - a) * t; }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
inline float sat(float a) { return std::min(1.f, std::max(0.f, a)); }
inline float smooth(float a, float b, float x) { const float t = sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }
constexpr double DEG = 0.017453292519943295;

struct M3
{
	V3 f = V3(1, 0, 0), r = V3(0, 1, 0), u = V3(0, 0, 1);
	V3 at(double a, double b, double c) const { return f * a + r * b + u * c; }
	V3 in(V3 p) const { return V3(dot(p, f), dot(p, r), dot(p, u)); }
};
/** Repere : lacet vers la droite, tangage vers l'avant, roulis vers la droite (degres). */
inline M3 rot(double yaw, double pitch = 0, double roll = 0)
{
	M3 m;
	auto turn = [&](V3 axis, double a)
	{
		const double c = std::cos(a * DEG), s = std::sin(a * DEG);
		auto q = [&](V3 v) { return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1 - c)); };
		m.f = q(m.f); m.r = q(m.r); m.u = q(m.u);
	};
	turn(V3(0, 0, 1), yaw);
	turn(m.r, pitch);
	turn(m.f, -roll);
	return m;
}
/** Repere dont l'avant est f et le haut le plus proche possible de u. */
inline M3 face(V3 f, V3 u) { M3 m; m.f = norm(f); m.r = norm(cross(u, m.f)); m.u = cross(m.f, m.r); return m; }
/** Repere dont le haut est u et l'avant le plus proche possible de f. */
inline M3 stem(V3 u, V3 f) { M3 m; m.u = norm(u); m.r = norm(cross(m.u, f)); m.f = cross(m.r, m.u); return m; }

/** Matieres du corps, pour le grain pose par le materiau. */
enum Matiere { LISSE, PEAU, TISSU, CHEVEUX };
struct V2 { float x = 0, y = 0; };
struct C4 { float r = 0, g = 0, b = 0, a = 0.6f; int m = LISSE; };
inline C4 hex(uint32_t h, double rough = 0.6)
{
	auto l = [](uint32_t v) { const double c = v / 255.0; return float(c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4)); };
	C4 c; c.r = l((h >> 16) & 255); c.g = l((h >> 8) & 255); c.b = l(h & 255); c.a = float(rough); return c;
}
inline C4 en(C4 c, Matiere m) { c.m = m; return c; }
inline C4 mul(C4 c, double k) { c.r *= float(k); c.g *= float(k); c.b *= float(k); return c; }

enum Tenue { MAILLOT, SPORT, BAIN_H, VELO, COURSE_H, COURSE_F, ETE_F, ETE_H, BIKINI };
enum Coiffure { COURT, QUEUE, LONGS, AFRO, CHIGNON, CASQUE, CARRE };

struct Look
{
	bool femme = true;
	double taille = 1;
	Tenue tenue = MAILLOT;
	Coiffure coiffure = QUEUE;
	int motif = 0;
	bool lunettes = false, bandeau = false, pieds_nus = true, gants = false;
	int barbe = 0; // 1 moustache, 2 barbe
	uint32_t peau = 0xC98E6B, cheveux = 0x3A2418, c1 = 0xC8450F, c2 = 0xE3A72F, c3 = 0xF4E9D5, c4 = 0x1F6F78, chaussure = 0xF4E9D5;
};

struct Pose
{
	V3 bassin;                 // milieu des deux hanches
	M3 fb, ft, fh;             // reperes du bassin, du thorax et de la tete
	V3 main[2], coude[2];      // poignet vise, direction du coude (0 = gauche, 1 = droite)
	M3 fm[2];                  // f = doigts, u = dos de la main
	double poing[2] = { 0.15, 0.15 };
	bool barre = false;        // les deux mains tiennent la barre posee sur les trapezes : leur hauteur se deduit du dos
	V3 cheville[2], genou[2];  // cheville visee, direction du genou
	M3 fp[2];                  // f = pointe du pied, u = dessus du pied
};

struct Prop
{
	float hip, tronc, epaule, hanche, bras, avbras, cuisse, tibia, cheville;
	float k;       // masse des bras et des epaules
	float cou, tete;
};
inline Prop prop(const Look& l)
{
	Prop p = l.femme ? Prop{ 87, 55.5f, 13.5f, 8.6f, 28, 24, 41, 38, 8, 0.86f, 4.35f, 1.f } : Prop{ 94.5f, 60, 17.0f, 8.7f, 30.5f, 26.5f, 44, 42, 8.5f, 1.16f, 5.6f, 1.06f };
	const float s = float(l.taille);
	p.hip *= s; p.tronc *= s; p.epaule *= s; p.hanche *= s; p.bras *= s; p.avbras *= s; p.cuisse *= s; p.tibia *= s; p.cheville *= s;
	return p;
}

/** Debout, detendu. Toutes les autres poses partent de la. */
inline Pose debout(const Look& l)
{
	const Prop p = prop(l);
	Pose q;
	q.bassin = V3(0, 0, p.hip - 0.6);
	q.fb = rot(0, 4); q.ft = rot(0, -3); q.fh = rot(0, 3);
	for (int i = 0; i < 2; ++i)
	{
		const double s = i ? 1 : -1;
		q.main[i] = V3(4.5, s * (p.epaule + (l.femme ? 7.5 : 9)), p.hip - 4);
		q.coude[i] = V3(-1, s * 0.55, 0);
		q.fm[i] = face(V3(0.22, -s * 0.06, -1), V3(0.25, s, 0));
		q.cheville[i] = V3(-1, s * 8.2, p.cheville);
		q.genou[i] = V3(1, s * 0.16, 0);
		q.fp[i] = rot(s * 9);
	}
	return q;
}

/** Chaine a deux os : place l'articulation du milieu. */
inline V3 ik(V3 a, V3& c, double l1, double l2, V3 pole)
{
	V3 d = c - a;
	double L = len(d);
	const V3 u = norm(d);
	const double m = (l1 + l2) * 0.9985;
	if (L > m) { L = m; c = a + u * L; }
	L = std::max(L, std::fabs(l1 - l2) + 0.5);
	const double x = (l1 * l1 - l2 * l2 + L * L) / (2 * L), h = std::sqrt(std::max(0.0, l1 * l1 - x * x));
	return a + u * x + norm(pole - u * dot(pole, u)) * h;
}

enum Part { TRONC, FESSE, BUSTE, COU, TETE, LEVRE, BRAS, AVBRAS, MAIN, CUISSE, TIBIA, PIED, CHEVEU, LIEN, BASKET, SEMELLE, COQUE, SHORT, BARBE };

struct Prim
{
	int type = 0;              // 0 cone arrondi, 1 ellipsoide, 2 cone coupe net au bout
	V3 a, b; float ra = 0, rb = 0;
	M3 m; V3 r;
	float k = 3; int part = 0, cote = 0; bool creux = false;
};

inline float smin(float a, float b, float k) { if (k <= 0) return std::min(a, b); const float h = std::max(k - std::fabs(a - b), 0.f) / k; return std::min(a, b) - h * h * k * 0.25f; }

struct Mesh
{
	std::vector<V3> p, n;
	std::vector<C4> c;
	std::vector<V2> uv;  // grain : tour du membre et longueur, en carreaux de 8 cm
	std::vector<int> t;
	std::vector<int> tp; // partie du corps de chaque triangle (cote dans les bits hauts), -1 pour les accessoires
	std::vector<int> pp; // et de chaque sommet, la meme pour tous les coins d'un meme point ; rempli par Allege
	int partie = -1;
	void tri(int a, int b, int d) { t.push_back(a); t.push_back(b); t.push_back(d); tp.push_back(partie); }
	int add(V3 q, V3 m, C4 k) { p.push_back(q); n.push_back(m); c.push_back(k); uv.push_back(V2()); return int(p.size()) - 1; }
	void ball(V3 o, const M3& m, V3 r, C4 k, int ns = 14, int nr = 9)
	{
		const int b = int(p.size());
		for (int i = 0; i <= nr; ++i)
			for (int j = 0; j <= ns; ++j)
			{
				const double v = 3.14159265 * i / nr, w = 6.2831853 * j / ns;
				const V3 d(std::sin(v) * std::cos(w), std::sin(v) * std::sin(w), std::cos(v));
				add(o + m.at(d.x * r.x, d.y * r.y, d.z * r.z), norm(m.at(d.x / r.x, d.y / r.y, d.z / r.z)), k);
			}
		for (int i = 0; i < nr; ++i) for (int j = 0; j < ns; ++j) { const int q = b + i * (ns + 1) + j; tri(q, q + 1, q + ns + 2); tri(q, q + ns + 2, q + ns + 1); }
	}
	void tube(const std::vector<V3>& q, double r0, double r1, C4 k, int ns = 7)
	{
		const int b = int(p.size()), m = int(q.size());
		for (int i = 0; i < m; ++i)
		{
			const V3 d = norm(q[std::min(i + 1, m - 1)] - q[std::max(i - 1, 0)]), s = norm(cross(std::fabs(d.z) > 0.9 ? V3(1, 0, 0) : V3(0, 0, 1), d)), w = cross(d, s);
			for (int j = 0; j <= ns; ++j) { const double u = 6.2831853 * j / ns; const V3 o = s * std::cos(u) + w * std::sin(u); add(q[i] + o * mixf(float(r0), float(r1), float(i) / (m - 1)), o, k); }
		}
		for (int i = 0; i + 1 < m; ++i) for (int j = 0; j < ns; ++j) { const int q0 = b + i * (ns + 1) + j; tri(q0, q0 + 1, q0 + ns + 2); tri(q0, q0 + ns + 2, q0 + ns + 1); }
	}
};

/** Reperes d'un point du corps, pour tailler les vetements. */
struct Loc
{
	int part = 0, cote = 1;
	float t = 0, x = 0, y = 0; // hauteur dans le tronc (0 hanches, 1 base du cou), avant, cote
	float s = 0;               // le long du membre : 0 a 1 premier segment, 1 a 2 second
	float ext = 0;             // 1 sur la face externe du membre
	float dev = 0;             // 1 sur sa face avant
	V3 o;                      // point dans l'espace
};

class Corps
{
public:
	Look l; Pose q; Prop p;
	V3 S[2], E[2], W[2], H[2], K[2], A[2], N, crane, T;
	Mesh out;

	Corps(const Look& look, const Pose& pose) : l(look), q(pose), p(prop(look)) { squelette(); }

	void construire(double qualite)
	{
		corps(qualite); tete(qualite); mains(qualite); pieds(qualite); cheveux(qualite);
		if (l.tenue == BAIN_H || l.tenue == COURSE_H || l.tenue == ETE_H) shorts(qualite);
		if (l.tenue == ETE_F) jupe(qualite);
		if (l.tenue == ETE_H) chemise(qualite);
	}

	/** Un os et la chair qu'il porte : axe a-b, rayons, origine et repere. */
	struct Os { V3 a, b; float ra = 0, rb = 0; V3 o; M3 m; };
	static constexpr int NOS = 15; // bassin, thorax, tete, puis par cote : bras, avant-bras, main, cuisse, tibia, pied
	void ossature(Os* os) const
	{
		const double k = l.taille;
		auto pose = [&](int i, V3 a, V3 b, double ra, double rb, V3 o, const M3& m) { os[i] = { a, b, float(ra * k), float(rb * k), o, m }; };
		pose(0, q.bassin - q.fb.u * (4 * k), q.bassin + q.fb.u * (0.40 * p.tronc), 12, 11, q.bassin, q.fb);
		pose(1, N - q.ft.u * (0.45 * p.tronc), N - q.ft.u * (6 * k), 11.5, 12, N, q.ft);
		pose(2, N + q.ft.u * (3 * k), T, 5, 10, T, q.fh);
		auto membre = [&](int i, V3 a, V3 b, V3 c, V3 pole, double r0, double r1, double r2)
		{
			const V3 cote = norm(cross(c - a, pole));
			auto repere = [&](V3 axe) { M3 m; m.u = norm(axe); m.f = norm(cross(cote, m.u)); m.r = cross(m.u, m.f); return m; };
			pose(i, a, b, r0, r1, a, repere(b - a)); pose(i + 1, b, c, r1, r2, b, repere(c - b));
		};
		for (int s = 0; s < 2; ++s)
		{
			const int i = 3 + s * 6;
			membre(i, S[s], E[s], W[s], q.coude[s], 5.2, 4.0, 2.8);
			pose(i + 2, W[s] + q.fm[s].f * (2 * k), W[s] + q.fm[s].f * (14 * k), 3.2, 2.6, W[s], q.fm[s]);
			membre(i + 3, H[s], K[s], A[s], q.genou[s], 8.5, 5.8, 4.0);
			pose(i + 5, A[s] - q.fp[s].f * (3 * k) - q.fp[s].u * (4 * k), A[s] + q.fp[s].f * (13 * k) - q.fp[s].u * (5 * k), 4.4, 3.4, A[s], q.fp[s]);
		}
	}
	/** Un bras ou une jambe va de x a y par le plus court chemin : sa torsion autour de l'os reste moderee, sinon la chair s'etrangle en route. */
	static void accorde(const Os* x, Os* y)
	{
		for (int i = 3; i < NOS; ++i)
		{
			if (i % 3 == 2) continue; // mains et pieds ont leur propre repere
			const V3 u0 = x[i].m.u, u1 = y[i].m.u, w = cross(u0, u1);
			const double c = dot(u0, u1), k = 1 / std::max(0.05, 1 + c);
			auto tourne = [&](V3 v) { return v * c + cross(w, v) + w * (dot(w, v) * k); };
			const V3 f = norm(tourne(x[i].m.f)), r = cross(u1, f);
			double t = std::atan2(dot(y[i].m.f, r), dot(y[i].m.f, f));
			const double a = std::fabs(t), lim = 0.6;
			if (a > lim) t = (t > 0 ? 1 : -1) * lim * std::max(0.0, 1 - (a - lim) / (3.1416 - lim));
			y[i].m.f = f * std::cos(t) + r * std::sin(t); y[i].m.r = cross(u1, y[i].m.f);
		}
	}
	/** De combien se deplace un point du corps quand les os passent de x a y. La partie du corps (code) designe l'os ; ses voisins se fondent autour de leur articulation. */
	static V3 suit(const Os* x, const Os* y, V3 o, int code)
	{
		static constexpr int PERE[NOS] = { -1, 0, 1, 1, 3, 4, 0, 6, 7, 1, 9, 10, 0, 12, 13 };
		static constexpr float PORTEE[6] = { 11, 8, 6, 15, 11, 8 }; // de l'epaule, du coude, du poignet, de la hanche, du genou, de la cheville
		const int part = code < 0 ? -1 : code & 255, m = 6 * (code >> 8 & 1);
		const bool jupe = part == SHORT;
		unsigned bon = 4; // la tete et les cheveux
		switch (part)
		{
		case -1: bon = 0x7FFF; break;
		case TRONC: case BUSTE: bon = 1 | 2; break;
		case COU: bon = 2 | 4; break;
		case FESSE: bon = 1 | 64u << m; break;
		case SHORT: bon = 1 | 64 | 4096; break;
		case BRAS: bon = 8u << m; break;
		case AVBRAS: bon = 16u << m; break;
		case MAIN: bon = 32u << m; break;
		case CUISSE: bon = 64u << m; break;
		case TIBIA: bon = 128u << m; break;
		case PIED: case BASKET: case SEMELLE: bon = 256u << m; break;
		default: break;
		}
		float d[NOS];
		int n = -1;
		for (int i = 0; i < NOS; ++i)
		{
			const V3 ab = x[i].b - x[i].a;
			const float t = sat(dot(o - x[i].a, ab) / std::max(1e-3f, dot(ab, ab)));
			d[i] = len(o - mix(x[i].a, x[i].b, t)) - mixf(x[i].ra, x[i].rb, t);
			if ((bon >> i & 1) && (n < 0 || d[i] < d[n])) n = i;
		}
		V3 s;
		float w = 0;
		for (int i = 0; i < NOS; ++i)
		{
			const bool voisin = PERE[i] == n || PERE[n] == i;
			if (i != n && !voisin && !(jupe && (i == 6 || i == 12) && (n == 6 || n == 12))) continue;
			float e = i == n ? 1.f : std::min(1.3f, 1 - (d[i] - d[n]) / 5.f);
			const int enfant = PERE[i] == n ? i : n;
			if (i != n && voisin && enfant > 2 && !jupe) { const float r = PORTEE[(enfant - 3) % 6]; e *= 1 - smooth(r, 2 * r, len(o - x[enfant].o)); }
			if (e <= 0) continue;
			const V3 v = x[i].m.in(o - x[i].o);
			s = s + (y[i].o + y[i].m.at(v.x, v.y, v.z)) * (e * e); w += e * e;
		}
		return s * (1 / w) - o;
	}

private:
	V3 B[4];
	struct Groupe;
	const Groupe* chair_ = nullptr;
	struct Groupe { std::vector<Prim> v; bool tronc = false; float gonfle = 0, haut = 9, bas = -9; double cell = 1.4; };

	// ------------------------------------------------------------------ squelette
	void squelette()
	{
		const double a = p.tronc;
		N = q.bassin + q.fb.u * (a * 0.40) + norm(q.fb.u + q.ft.u) * (a * 0.20) + q.ft.u * (a * 0.40);
		B[0] = q.bassin; B[1] = q.bassin + q.fb.u * (a * 0.34); B[2] = N - q.ft.u * (a * 0.34); B[3] = N;
		const V3 dc = norm(q.ft.u * 1.1 + q.fh.u);
		crane = N + dc * (7.6 * p.tete) + q.ft.f * 0.8;
		T = crane + q.fh.u * (8.6 * p.tete) + q.fh.f * (1.6 * p.tete);
		for (int i = 0; i < 2; ++i)
		{
			const double s = i ? 1 : -1;
			S[i] = N - q.ft.u * (5.2 * p.k * 0.5 + 2.4) + q.ft.r * (s * p.epaule) - q.ft.f * 1.2;
			// L'omoplate suit le bras : elle monte quand il se leve, avance quand il se tend.
			V3 vise = q.main[i];
			if (q.barre)
			{
				// La barre passe dans le creux des doigts replies, le poignet juste dessous.
				const V3 b = N - q.ft.f * 10.5 - q.ft.u * 2.5;
				const double sm = l.taille * (l.femme ? 0.94 : 1.07);
				vise = V3(b.x, q.main[i].y, b.z) - q.fm[i].f * (7.2 * sm) + q.fm[i].u * (2.4 * sm);
			}
			const V3 d = norm(vise - S[i]);
			const float mt = smooth(-0.1f, 0.95f, dot(d, q.ft.u)), av = sat(dot(d, q.ft.f));
			S[i] = S[i] + q.ft.u * (6.5 * mt) - q.ft.r * (s * (2.6 * mt + 1.0 * av)) + q.ft.f * (3.6 * av);
			W[i] = vise;
			E[i] = ik(S[i], W[i], p.bras, p.avbras, q.coude[i]);
			H[i] = q.bassin + q.fb.r * (s * p.hanche);
			A[i] = q.cheville[i];
			K[i] = ik(H[i], A[i], p.cuisse, p.tibia, q.genou[i]);
		}
	}

	// ------------------------------------------------------------------ tronc : sections en ellipse le long de la colonne
	V3 bez(float t, V3* d = nullptr) const
	{
		const V3 d0 = (B[1] - B[0]) * 3, d1 = (B[3] - B[2]) * 3;
		if (t <= 0) { if (d) *d = d0; return B[0] + d0 * t; }
		if (t >= 1) { if (d) *d = d1; return B[3] + d1 * (t - 1); }
		const float u = 1 - t;
		if (d) *d = (B[1] - B[0]) * (3 * u * u) + (B[2] - B[1]) * (6 * u * t) + (B[3] - B[2]) * (3 * t * t);
		return B[0] * (u * u * u) + B[1] * (3 * u * u * t) + B[2] * (3 * u * t * t) + B[3] * (t * t * t);
	}
	static float table(const float* X, const float* Y, int n, float x)
	{
		if (x <= X[0]) return Y[0];
		if (x >= X[n - 1]) return Y[n - 1];
		int i = 0;
		while (x > X[i + 1]) ++i;
		// Spline monotone de Catmull-Rom sur abscisses irregulieres
		auto m = [&](int j) { return j <= 0 || j >= n - 1 ? 0.f : (Y[j + 1] - Y[j - 1]) / (X[j + 1] - X[j - 1]); };
		const float h = X[i + 1] - X[i], t = (x - X[i]) / h, t2 = t * t, t3 = t2 * t;
		return (2 * t3 - 3 * t2 + 1) * Y[i] + (t3 - 2 * t2 + t) * h * m(i) + (-2 * t3 + 3 * t2) * Y[i + 1] + (t3 - t2) * h * m(i + 1);
	}
	void coord(V3 o, float& t, float& x, float& y) const
	{
		float best = 1e9f;
		t = 0;
		for (int i = -1; i <= 8; ++i) { const float ti = i / 8.f; const float d = len(o - bez(ti)); if (d < best) { best = d; t = ti; } }
		V3 d, c;
		for (int i = 0; i < 4; ++i) { c = bez(t, &d); t = std::min(1.12f, std::max(-0.3f, t + dot(o - c, d) / dot(d, d))); }
		c = bez(t, &d);
		const V3 r0 = norm(mix(q.fb.r, q.ft.r, smooth(0.f, 1.f, t))), f = norm(cross(r0, d)), r = norm(cross(d, f));
		x = dot(o - c, f); y = dot(o - c, r);
	}
	float tronc(V3 o, float gonfle, float haut, float bas = -9) const
	{
		static const float X[14] = { -0.215f, -0.165f, -0.09f, -0.02f, 0.07f, 0.18f, 0.30f, 0.41f, 0.535f, 0.70f, 0.82f, 0.92f, 1.0f, 1.06f };
		static const float FA[14] = { 2.0f, 6.5f, 12.6f, 15.4f, 15.6f, 14.0f, 11.6f, 11.5f, 12.4f, 13.2f, 12.6f, 10.2f, 5.8f, 3.8f }, FF[14] = { 2.0f, 5.0f, 7.2f, 8.4f, 8.9f, 8.6f, 8.0f, 8.3f, 8.8f, 9.0f, 7.8f, 6.0f, 4.6f, 3.6f }, FD[14] = { 2.4f, 5.6f, 7.8f, 8.8f, 8.8f, 7.7f, 7.0f, 7.9f, 9.3f, 10.1f, 9.4f, 7.4f, 5.4f, 4.0f };
		static const float MA[14] = { 2.0f, 6.5f, 12.2f, 14.7f, 15.1f, 14.3f, 13.3f, 13.6f, 14.9f, 16.3f, 15.8f, 12.6f, 7.0f, 4.6f }, MF[14] = { 2.0f, 5.4f, 7.6f, 8.7f, 9.2f, 9.1f, 8.8f, 9.4f, 10.5f, 11.2f, 10.0f, 7.6f, 5.8f, 4.6f }, MD[14] = { 2.4f, 5.8f, 8.2f, 9.0f, 9.0f, 8.2f, 7.9f, 9.0f, 10.8f, 11.9f, 11.2f, 8.9f, 6.4f, 5.0f };
		const V3 mid = (B[0] + B[3]) * 0.5;
		const float loin = len(o - mid) - (p.tronc * 0.62f + 15);
		if (loin > 9) return loin;
		float t, x, y;
		coord(o, t, x, y);
		const float sc = float(l.taille), tt = std::min(1.06f, std::max(-0.215f, t));
		float a = table(X, l.femme ? FA : MA, 14, tt) * sc + gonfle, b = table(X, x > 0 ? (l.femme ? FF : MF) : (l.femme ? FD : MD), 14, tt) * sc + gonfle;
		// Sillons du ventre et du dos : a peine marques, ils accrochent la lumiere.
		const float ay = std::fabs(y) / sc;
		const float sillon = std::exp(-ay * ay / 2.2f) * (x > 0 ? smooth(0.22f, 0.34f, tt) * (1 - smooth(0.60f, 0.72f, tt)) * 0.45f : smooth(0.12f, 0.25f, tt) * (1 - smooth(0.80f, 0.92f, tt)) * 0.9f);
		b -= sillon * sc * (gonfle > 0 ? 0.3f : 1.f);
		if (!l.femme && x > 0 && gonfle <= 0) b -= 0.35f * smooth(0.24f, 0.3f, tt) * (1 - smooth(0.52f, 0.58f, tt)) * std::pow(std::fabs(std::sin((tt - 0.26f) * 38.f)), 6.f) * std::exp(-ay * ay / 40.f);
		const float n = 2.25f, e = std::pow(std::pow(std::fabs(x) / b, n) + std::pow(std::fabs(y) / a, n), 1 / n), rr = std::sqrt(x * x + y * y);
		float d = e < 0.05f ? -std::min(a, b) : rr * (1 - 1 / e);
		const float dz = (t > 1.06f ? t - 1.06f : t < -0.215f ? -0.215f - t : 0.f) * p.tronc;
		if (dz > 0) d = std::sqrt(std::max(d, 0.f) * std::max(d, 0.f) + dz * dz);
		if (haut < 5) d = std::max(d, (t - haut) * p.tronc);
		if (bas > -5) d = std::max(d, (bas - t) * p.tronc);
		return d;
	}

	static float un(const Prim& o, V3 x)
	{
		if (o.type == 1)
		{
			const V3 v = o.m.in(x - o.a), e(v.x / o.r.x, v.y / o.r.y, v.z / o.r.z), g(e.x / o.r.x, e.y / o.r.y, e.z / o.r.z);
			const float k0 = len(e), k1 = len(g);
			return k1 < 1e-6f ? -std::min(o.r.x, std::min(o.r.y, o.r.z)) : k0 * (k0 - 1) / k1;
		}
		const V3 ba = o.b - o.a, pa = x - o.a;
		const float t = sat(dot(pa, ba) / dot(ba, ba)), d = len(pa - ba * t) - mixf(o.ra, o.rb, t);
		return o.type == 2 ? std::max(d, dot(x - o.b, norm(ba))) : d;
	}
	float champ(const Groupe& g, V3 x, int* part = nullptr, int* cote = nullptr) const
	{
		float d = 1e6f, best = 1e6f;
		if (g.tronc) { d = tronc(x, g.gonfle, g.haut, g.bas); best = d; if (part) *part = g.gonfle > 0 ? SHORT : TRONC; }
		for (const Prim& o : g.v)
		{
			const float e = un(o, x);
			if (o.creux) { d = -smin(-d, e, o.k); continue; }
			if (e < best) { best = e; if (part) *part = o.part; if (cote) *cote = o.cote; }
			d = smin(d, e, o.k);
		}
		return d;
	}

	Prim cone(V3 a, V3 b, double ra, double rb, double k, int part, int i = 0) const { Prim o; o.a = a; o.b = b; o.ra = float(ra); o.rb = float(rb); o.k = float(k); o.part = part; o.cote = i; return o; }
	Prim ell(V3 c, const M3& m, V3 r, double k, int part, int i = 0) const { Prim o; o.type = 1; o.a = c; o.m = m; o.r = r; o.k = float(k); o.part = part; o.cote = i; return o; }

	// ------------------------------------------------------------------ corps : tronc, bras, jambes
	Groupe chair() const
	{
		Groupe g;
		g.tronc = true;
		const double s = l.taille, k = p.k * s;
		const bool f = l.femme;
		for (int i = 0; i < 2; ++i)
		{
			const double sd = i ? 1 : -1;
			const V3 dc = norm(K[i] - H[i]), dt = norm(A[i] - K[i]);
			V3 av = q.genou[i] - dc * dot(q.genou[i], dc);
			av = norm(av);
			const V3 lat = norm(cross(dc, av)) * (dot(cross(dc, av), q.fb.r) * sd > 0 ? 1 : -1);
			V3 at = norm(q.genou[i] - dt * dot(q.genou[i], dt)); // avant du tibia
			if (dot(at, av) < 0.f && dot(dc, dt) > 0) at = -at;
			const V3 lt = norm(cross(dt, at)) * (dot(cross(dt, at), lat) > 0 ? 1 : -1);
			const M3 mc = stem(-dc, av), mt = stem(-dt, at);
			const double c = f ? 1 : 1.05;
			// Cuisse : os, quadriceps, ischios, vaste interne au-dessus du genou
			g.v.push_back(cone(H[i] + lat * (0.9 * s) + dc * (2.0 * s), K[i], 8.3 * c * s, 4.7 * c * s, 5.5, CUISSE, i));
			g.v.push_back(ell(mix(H[i], K[i], 0.44) + av * (2.3 * s) + lat * (0.9 * s), mc, V3(5.5, 6.3, 15.5) * (c * s), 4, CUISSE, i));
			g.v.push_back(ell(mix(H[i], K[i], 0.48) - av * (2.3 * s), mc, V3(5.2, 5.7, 14) * (c * s), 4, CUISSE, i));
			g.v.push_back(ell(mix(H[i], K[i], 0.80) + av * (1.8 * s) - lat * (2.2 * s), mc, V3(3.2, 2.9, 6) * (c * s), 2.4, CUISSE, i));
			// Genou et mollet a deux chefs
			g.v.push_back(ell(K[i] + norm(av + at) * (1.3 * s), mt, V3(4.0, 4.1, 5.2) * (c * s), 2.6, CUISSE, i));
			g.v.push_back(cone(K[i] + dt * 1.0, A[i], 4.1 * c * s, 2.7 * c * s, 2.6, TIBIA, i));
			g.v.push_back(ell(mix(K[i], A[i], 0.275) - at * (2.3 * s) - lt * (1.5 * s), mt, V3(3.7, 3.5, 8.8) * (c * s), 2.6, TIBIA, i));
			g.v.push_back(ell(mix(K[i], A[i], 0.25) - at * (2.1 * s) + lt * (1.6 * s), mt, V3(3.5, 3.3, 7.8) * (c * s), 2.6, TIBIA, i));
			g.v.push_back(ell(mix(K[i], A[i], 0.52) - at * (1.3 * s), mt, V3(3.2, 3.6, 9.0) * (c * s), 2.6, TIBIA, i));
			g.v.push_back(ell(mix(K[i], A[i], 0.33) + at * (0.8 * s) + lt * (0.8 * s), mt, V3(3.0, 3.2, 10) * (c * s), 2.6, TIBIA, i));
			// Fessier : tient au bassin et file vers l'arriere de la cuisse
			const V3 fo = q.bassin + q.fb.at(-4.6 * s, sd * 7.5 * s, -2.4 * s);
			g.v.push_back(ell(fo, stem(q.fb.u + dc * -0.25, q.fb.f), V3(7.6, 7.7, 8.8) * (s * (f ? 1 : 0.97)), l.tenue == SPORT || l.tenue == VELO || l.tenue == COURSE_F ? 9 : 4, FESSE, i));

			// Epaule et bras
			const V3 db = norm(E[i] - S[i]), da = norm(W[i] - E[i]);
			const V3 pl = norm(q.coude[i] - db * dot(q.coude[i], db)); // cote du coude = triceps
			const V3 ext = norm(q.ft.r * sd - db * dot(q.ft.r * sd, db));
			const M3 mb = stem(-db, -pl), ma = stem(-da, -pl);
			g.v.push_back(cone(S[i], E[i], 3.6 * k, 2.85 * k, 4.0, BRAS, i));
			g.v.push_back(ell(S[i] + db * (3.2 * s) + ext * (0.5 * s), stem(-db, ext), V3(4.4, 4.2, 7.2) * k, 3.4, BRAS, i));
			g.v.push_back(ell(mix(S[i], E[i], 0.55) - pl * (0.9 * k), mb, V3(2.7, 2.8, 7.2) * k, 2.0, BRAS, i));
			g.v.push_back(ell(mix(S[i], E[i], 0.46) + pl * (1.0 * k), mb, V3(2.6, 2.9, 8.0) * k, 2.0, BRAS, i));
			const double kf = 1 + (p.k - 1) * 0.8;
			g.v.push_back(cone(E[i], W[i], 2.95 * kf * s, 2.1 * kf * s, 2.2, AVBRAS, i));
			g.v.push_back(ell(mix(E[i], W[i], 0.24) + ext * (0.6 * s), ma, V3(3.0, 3.2, 7.2) * (kf * s), 2.2, AVBRAS, i));
			// Trapeze, clavicule, dorsaux
			g.v.push_back(cone(N + q.ft.at(-1.8 * s, sd * 2.0 * s, (f ? 2.2 : 3.6) * s), S[i] + q.ft.at(-1.0 * s, -sd * 2.4 * s, (f ? 0.8 : 1.6) * s), 2.5 * k, 2.3 * k, 4, TRONC, i));
			g.v.push_back(cone(N + q.ft.at(2.6 * s, sd * 1.5 * s, -4.8 * s), S[i] + q.ft.at(1.2 * s, -sd * 1.4 * s, 0), 2.3 * k, 2.7 * k, 4, TRONC, i));
			g.v.push_back(cone(bez(0.80f) + q.ft.at(-4.0 * s, sd * 8.6 * s, 0), mix(S[i], E[i], 0.12), 4.9 * k, 3.3 * k, 4.5, TRONC, i));
			if (f) g.v.push_back(ell(bez(0.715f) + q.ft.at(5.9 * s, sd * 6.5 * s, 0), stem(q.ft.u, q.ft.f + q.ft.r * (sd * 0.22)), V3(5.0, 5.9, 5.8) * s, 4.2, BUSTE, i));
			else
			{
				g.v.push_back(ell(bez(0.735f) + q.ft.at(7.0 * s, sd * 7.6 * s, 0), stem(q.ft.u + q.ft.r * (sd * 0.35), q.ft.f + q.ft.r * (sd * 0.25)), V3(4.9, 8.2, 5.8) * s, 3.6, BUSTE, i));
				g.v.push_back(ell(bez(0.68f) + q.ft.at(-3.0 * s, sd * 10.6 * s, 0), stem(q.ft.u + q.ft.r * (sd * 0.30), q.ft.f), V3(5.4, 5.0, 11.5) * s, 6.5, TRONC, i));
			}
		}
		g.v.push_back(cone(N - q.ft.u * (3 * s), crane + q.fh.u * (2 * s), p.cou * 1.04 * s, p.cou * 0.96 * s, 3.4, COU));
		return g;
	}

	Loc loc(V3 o, int part, int i) const
	{
		Loc r;
		r.part = part; r.cote = i; r.o = o;
		coord(o, r.t, r.x, r.y);
		r.x /= float(l.taille); r.y /= float(l.taille);
		auto membre = [&](V3 a, V3 b, V3 c, V3 lateral)
		{
			const float s1 = dot(o - a, b - a) / dot(b - a, b - a), s2 = dot(o - b, c - b) / dot(c - b, c - b);
			r.s = s1 < 1 && (s2 < 0 || len(o - mix(a, b, sat(s1))) < len(o - mix(b, c, sat(s2)))) ? s1 : 1 + std::max(0.f, s2);
			const V3 ax = r.s < 1 ? norm(b - a) : norm(c - b), ra = o - (r.s < 1 ? a : b), rd = norm(ra - ax * dot(ra, ax));
			const V3 la = norm(lateral - ax * dot(lateral, ax));
			r.ext = dot(rd, la); r.dev = dot(rd, cross(ax, la));
		};
		if (part == CUISSE || part == TIBIA) membre(H[i], K[i], A[i], q.fb.r * (i ? 1 : -1));
		if (part == BRAS || part == AVBRAS) membre(S[i], E[i], W[i], q.ft.r * (i ? 1 : -1));
		return r;
	}
	/** Combien le point est du cote des parties a et b plutot que des autres, en cm : zero sur leur frontiere. */
	float ecart(const Groupe& g, V3 x, int a, int b = -1) const
	{
		float dedans = 1e6f, dehors = g.tronc ? tronc(x, g.gonfle, g.haut, g.bas) : 1e6f;
		for (const Prim& o : g.v) { if (o.creux) continue; const float e = un(o, x); if (o.part == a || o.part == b) dedans = std::min(dedans, e); else dehors = std::min(dehors, e); }
		return dehors - dedans;
	}
	/** Collant ou cuissard : la jambe tant qu'il reste jb cm, le tronc jusqu'a la ceinture. La limite suit le pli de l'aine, assis comme debout. */
	float collant(const Loc& o, float jb, float ceinture) const
	{
		if (bras_(o)) return -4;
		const float f = chair_ ? ecart(*chair_, o.o, CUISSE, TIBIA) : jambe(o) ? 9.f : -9.f;
		return jambe(o) ? std::max(std::min(jb, f), o.s < 0.3f ? ceinture : -4.f) : std::max(ceinture, f);
	}
	static bool jambe(const Loc& o) { return o.part == CUISSE || o.part == TIBIA; }
	static bool bras_(const Loc& o) { return o.part == BRAS || o.part == AVBRAS; }

	// Chaque vetement est un champ signe en cm : positif = tissu. Le maillage est coupe net sur le zero.
	float haut_bretelles(const Loc& o, float dec_av, float dec_dos, float bas, float entre, float large) const
	{
		const float ay = std::fabs(o.y), L = p.tronc / float(l.taille);
		const float dec = (mixf(dec_dos, dec_av, smooth(-3.f, 3.f, o.x)) + 0.0017f * ay * ay - o.t) * L;
		const float emm = (l.femme ? 10.4f : 12.6f) + 26.f * std::max(0.f, 0.76f - o.t) - ay;
		const float g = std::min((o.t - bas) * L, std::max(std::min(dec, emm), std::min(large - std::fabs(ay - entre), 40.f)));
		return bras_(o) ? std::min(g, o.part == AVBRAS ? -4.f : (0.35f - o.s) * p.bras) : g;
	}
	/** Ramene un point de la cuisse la ou il serait debout : la ligne de jambe suit le pli de l'aine sans jamais se dechirer. */
	V3 repos(const Loc& o) const
	{
		const int i = jambe(o) ? o.cote : q.fb.in(o.o - q.bassin).y > 0 ? 1 : 0;
		const V3 d = norm(K[i] - H[i]), bas = q.fb.u * -1, v = o.o - H[i], k = cross(d, bas);
		const float c = dot(d, bas), w = smooth(-7.f, 5.f, dot(v, norm(d + bas)));
		return o.o + (v * c + cross(k, v) + k * (dot(k, v) / std::max(0.05f, 1 + c)) - v) * w;
	}
	/** Echancrure : la ligne de jambe monte jusqu'a la hanche sur le cote et couvre bien l'arriere. */
	float echancrure(const Loc& o) const
	{
		if (bras_(o) || o.part == TIBIA) return -4;
		const float L = p.tronc / float(l.taille), C = p.cuisse / float(l.taille), ta = float(l.taille);
		float t, x, y;
		coord(repos(o), t, x, y);
		const float u = std::min(1.f, std::fabs(y) / (14.5f * ta)), j = (t - (-0.175f + 0.315f * std::pow(u, mixf(3.6f, 1.3f, smooth(-4.f, 4.f, x / ta))))) * L;
		return o.part == CUISSE ? std::min(j, (0.32f - o.s) * C) : j;
	}
	float tissu(const Loc& o, int quoi) const
	{
		const float L = p.tronc / float(l.taille), C = p.cuisse / float(l.taille);
		switch (l.tenue)
		{
		case MAILLOT:
		{
			if (o.part == TIBIA || o.part == AVBRAS) return -4;
			return std::min(bras_(o) ? 40.f : echancrure(o), haut_bretelles(o, 0.735f, 0.50f, -1, 8.4f, 1.5f));
		}
		case BIKINI:
			if (o.part == TIBIA || o.part == AVBRAS) return -4;
			// Deux pieces : une culotte a ceinture sous le nombril, un haut a bretelles et bande de dos.
			return std::max(std::min(echancrure(o), (0.2135f - o.t) * L), jambe(o) ? -4.f : haut_bretelles(o, 0.745f, 0.655f, 0.575f, 8.0f, 1.4f));
		case SPORT:
			if (quoi == 0) return collant(o, (1.84f - o.s) * 38, (0.325f - o.t) * L);
			return jambe(o) ? -4 : haut_bretelles(o, 0.80f, 0.74f, 0.555f, mixf(5.4f, 7.4f, smooth(-4.f, 4.f, o.x)), 1.7f);
		case COURSE_F:
			if (quoi == 0) return collant(o, (0.62f - o.s) * C, (0.30f - o.t) * L);
			return jambe(o) ? -4 : haut_bretelles(o, 0.84f, 0.78f, 0.36f, 7.6f, 2.2f);
		case COURSE_H: return jambe(o) ? -4 : haut_bretelles(o, 0.86f, 0.84f, 0.05f, 9.5f, 2.6f);
		case VELO:
			if (quoi == 0) return collant(o, (0.70f - o.s) * C, (0.13f - o.t) * L);
			// Le maillot est tout ce que le cuissard ne couvre pas : une seule limite pour les deux, jamais de peau entre.
			return jambe(o) ? (o.s < 0.35f ? -tissu(o, 0) : -4.f) : bras_(o) ? (0.66f - o.s) * p.bras : std::min(-tissu(o, 0), (1.02f - o.t) * L);
		case ETE_F: return jambe(o) ? (0.35f - o.s) * C : haut_bretelles(o, 0.80f, 0.64f, -1, 7.4f, 2.0f);
		case ETE_H: return jambe(o) ? -4 : bras_(o) ? (0.48f - o.s) * p.bras : std::min((o.t - 0.02f) * L, (0.95f - o.t) * L);
		default: return -4;
		}
	}
	/** Lignes de couleur dans le tissu : champ continu coupe a plusieurs niveaux. */
	float bande(const Loc& o) const
	{
		const float L = p.tronc / float(l.taille);
		if (l.tenue == MAILLOT)
		{
			if (l.motif == 1) return (o.t - 0.30f) * L * 0.8f + o.y * 0.75f;                                                       // biais
			if (l.motif == 2) return std::sqrt((o.y - 5) * (o.y - 5) + (o.t - 0.20f) * (o.t - 0.20f) * L * L) - 9;                  // soleil sur la hanche
			if (l.motif == 3) return std::fabs(o.y) - 6.5f;                                                                       // panneaux de cote
			return (o.t - 0.52f) * L;                                                                                             // bandes sur la poitrine
		}
		if (l.tenue == BIKINI)
		{
			const bool bas = o.t < 0.4f;
			if (l.motif == 1) return (o.t - (bas ? 0.06f : 0.64f)) * L * 0.8f + (bas ? 1 : -1) * o.y * 0.75f + 2;
			if (l.motif == 2) { const float c = bas ? o.y - 7 : o.y + 6, h = (o.t - (bas ? 0.06f : 0.62f)) * L; return std::sqrt(c * c + h * h) - 3; }
			if (l.motif == 3) return std::fabs(o.y) - 6.5f;
			return (o.t - (bas ? 0.135f : 0.575f)) * L;
		}
		if (l.tenue == ETE_F) return (o.t - 0.29f) * L;
		if (l.tenue == VELO && !jambe(o)) return (o.t - 0.66f) * L;
		const float cote = std::min(2.7f - 2.2f * std::max(0.f, o.t) - std::fabs(o.x + 0.2f), std::fabs(o.y) - 6.f);
		if (jambe(o)) return l.tenue == SPORT ? mixf(cote, (o.ext - 0.93f) * 30, smooth(0.04f, 0.22f, o.s)) : (o.ext - 0.93f - 0.30f * (1 - smooth(0.10f, 0.34f, o.s))) * 30;
		if (l.tenue == SPORT && o.t < 0.4f) return cote;
		return (o.t - 0.62f) * L;
	}
	/** Du cote du bras (positif) ou du tronc, en cm : la couture de l'emmanchure. */
	float manche(const Loc& o) const { return chair_ ? ecart(*chair_, o.o, BRAS, AVBRAS) : bras_(o) ? 9.f : -9.f; }
	C4 rayure(float b, const float* nv, const uint32_t* co, int n, double rough) const { int i = 0; while (i < n && b > nv[i]) ++i; return hex(co[i], rough); }
	C4 teinte(const Loc& o) const { C4 c = teinte_(o); if (c.m == LISSE) c.m = TISSU; return c; }
	C4 teinte_(const Loc& o) const
	{
		const float b = bande(o);
		if (tissu(o, 0) > 0)
		{
			if (l.tenue == MAILLOT || l.tenue == BIKINI)
			{
				if (l.motif == 3) return hex(b > 0 ? l.c2 : l.c1, 0.55);
				const float nv[6] = { 0, 2.2f, 4.4f, 6.6f, 8.8f, 60 };
				const uint32_t co[7] = { l.c1, l.c3, l.c2, l.c3, l.c4, l.c1, l.c1 };
				return rayure(b, nv, co, 6, 0.5);
			}
			if (l.tenue == ETE_F) return hex(b > 0 && b < 3.6f ? l.c2 : l.c1, 0.8);
			if (l.tenue == ETE_H) return hex(l.c1, 0.8);
			if (l.tenue == COURSE_H) { const float nv[3] = { 0, 2.6f, 5.2f }; const uint32_t co[4] = { l.c1, l.c3, l.c2, l.c1 }; return rayure(b, nv, co, 3, 0.75); }
			if (!jambe(o) && l.tenue == SPORT && o.t > 0.275f) return hex(l.c3, 0.6);
			if ((jambe(o) || l.tenue == SPORT) && b > 0) return hex(l.tenue == VELO ? l.c1 : l.c2, 0.6);
			return hex(l.tenue == VELO ? 0x231A17 : l.c1, 0.55);
		}
		if (tissu(o, 1) > 0)
		{
			if (l.tenue == VELO)
			{
				if (manche(o) > 0) return hex(o.s > 0.52f && bras_(o) ? l.c2 : l.c1, 0.6);
				const float nv[6] = { -9, -6, -3, 0, 3, 6 };
				const uint32_t co[7] = { l.c1, l.c3, l.c2, l.c4, l.c2, l.c3, l.c1 };
				return rayure(b, nv, co, 6, 0.6);
			}
			if (l.tenue == SPORT && o.t < 0.60f) return hex(l.c3, 0.6);
			return hex(l.tenue == SPORT ? l.c1 : l.c2, 0.6);
		}
		// Chaussettes du coureur et du cycliste
		if (jambe(o) && !l.pieds_nus && o.s > 1.66f) return hex(o.s > 1.70f && o.s < 1.755f ? l.c1 : 0xF6EFDF, 0.85);
		return en(hex(l.peau, 0.58), PEAU);
	}

	void corps(double qu)
	{
		Groupe g = chair();
		chair_ = &g;
		g.cell = 1.45 * qu;
		std::vector<std::function<float(const Loc&)>> coupes;
		coupes.push_back([this](const Loc& o) { return tissu(o, 0); });
		if (l.tenue == SPORT || l.tenue == COURSE_F) coupes.push_back([this](const Loc& o) { return tissu(o, 1); });
		if (l.tenue == VELO)
		{
			coupes.push_back([this](const Loc& o) { return jambe(o) ? -9.f : manche(o); });
			coupes.push_back([this](const Loc& o) { return jambe(o) ? 9.f : bras_(o) ? (0.66f - o.s) * p.bras : (1.02f - o.t) * p.tronc; });
			coupes.push_back([this](const Loc& o) { return bras_(o) ? (o.s - 0.52f) * p.bras : -9.f; });
		}
		auto niveau = [&](float n) { coupes.push_back([this, n](const Loc& o) { return bande(o) - n; }); };
		if (l.tenue == MAILLOT || l.tenue == BIKINI) { niveau(0); if (l.motif != 3) for (float n : { 2.2f, 4.4f, 6.6f, 8.8f }) niveau(n); }
		if (l.tenue == VELO) for (float n : { -9.f, -6.f, -3.f, 0.f, 3.f, 6.f }) niveau(n);
		if (l.tenue == SPORT || l.tenue == COURSE_F) niveau(0);
		if (l.tenue == COURSE_H) for (float n : { 0.f, 2.6f, 5.2f }) niveau(n);
		if (l.tenue == ETE_F) { niveau(0); niveau(3.6f); }
		if (l.tenue == SPORT) { coupes.push_back([this](const Loc& o) { return jambe(o) ? -1.f : (o.t - 0.275f) * 56; }); coupes.push_back([this](const Loc& o) { return jambe(o) ? -1.f : (o.t - 0.60f) * 56; }); }
		if (!l.pieds_nus) for (float n : { 1.66f, 1.70f, 1.755f }) coupes.push_back([this, n](const Loc& o) { return jambe(o) ? (o.s - n) * 38 : -1.f; });
		mailler(g, coupes, [this](const Loc& o, V3) { return teinte(o); });
		chair_ = nullptr;
	}

	// ------------------------------------------------------------------ tete et visage
	V3 tt(double x, double y, double z) const { return T + q.fh.at(x * p.tete * l.taille, y * p.tete * l.taille, z * p.tete * l.taille); }
	V3 rt(double x, double y, double z) const { return V3(x, y, z) * (p.tete * l.taille); }
	void tete(double qu)
	{
		Groupe g;
		g.cell = 0.78 * qu;
		const M3& m = q.fh;
		const double u = p.tete * l.taille, j = l.femme ? 1 : 1.16;
		g.v.push_back(ell(tt(-1.0, 0, 3.0), m, rt(9.1, 7.0, 8.2), 0, TETE));
		g.v.push_back(ell(tt(1.9, 0, -2.4), m, rt(6.5, 5.5 * (l.femme ? 1 : 1.04), 7.3), 3.4, TETE));
		for (int s = -1; s <= 1; s += 2)
		{
			g.v.push_back(cone(tt(-1.2, s * 4.35 * j, -4.8), tt(5.5, s * 1.25 * j, -9.0), 1.45 * j * u, 1.35 * j * u, 2.4, TETE));
			g.v.push_back(ell(tt(4.9, s * 3.9, -1.7), m, rt(2.4, 1.9, 1.5), 1.8, TETE));
			g.v.push_back(ell(tt(-0.8, s * 7.0, -0.8), stem(m.u - m.f * 0.25, m.f), rt(1.7, 0.75, 2.8), 0.9, TETE));
		}
		g.v.push_back(ell(tt(6.7, 0, -9.0), m, rt(1.7, 1.8 * j, 1.4 * j), 1.8, TETE));
		g.v.push_back(ell(tt(7.0, 0, 2.0), m, rt(1.6, 4.7, 1.1 * j), 1.8, TETE));
		for (int s = -1; s <= 1; s += 2) { Prim o = ell(tt(9.5, s * 3.0, 0.1), m, rt(1.9, 1.8, 1.25), 1.2, TETE); o.creux = true; g.v.push_back(o); }
		g.v.push_back(cone(tt(8.0, 0, 0.6), tt(9.7, 0, -2.7), 0.62 * u, 0.98 * j * u, 1.1, TETE));
		for (int s = -1; s <= 1; s += 2) g.v.push_back(ell(tt(8.7, s * 0.95, -3.0), m, rt(0.95, 0.75, 0.62), 0.8, TETE));
		g.v.push_back(ell(tt(7.55, 0, -5.2), m, rt(0.95, 2.5, 0.50), 0.8, TETE));
		g.v.push_back(ell(tt(7.40, 0, -5.98), m, rt(1.0, 2.1, 0.60), 0.8, TETE));
		g.v.push_back(cone(N - q.ft.u * 1.0, crane + q.fh.u * 2.5, p.cou * 1.04 * l.taille, p.cou * 0.96 * l.taille, 2.4, COU));
		if (l.barbe == 2) for (int s = -1; s <= 1; s += 2) { g.v.push_back(cone(tt(-0.6, s * 5.6, -4.6), tt(6.6, s * 1.4, -9.6), 1.9 * u, 2.2 * u, 1.2, BARBE)); }
		auto bouche = [this](const Loc& o)
		{
			const V3 v = q.fh.in(o.o - T) * (1 / (p.tete * l.taille));
			if (v.x < 4) return -1.f;
			const float y = std::fabs(v.y), z = v.z + 5.62f - 0.055f * y * y, e = 1 - y * y / 5.6f;
			return std::min((z > 0 ? 0.56f * e + 0.08f * std::min(y, 0.8f) - z : 0.68f * e + z), 2.15f - y);
		};
		mailler(g, { bouche, [this, &g](const Loc& o) { return l.barbe == 2 ? ecart(g, o.o, BARBE) : -1.f; } }, [this, bouche](const Loc& o, V3)
		{
			C4 c = en(hex(l.peau, 0.55), PEAU);
			if (o.part == BARBE) return en(hex(l.cheveux, 0.8), CHEVEUX);
			if (bouche(o) > 0)
			{
				const C4 r = hex(0xB03A34, 0.4);
				const float w = l.femme ? 0.62f : 0.30f;
				c.r = mixf(c.r, r.r, w); c.g = mixf(c.g, r.g, w); c.b = mixf(c.b, r.b, w); c.a = 0.42f;
			}
			return c;
		});
		// Trait des levres : un filet continu pose sur la peau
		{
			std::vector<V3> trait;
			for (int i = -5; i <= 5; ++i)
			{
				const double y = i * 0.36, z = -5.62 + 0.055 * y * y;
				double a = 5, b = 12;
				const bool dehors = champ(g, tt(b, y, z)) > 0;
				for (int k = 0; k < 14; ++k) { const double c = (a + b) * 0.5; if ((champ(g, tt(c, y, z)) > 0) == dehors) b = c; else a = c; }
				trait.push_back(tt(a + 0.05, y, z));
			}
			out.tube(trait, 0.13 * u, 0.13 * u, mul(hex(l.peau, 0.5), 0.22), 6);
		}
		// Yeux, sourcils, lunettes
		const C4 poil = mul(hex(l.cheveux, 0.7), 0.8);
		for (int s = -1; s <= 1; s += 2)
		{
			const M3 my = face(m.f + m.r * (s * 0.16), m.u);
			if (!l.lunettes)
			{
				// Grand iris sombre, blanc discret, paupiere epaisse : le regard reste calme et lisible de loin.
				out.ball(tt(7.15, s * 3.02, 0.0), my, rt(0.95, 1.20, 0.52), hex(0xD8CABA, 0.35), 14, 8);
				out.ball(tt(7.84, s * 2.98, 0.04), my, rt(0.36, 0.74, 0.56), hex(0x2A1810, 0.2), 14, 8);
				out.tube({ tt(7.62, s * 1.70, 0.22), tt(8.17, s * 2.4, 0.50), tt(8.19, s * 3.2, 0.54), tt(7.35, s * 4.5, 0.30) }, 0.27 * u, 0.19 * u, hex(0x1E1310, 0.6), 7);
			}
			out.tube({ tt(8.85, s * 1.35, 2.12), tt(8.95, s * 2.3, 2.42), tt(8.6, s * 3.4, 2.5), tt(7.3, s * 4.8, 1.92) }, (l.femme ? 0.27 : 0.36) * u, 0.16 * u, poil, 6);
			if (l.lunettes)
			{
				out.ball(tt(8.75, s * 3.35, -0.25), my, rt(0.55, 3.15, 2.65), hex(0x2B1A12, 0.12), 20, 10);
				std::vector<V3> an;
				for (int i = 0; i <= 18; ++i) { const double w = i * 6.2831853 / 18; an.push_back(tt(8.8, s * 3.35, -0.25) + my.at(0, std::cos(w) * 3.2 * u, std::sin(w) * 2.7 * u)); }
				out.tube(an, 0.32 * u, 0.32 * u, hex(l.c2, 0.3), 6);
				out.tube({ tt(8.0, s * 6.4, 0.5), tt(3, s * 7.5, 0.7), tt(-1.6, s * 7.6, 0.4) }, 0.26 * u, 0.26 * u, hex(l.c2, 0.3), 5);
			}
		}
		if (l.lunettes) out.tube({ tt(9.1, -0.9, 0.5), tt(9.5, 0, 0.75), tt(9.1, 0.9, 0.5) }, 0.28 * u, 0.28 * u, hex(l.c2, 0.3), 5);
		if (l.barbe == 1) for (int s = -1; s <= 1; s += 2) out.ball(tt(8.55, s * 1.25, -4.25), stem(m.u + m.r * (s * 0.35), m.f), rt(0.75, 1.75, 0.62), poil, 12, 8);
	}

	/** Aerations du casque : quatre fentes effilees, de l'avant a l'arriere. Positif dedans. */
	static float ouie(V3 v)
	{
		const float a = std::fabs(v.y), pointe = 0.75f * std::sqrt(std::max(0.f, 1 - (v.x + 1.2f) * (v.x + 1.2f) / 92.f));
		return std::min(v.z - 5.f, std::max(pointe - std::fabs(a - 2.1f), pointe * 0.9f - std::fabs(a - 5.1f)));
	}
	float meche(V3 v) const { return l.coiffure == LONGS || l.coiffure == CARRE ? std::atan2(v.y, v.x + 1.f) * 46.f : std::atan2(v.y, v.z - 2.5f) * 40.f; }
	void cheveux(double qu)
	{
		Groupe g;
		g.cell = 0.95 * qu;
		const M3& m = q.fh;
		const double u = p.tete * l.taille;
		const V3 bas = norm(V3(0, 0, -1) * 0.75 - m.u * 0.35 - m.f * 0.25);
		auto coupe = [&](double c) { Prim o; o.type = 3; return c; };
		(void)coupe;
		if (l.coiffure == CASQUE)
		{
			g.cell = 0.72 * qu;
			g.v.push_back(ell(tt(-1.4, 0, 5.4), m, rt(12.4, 9.3, 8.6), 0, COQUE));
			g.v.push_back(ell(tt(-6.5, 0, 6.0), m, rt(8.5, 7.8, 7.0), 3, COQUE));
			auto tete_ = [this](V3 o) { return q.fh.in(o - T) * (1 / (p.tete * l.taille)); };
			mailler(g, { [tete_](const Loc& o) { return tete_(o.o).z - 1.6f; }, [tete_](const Loc& o) { return std::fabs(tete_(o.o).y) - 1.3f; }, [tete_](const Loc& o) { return ouie(tete_(o.o)); } }, [this, tete_](const Loc&, V3 o)
			{
				const V3 v = tete_(o);
				if (v.z < 1.6f) return hex(0x231A17, 0.7);
				if (ouie(v) > 0) return hex(0x1A1311, 0.8);
				return std::fabs(v.y) < 1.3f ? hex(l.c2, 0.3) : hex(l.c3, 0.3);
			}, [this](V3 o) { const V3 v = q.fh.in(o - T) * (1 / (p.tete * l.taille)); return float((v.x > 0 ? 1.9 + 0.12 * v.x : 1.9 + 0.22 * v.x) - v.z); }, 3);
			for (int s = -1; s <= 1; s += 2) out.tube({ tt(1.5, s * 7.8, 2.0), tt(1.0, s * 6.6, -6.5), tt(3.5, s * 1.0, -10.6) }, 0.32 * u, 0.32 * u, hex(0x231A17, 0.8), 5);
			g.v.clear();
			g.v.push_back(ell(tt(-1.6, 0, 3.0), m, rt(9.5, 7.7, 8.4), 0, CHEVEU));
			if (l.femme) { g.v.push_back(cone(tt(-9.0, 0, -2.5), tt(-9.0, 0, -2.5) + bas * (11 * u), 2.1 * u, 2.3 * u, 1.5, CHEVEU)); g.v.push_back(cone(tt(-9.0, 0, -2.5) + bas * (11 * u), tt(-9.0, 0, -2.5) + bas * (21 * u), 2.3 * u, 0.6 * u, 1.5, CHEVEU)); }
		}
		else if (l.coiffure == AFRO) g.v.push_back(ell(tt(-2.0, 0, 5.6), m, rt(13.8, 13.4, 13.0), 0, CHEVEU));
		else
		{
			const double e = l.coiffure == COURT ? 0 : 0.35;
			g.v.push_back(ell(tt(-1.5, 0, 3.7), m, rt(9.75 + e, 7.95 + e, 8.7 + e), 0, CHEVEU));
			if (l.coiffure == COURT) for (int s = -1; s <= 1; s += 2) g.v.push_back(ell(tt(1.0, s * 6.5, -1.5), m, rt(1.7, 1.0, 3.4), 1.0, CHEVEU));
			if (l.coiffure == QUEUE)
			{
				V3 o = tt(-9.6, 0, 6.2), a = tt(-14.0, 0, 6.6), b = a + bas * (8 * u) - m.f * (2.2 * u), c = b + bas * (10 * u) + m.f * (0.6 * u), d = c + bas * (8 * u) + m.f * (1.8 * u);
				g.v.push_back(cone(o, a, 1.9 * u, 2.7 * u, 1.6, CHEVEU)); g.v.push_back(cone(a, b, 2.7 * u, 3.2 * u, 2, CHEVEU)); g.v.push_back(cone(b, c, 3.2 * u, 2.5 * u, 2, CHEVEU)); g.v.push_back(cone(c, d, 2.5 * u, 0.6 * u, 2, CHEVEU));
				out.ball(tt(-10.7, 0, 6.3), m, rt(1.0, 2.7, 2.7), hex(l.c1, 0.8), 14, 9);
			}
			if (l.coiffure == CHIGNON) g.v.push_back(ell(tt(-8.0, 0, 10.2), m, rt(4.5, 4.7, 4.3), 1.4, CHEVEU));
			if (l.coiffure == LONGS || l.coiffure == CARRE)
			{
				const double L = l.coiffure == LONGS ? 25 : 12;
				g.v.push_back(cone(tt(-5.2, 0, 1), tt(-5.4, 0, -2) + bas * (L * u), 7.4 * u, 4.6 * u, 3, CHEVEU));
				for (int s = -1; s <= 1; s += 2) { g.v.push_back(cone(tt(-2.6, s * 6.0, 1.5), tt(-3.6, s * 6.6, -3) + bas * (L * 0.86 * u), 3.0 * u, 2.4 * u, 3, CHEVEU)); }
			}
		}
		const Coiffure h = l.coiffure;
		auto noue = [this](const Loc& o) { const V3 v = q.fh.in(o.o - T) * (1 / (p.tete * l.taille)); return l.bandeau && l.coiffure != CASQUE ? std::fabs(v.z - 5.6f + 0.18f * v.x) : 9.f; };
		std::vector<std::function<float(const Loc&)>> lignes;
		if (l.bandeau && l.coiffure != CASQUE) for (float n : { 0.45f, 1.35f }) lignes.push_back([noue, n](const Loc& o) { return noue(o) - n; });
		mailler(g, lignes, [this](const Loc& o, V3 x)
		{
			const V3 v = q.fh.in(x - T) * (1 / (p.tete * l.taille));
			if (l.bandeau && l.coiffure != CASQUE && std::fabs(v.z - 5.6f + 0.18f * v.x) < 1.35f && v.x > -9.5f) return en(hex(std::fabs(v.z - 5.6f + 0.18f * v.x) < 0.45f ? l.c3 : l.c1, 0.95), TISSU);
			return en(hex(l.cheveux, 0.62), CHEVEUX);
			(void)o;
		}, [this, h](V3 x)
		{
			// Implantation : front degage, tempes et nuque
			const V3 v = q.fh.in(x - T) * (1 / (p.tete * l.taille));
			const float fr = v.x * 0.80f - v.z * 0.60f - (h == AFRO ? 4.2f : 1.9f);
			const bool libre = h == LONGS || h == CARRE || h == QUEUE || h == CASQUE;
			return std::max(fr, libre && v.x < -4 ? -9.f : -(v.z + (h == AFRO ? 5.5f : 6.8f) + 0.12f * v.x));
		}, l.coiffure == AFRO ? 2 : 1);
		if (l.bandeau && l.coiffure != CASQUE)
		{
			std::vector<V3> an;
			for (int i = 0; i <= 26; ++i) { const double w = i * 6.2831853 / 26; const double x = -1.5 + 9.9 * std::cos(w), y = 7.9 * std::sin(w); an.push_back(tt(x, y, 5.7 - 0.12 * x)); }
			for (int i = -1; i <= 1; ++i) { std::vector<V3> b2 = an; for (V3& o : b2) o = o + q.fh.u * (i * 0.85 * u); out.tube(b2, 0.62 * u, 0.62 * u, hex(i ? l.c1 : l.c3, 0.95), 6); }
		}
	}

	// ------------------------------------------------------------------ mains et pieds
	void mains(double qu)
	{
		for (int i = 0; i < 2; ++i)
		{
			Groupe g;
			g.cell = 0.62 * qu;
			const double s = l.taille * (l.femme ? 0.94 : 1.07), sd = i ? 1 : -1, po = q.poing[i];
			const M3& m = q.fm[i];
			const V3 th = m.r * -sd, o = W[i];
			{ const double kf = (1 + (p.k - 1) * 0.8) * l.taille; g.v.push_back(cone(mix(E[i], W[i], 0.93), o + m.f * (1.2 * s), 1.85 * kf, 1.95 * s, 0, MAIN, i)); }
			g.v.push_back(ell(o + m.f * (4.6 * s), m, V3(4.9, 3.7, 1.55) * s, 2.0, MAIN, i));
			g.v.push_back(ell(o + m.f * (3.4 * s) + th * (1.9 * s) - m.u * (0.5 * s), m, V3(3.1, 1.7, 1.5) * s, 1.2, MAIN, i));
			const double L[4] = { 7.3, 8.1, 7.5, 5.9 };
			for (int k = 0; k < 4; ++k)
			{
				const V3 b = o + m.f * ((8.4 - 0.35 * std::fabs(k - 1.2)) * s) + th * ((1.5 - k) * 1.78 * s);
				const double a1 = (8 + 62 * po) * DEG, a2 = a1 + (12 + 78 * po) * DEG, a3 = a2 + (8 + 45 * po) * DEG;
				const V3 et = th * ((1.5 - k) * 0.055 * (1 - po));
				const V3 d1 = norm(m.f * std::cos(a1) - m.u * std::sin(a1) + et), d2 = norm(m.f * std::cos(a2) - m.u * std::sin(a2) + et), d3 = norm(m.f * std::cos(a3) - m.u * std::sin(a3) + et);
				const V3 c = b + d1 * (L[k] * 0.45 * s), d = c + d2 * (L[k] * 0.32 * s), e = d + d3 * (L[k] * 0.20 * s);
				g.v.push_back(cone(b - d1 * 1.5, c, 0.90 * s, 0.80 * s, 0.7, MAIN, i));
				g.v.push_back(cone(c, d, 0.80 * s, 0.72 * s, 0.3, MAIN, i));
				g.v.push_back(cone(d, e, 0.72 * s, 0.60 * s, 0.3, MAIN, i));
			}
			const V3 b = o + m.f * (2.6 * s) + th * (2.7 * s) - m.u * (0.4 * s), d1 = norm(m.f * 0.74 + th * (0.62 - 0.35 * po) - m.u * (0.22 + 0.5 * po)), d2 = norm(m.f * 0.9 + th * (0.30 - 0.6 * po) - m.u * (0.2 + 0.4 * po));
			g.v.push_back(cone(b, b + d1 * (3.7 * s), 1.15 * s, 0.92 * s, 0.9, MAIN, i));
			g.v.push_back(cone(b + d1 * (3.7 * s), b + d1 * (3.7 * s) + d2 * (2.7 * s), 0.92 * s, 0.70 * s, 0.3, MAIN, i));
			auto gant = [this, i](const Loc& c) { const float f = dot(c.o - W[i], q.fm[i].f); return l.gants ? std::min(f + 1.f, 11.f - f) : -1.f; };
			mailler(g, { gant }, [this, gant](const Loc& c, V3) { return gant(c) > 0 ? en(hex(0x231A17, 0.8), TISSU) : en(hex(l.peau, 0.58), PEAU); });
		}
	}

	void pieds(double qu)
	{
		for (int i = 0; i < 2; ++i)
		{
			Groupe g;
			g.cell = 0.85 * qu;
			const double s = l.taille * (l.femme ? 0.96 : 1.06), sd = i ? 1 : -1;
			const M3& m = q.fp[i];
			const V3 o = A[i], in = m.r * -sd;
			auto P = [&](double x, double y, double z) { return o + m.f * (x * s) + in * (y * s) + m.u * (z * s); };
			const V3 haut = norm(K[i] - A[i]);
			if (l.pieds_nus)
			{
				g.v.push_back(cone(o + haut * 9, o, 3.0 * s, 2.95 * s, 0, TIBIA, i));
				g.v.push_back(ell(P(-3.2, 0, -4.5), m, V3(3.3, 2.9, 3.4) * s, 3, PIED, i));
				for (int e = -1; e <= 1; e += 2) g.v.push_back(ell(P(0.2, e * 2.5, 0.0), m, V3(1.4, 1.2, 1.5) * s, 1.4, PIED, i));
				g.v.push_back(cone(P(0.6, 0, -2.0), P(9.8, 0.5, -5.2), 3.0 * s, 2.2 * s, 2.6, PIED, i));
				g.v.push_back(ell(P(10.8, 0.1, -6.1), m, V3(4.5, 4.1, 1.8) * s, 2.2, PIED, i));
				g.v.push_back(ell(P(3.5, -1.2, -6.4), m, V3(6.5, 2.4, 1.5) * s, 2.0, PIED, i));
				const double bx[5] = { 18.0, 17.8, 17.0, 16.0, 14.8 }, rr[5] = { 1.12, 0.82, 0.78, 0.74, 0.7 };
				for (int k = 0; k < 5; ++k) { const double y = 3.0 - k * 1.62; g.v.push_back(cone(P(12.2 - k * 0.35, y * 0.95, -6.4), P(bx[k], y, -7.0), rr[k] * 1.1 * s, rr[k] * s, 0.7, PIED, i)); }
				mailler(g, {}, [this](const Loc&, V3) { return en(hex(l.peau, 0.6), PEAU); });
				continue;
			}
			const bool velo = l.tenue == VELO;
			g.v.push_back(cone(o + haut * 1.2, P(-0.6, 0, -3.4), 3.7 * s, 3.9 * s, 0, BASKET, i));
			g.v.push_back(ell(P(-3.6, 0, -4.0), m, V3(3.9, 3.6, 4.2) * s, 3, BASKET, i));
			g.v.push_back(cone(P(1.6, 0, -2.6), P(11.0, 0.3, -4.9), 3.6 * s, 2.8 * s, 3, BASKET, i));
			g.v.push_back(ell(P(12.6, 0.4, -5.4), m, V3(6.3, 4.4, 2.6) * s, 3, BASKET, i));
			g.v.push_back(ell(P(5.0, 0.2, velo ? -7.6 : -7.7), m, V3(14.9, 4.5, velo ? 1.2 : 1.9) * s, 0.5, SEMELLE, i));
			g.v.push_back(ell(P(-3.2, 0, velo ? -7.4 : -7.6), m, V3(5.4, 3.9, velo ? 1.2 : 2.1) * s, 0.8, SEMELLE, i));
			auto semelle = [this, &g](const Loc& c) { return ecart(g, c.o, SEMELLE); };
			auto bandes = [this, i, s](const Loc& c)
			{
				const V3 v = q.fp[i].in(c.o - A[i]) * (1 / s);
				const float b = v.x * 0.8f - v.z * 0.55f;
				return std::min(std::min(std::fabs(v.y) - 1.6f, -2.2f - v.z), std::max(std::min(b - 3.0f, 4.7f - b), std::min(b - 6.3f, 8.0f - b)));
			};
			mailler(g, { semelle, bandes }, [this, velo, semelle, bandes](const Loc& c, V3)
			{
				if (semelle(c) > 0) return velo ? hex(0x231A17, 0.5) : hex(0xF6EFDF, 0.7);
				return hex(bandes(c) > 0 ? l.c1 : l.chaussure, 0.5);
			}, [this, i, s](V3 x) { return float(dot(x - A[i], norm(K[i] - A[i])) - 1.6 * s); });
		}
	}

	void shorts(double qu)
	{
		Groupe g;
		g.tronc = true; g.gonfle = 0.95f; g.haut = l.tenue == BAIN_H ? 0.17f : 0.20f; g.cell = 1.3 * qu;
		const double s = l.taille, lg = l.tenue == BAIN_H ? 0.50 : 0.46;
		for (int i = 0; i < 2; ++i)
		{
			const V3 dc = norm(K[i] - H[i]), lat = q.fb.r * (i ? 1.0 : -1.0);
			Prim o = cone(H[i] + lat * (1.2 * s) + dc * 1.0, mix(H[i], K[i], lg) + lat * (1.0 * s), 9.9 * s, 9.6 * s, 3.5, CUISSE, i);
			o.type = 2;
			g.v.push_back(o);
			g.v.push_back(ell(q.bassin + q.fb.at(-4.8 * s, (i ? 1 : -1) * 7.4 * s, -2.4 * s), q.fb, V3(8.8, 8.7, 9.6) * s, 3, SHORT, i));
		}
		const float top = g.haut;
		auto taille = [top](const Loc& o) { return std::min((o.t - top + 0.05f) * 56, o.part == CUISSE ? (0.13f - o.s) * 44 : 40.f); };
		auto ourlet = [lg](const Loc& o) { return (o.s - float(lg - 0.045)) * 44; };
		auto flanc = [](const Loc& o) { return (o.ext - 0.93f - 0.30f * (1 - smooth(0.05f, 0.26f, o.s))) * 30; };
		mailler(g, { taille, ourlet, flanc }, [this, taille, ourlet, flanc](const Loc& o, V3) { return en(hex(taille(o) > 0 || ourlet(o) > 0 || flanc(o) > 0 ? l.c3 : l.c4, 0.8), TISSU); });
	}

	/** Robe d'ete : la jupe entoure les deux cuisses et s'evase. */
	void jupe(double qu)
	{
		Groupe g;
		g.tronc = true; g.gonfle = 1.1f; g.haut = 0.31f; g.cell = 1.5 * qu;
		const double s = l.taille, lg = 0.74;
		for (int i = 0; i < 2; ++i)
		{
			const V3 dc = norm(K[i] - H[i]), lat = q.fb.r * (i ? 1.0 : -1.0);
			Prim o = cone(H[i] + lat * (0.8 * s) + dc * 1.0, mix(H[i], K[i], lg) + lat * (2.2 * s), 10.2 * s, 12.6 * s, 12, SHORT, i);
			o.type = 2;
			g.v.push_back(o);
			g.v.push_back(ell(q.bassin + q.fb.at(-4.8 * s, (i ? 1 : -1) * 7.4 * s, -2.4 * s), q.fb, V3(8.9, 8.8, 9.8) * s, 5, SHORT, i));
		}
		const V3 ax = norm((K[0] + K[1]) * 0.5 - q.bassin);
		const float fin = p.cuisse * float(lg);
		auto lg_ = [this, ax, fin](const Loc& o) { return dot(o.o - q.bassin, ax) - fin; };
		std::vector<std::function<float(const Loc&)>> co;
		for (float n : { -10.f, -7.f, -4.f, -1.f }) co.push_back([lg_, n](const Loc& o) { return lg_(o) - n; });
		mailler(g, co, [this, lg_](const Loc& o, V3) { const float b = lg_(o); return en(hex(b < -10 ? l.c1 : b < -7 ? l.c3 : b < -4 ? l.c2 : b < -1 ? l.c4 : l.c1, 0.85), TISSU); });
	}

	/** Chemise de bowling, ample, a manches courtes. */
	void chemise(double qu)
	{
		Groupe g;
		g.tronc = true; g.gonfle = 1.5f; g.haut = 0.965f; g.bas = -0.05f; g.cell = 1.1 * qu;
		const double s = l.taille, k = p.k * s;
		for (const Prim& o : chair().v)
		{
			if (o.part != TRONC && o.part != BUSTE) continue;
			Prim c = o;
			if (c.type == 1) c.r = c.r + V3(1.3, 1.3, 1.3); else { c.ra += 1.3f; c.rb += 1.3f; }
			g.v.push_back(c);
		}
		for (int i = 0; i < 2; ++i)
		{
			const V3 db = norm(E[i] - S[i]), ext = norm(q.ft.r * (i ? 1.0 : -1.0) - db * dot(q.ft.r * (i ? 1.0 : -1.0), db));
			Prim o = cone(S[i], mix(S[i], E[i], 0.60), 5.0 * k, 5.2 * k, 4.5, BRAS, i);
			o.type = 2;
			g.v.push_back(o);
			g.v.push_back(ell(S[i] + db * (3.2 * s) + ext * (0.5 * s), stem(-db, ext), V3(5.5, 5.3, 8.2) * k, 3.4, BRAS, i));
		}
		auto py = [](float n) { return [n](const Loc& o) { return bras_(o) ? -1.f : std::fabs(o.y) - n; }; };
		mailler(g, { py(0.9f), py(4.4f), py(6.2f), py(8.0f), [this](const Loc& o) { return bras_(o) ? (o.s - 0.53f) * p.bras : -1.f; } }, [this](const Loc& o, V3)
		{
			if (bras_(o)) return en(hex(o.s > 0.53f ? l.c3 : l.c1, 0.85), TISSU);
			const float a = std::fabs(o.y);
			if (a < 0.9f && o.x > 0) return en(hex(l.c3, 0.85), TISSU);
			return en(hex(a > 4.4f && a < 6.2f ? l.c3 : a > 6.2f && a < 8.0f ? l.c2 : l.c1, 0.85), TISSU);
		});
	}

	// ------------------------------------------------------------------ maillage : surface nets, projection sur la surface, coupes nettes
	void mailler(const Groupe& g, const std::vector<std::function<float(const Loc&)>>& coupes, const std::function<C4(const Loc&, V3)>& couleur, const std::function<float(V3)>& retire = nullptr, int relief = 0)
	{
		const float h = float(g.cell);
		auto F = [&](V3 x)
		{
			float d = champ(g, x);
			if (relief && d < 3)
			{
				const V3 v = q.fh.in(x - T);
				if (relief == 3) d += 1.0f * smooth(-0.05f, 0.45f, ouie(v * (1 / (p.tete * l.taille))));
				else if (relief == 2) d += 0.55f * std::sin(v.x * 1.7f) * std::sin(v.y * 1.6f + 1) * std::sin(v.z * 1.8f + 2);
				else d += 0.09f * std::sin(meche(v)) + 0.85f * (1 - smooth(0.f, 4.5f, 1.9f - v.x * 0.80f + v.z * 0.60f));
			}
			return retire ? -smin(-d, -retire(x), 0.5f) : d;
		};
		V3 lo(1e9, 1e9, 1e9), hi(-1e9, -1e9, -1e9);
		auto etend = [&](V3 c, float r) { lo = V3(std::min(lo.x, c.x - r), std::min(lo.y, c.y - r), std::min(lo.z, c.z - r)); hi = V3(std::max(hi.x, c.x + r), std::max(hi.y, c.y + r), std::max(hi.z, c.z + r)); };
		for (const Prim& o : g.v) { if (o.creux) continue; if (o.type == 1) etend(o.a, std::max(o.r.x, std::max(o.r.y, o.r.z))); else { etend(o.a, o.ra); etend(o.b, o.rb); } }
		if (g.tronc) for (int i = 0; i <= 6; ++i) { const float t = -0.2f + 1.25f * i / 6; if (t < g.haut + 0.1f) etend(bez(t), 18 * float(l.taille)); }
		lo = lo - V3(1, 1, 1) * (2.5 * h); hi = hi + V3(1, 1, 1) * (2.5 * h);
		const int nx = int((hi.x - lo.x) / h) + 1, ny = int((hi.y - lo.y) / h) + 1, nz = int((hi.z - lo.z) / h) + 1, sx = nx + 1, sy = ny + 1;
		std::vector<float> v(size_t(sx) * sy * (nz + 1), 1e3f);
		std::vector<uint8_t> vu(v.size(), 0);
		auto id = [&](int i, int j, int k) { return size_t(k) * sy * sx + size_t(j) * sx + i; };
		auto pt = [&](double i, double j, double k) { return lo + V3(i * h, j * h, k * h); };
		constexpr int Bk = 6;
		for (int k = 0; k < nz; k += Bk) for (int j = 0; j < ny; j += Bk) for (int i = 0; i < nx; i += Bk)
		{
			const int i1 = std::min(nx, i + Bk), j1 = std::min(ny, j + Bk), k1 = std::min(nz, k + Bk);
			const float c = F(pt((i + i1) * 0.5, (j + j1) * 0.5, (k + k1) * 0.5));
			const bool loin = std::fabs(c) > Bk * h * 1.25f + 1.5f;
			if (loin) { for (int c2 = k; c2 <= k1; ++c2) for (int b2 = j; b2 <= j1; ++b2) for (int a2 = i; a2 <= i1; ++a2) { const size_t e = id(a2, b2, c2); if (!vu[e]) v[e] = c; } continue; }
			// Pres de la peau, on retrie par demi-pave avant de calculer chaque point
			constexpr int Dm = Bk / 2;
			for (int kk = k; kk < k1; kk += Dm) for (int jj = j; jj < j1; jj += Dm) for (int ii = i; ii < i1; ii += Dm)
			{
				const int i2 = std::min(i1, ii + Dm), j2 = std::min(j1, jj + Dm), k2 = std::min(k1, kk + Dm);
				const float d = F(pt((ii + i2) * 0.5, (jj + j2) * 0.5, (kk + k2) * 0.5));
				const bool ecarte = std::fabs(d) > Dm * h * 1.25f + 1.5f;
				for (int c2 = kk; c2 <= k2; ++c2) for (int b2 = jj; b2 <= j2; ++b2) for (int a2 = ii; a2 <= i2; ++a2)
				{
					const size_t e = id(a2, b2, c2);
					if (vu[e]) continue;
					if (ecarte) v[e] = d; else { v[e] = F(pt(a2, b2, c2)); vu[e] = 1; }
				}
			}
		}
		std::vector<int> cel(size_t(nx) * ny * nz, -1);
		auto ic = [&](int i, int j, int k) { return size_t(k) * ny * nx + size_t(j) * nx + i; };
		struct S2 { V3 p, n; Loc l; };
		std::vector<S2> som;
		for (int k = 0; k < nz; ++k) for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i)
		{
			float c[8];
			int m = 0;
			for (int e = 0; e < 8; ++e) { c[e] = v[id(i + (e & 1), j + ((e >> 1) & 1), k + ((e >> 2) & 1))]; if (c[e] < 0) m |= 1 << e; }
			if (m == 0 || m == 255) continue;
			V3 s;
			int n = 0;
			for (int a = 0; a < 8; ++a) for (int b = 0; b < 3; ++b)
			{
				const int e = a ^ (1 << b);
				if (e < a || (c[a] < 0) == (c[e] < 0)) continue;
				const float t = c[a] / (c[a] - c[e]);
				const V3 pa(a & 1, (a >> 1) & 1, (a >> 2) & 1), pb(e & 1, (e >> 1) & 1, (e >> 2) & 1);
				s = s + mix(pa, pb, t); ++n;
			}
			S2 o;
			o.p = pt(i, j, k) + s * (h / n);
			const float e = h * 0.35f;
			for (int it = 0; it < 2; ++it)
			{
				const V3 gr((F(o.p + V3(e, 0, 0)) - F(o.p - V3(e, 0, 0))) / (2 * e), (F(o.p + V3(0, e, 0)) - F(o.p - V3(0, e, 0))) / (2 * e), (F(o.p + V3(0, 0, e)) - F(o.p - V3(0, 0, e))) / (2 * e));
				const float d = F(o.p), q2 = std::max(0.2f, dot(gr, gr));
				o.n = norm(gr);
				if (it == 0) { V3 dp = gr * (-d / q2); const float L = len(dp); if (L > h * 0.6f) dp = dp * (h * 0.6 / L); o.p = o.p + dp; }
			}
			int part = 0, cote = 1;
			champ(g, o.p, &part, &cote);
			o.l = loc(o.p, part, cote);
			cel[ic(i, j, k)] = int(som.size());
			som.push_back(o);
		}
		std::vector<int> tr;
		auto quad = [&](int a, int b, int c, int d)
		{
			if (a < 0 || b < 0 || c < 0 || d < 0) return;
			if (len(som[a].p - som[c].p) <= len(som[b].p - som[d].p)) for (int e : { a, b, c, a, c, d }) tr.push_back(e);
			else for (int e : { a, b, d, b, c, d }) tr.push_back(e);
		};
		for (int k = 1; k < nz; ++k) for (int j = 1; j < ny; ++j) for (int i = 1; i < nx; ++i)
		{
			const bool o = v[id(i, j, k)] < 0;
			if (o != (v[id(i + 1, j, k)] < 0)) quad(cel[ic(i, j - 1, k - 1)], cel[ic(i, j, k - 1)], cel[ic(i, j, k)], cel[ic(i, j - 1, k)]);
			if (o != (v[id(i, j + 1, k)] < 0)) quad(cel[ic(i - 1, j, k - 1)], cel[ic(i, j, k - 1)], cel[ic(i, j, k)], cel[ic(i - 1, j, k)]);
			if (o != (v[id(i, j, k + 1)] < 0)) quad(cel[ic(i - 1, j - 1, k)], cel[ic(i, j - 1, k)], cel[ic(i, j, k)], cel[ic(i - 1, j, k)]);
		}
		// Coupes : chaque triangle a cheval sur une limite de couleur est partage sur cette limite.
		for (const auto& f : coupes)
		{
			std::vector<float> w(som.size());
			for (size_t i = 0; i < som.size(); ++i) w[i] = f(som[i].l);
			std::vector<int> nv;
			nv.reserve(tr.size() * 5 / 4);
			// Un seul sommet par arete coupee, partage par les deux triangles : la surface reste fermee.
			std::unordered_map<uint64_t, int> faits;
			auto milieu = [&](int a, int b)
			{
				int& deja_ = faits.try_emplace(uint64_t(std::min(a, b)) << 32 | uint32_t(std::max(a, b)), -1).first->second;
				if (deja_ >= 0) return deja_;
				const float t = std::min(0.98f, std::max(0.02f, w[a] / (w[a] - w[b])));
				S2 o;
				o.p = mix(som[a].p, som[b].p, t); o.n = norm(mix(som[a].n, som[b].n, t));
				o.l = loc(o.p, t < 0.5f ? som[a].l.part : som[b].l.part, t < 0.5f ? som[a].l.cote : som[b].l.cote);
				som.push_back(o); w.push_back(0.f);
				return deja_ = int(som.size()) - 1;
			};
			for (size_t i = 0; i + 2 < tr.size(); i += 3)
			{
				int a = tr[i], b = tr[i + 1], c = tr[i + 2];
				const bool pa = w[a] > 0, pb = w[b] > 0, pc = w[c] > 0;
				if (pa == pb && pb == pc) { nv.insert(nv.end(), { a, b, c }); continue; }
				if (pa == pc) { const int e = a; a = b; b = c; c = e; } else if (pa == pb) { const int e = a; a = c; c = b; b = e; }
				if (std::fabs(w[a]) < 1e-5f) { nv.insert(nv.end(), { a, b, c }); continue; }
				const int e = std::fabs(w[b]) < 1e-5f ? b : milieu(a, b), d = std::fabs(w[c]) < 1e-5f ? c : milieu(a, c);
				nv.insert(nv.end(), { a, e, d });
				if (e != b) nv.insert(nv.end(), { e, b, c });
				if (d != c) nv.insert(nv.end(), { e, c, d });
			}
			tr.swap(nv);
		}
		// Une couleur franche par triangle, normales lisses.
		std::vector<std::vector<std::pair<int, C4>>> deja(som.size());
		for (size_t i = 0; i + 2 < tr.size(); i += 3)
		{
			const S2 &a = som[tr[i]], &b = som[tr[i + 1]], &c = som[tr[i + 2]];
			const V3 m = (a.p + b.p + c.p) * (1 / 3.0);
			if (len(cross(b.p - a.p, c.p - a.p)) < 1e-5f) continue;
			// La partie du corps vient du sommet le plus franc : jamais d'une limite.
			const Loc lo2 = loc(m, a.l.part, a.l.cote);
			const C4 k = couleur(lo2, m);
			int r[3];
			for (int e = 0; e < 3; ++e)
			{
				const int s = tr[i + e];
				r[e] = -1;
				for (const auto& d : deja[s]) if (d.second.r == k.r && d.second.g == k.g && d.second.b == k.b) { r[e] = d.first; break; }
				if (r[e] < 0) { r[e] = out.add(som[s].p, som[s].n, k); deja[s].push_back({ r[e], k }); }
			}
			out.partie = lo2.part | lo2.cote << 8;
			out.tri(r[0], r[1], r[2]);
		}
		out.partie = -1;
	}

public:
	/** Grain de la matiere en ce point : tour du membre et longueur, en carreaux de 8 cm. tour = nombre entier de carreaux autour, 0 si a plat. */
	V2 grain(V3 o, int code, float& tour) const
	{
		tour = 0;
		if (code < 0) return V2();
		const int part = code & 255, i = code >> 8 & 1;
		constexpr float PI2 = 6.2831853f;
		if (part == MAIN || part == PIED || part == BASKET || part == SEMELLE)
		{
			const V3 v = part == MAIN ? q.fm[i].in(o - W[i]) : q.fp[i].in(o - A[i]);
			return V2{ (v.y + v.z * 0.5f) / 8, v.x / 8 };
		}
		if (part == TETE || part == LEVRE || part == BARBE || part == CHEVEU || part == COQUE)
		{
			const V3 v = q.fh.in(o - T) * (1 / (p.tete * l.taille));
			const bool tombe = part != CHEVEU || l.coiffure == LONGS || l.coiffure == CARRE || l.coiffure == AFRO;
			tour = 7;
			return tombe ? V2{ std::atan2(v.y, v.x + 1.f) / PI2 * tour, v.z / 8 } : V2{ std::atan2(v.y, v.z - 2.5f) / PI2 * tour, v.x / 8 };
		}
		if (part == CUISSE || part == TIBIA || part == BRAS || part == AVBRAS)
		{
			const Loc r = loc(o, part, i);
			const bool j = part == CUISSE || part == TIBIA;
			tour = j ? 5 : 3;
			return V2{ std::atan2(r.dev, r.ext) / PI2 * tour, (r.s < 1 ? r.s * (j ? p.cuisse : p.bras) : (j ? p.cuisse : p.bras) + (r.s - 1) * (j ? p.tibia : p.avbras)) / 8 };
		}
		float t, x, y;
		coord(o, t, x, y);
		tour = 10;
		return V2{ std::atan2(y, x) / PI2 * tour, t * p.tronc / 8 };
	}
};
} // namespace corps
