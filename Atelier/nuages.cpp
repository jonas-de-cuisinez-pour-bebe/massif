// Ciel de Massif : cumulus tropicaux calcules en volume, une fois pour toutes, dans un panorama.
// Rouge = soleil recu, vert = lumiere du ciel recue, bleu = brume devant le nuage, alpha = opacite.
// Se lance avec Scripts/textures.sh (dossier de travail : la racine du projet). Un nombre en argument change la largeur, pour un essai rapide.
// Largeur : azimut (0 = +X, sens des angles). Hauteur : sinus de la hauteur, resserre vers l'horizon.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
using std::vector;
struct V { float x, y, z; V operator+(V b) const { return { x + b.x, y + b.y, z + b.z }; } V operator*(float k) const { return { x * k, y * k, z * k }; } };
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static uint32_t mele(uint32_t a, uint32_t b, uint32_t c) { uint32_t h = a * 374761393u + b * 668265263u + c * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; h *= 2654435761u; return h ^ (h >> 15); }
static float al(int a, int b, int c) { return mele(uint32_t(a), uint32_t(b), uint32_t(c)) / 4294967295.f; }
static float mix(float a, float b, float t) { return a + (b - a) * t; }
static float sat(float x) { return std::min(1.f, std::max(0.f, x)); }
static float lisse(float a, float b, float x) { x = sat((x - a) / (b - a)); return x * x * (3 - 2 * x); }
static float cale(float x, float a, float b, float c, float d) { return c + (x - a) / (b - a) * (d - c); }
template <class F> static void fils(int n, F f) { std::atomic<int> k{ 0 }; vector<std::thread> t; for (int i = 0; i < 10; ++i) t.emplace_back([&] { for (int y; (y = k++) < n;) f(y); }); for (auto& a : t) a.join(); }

// Bruits en volume, periodiques
static float perlin(float x, float y, float z, int f, int s)
{
	x *= f; y *= f; z *= f; const int i = int(std::floor(x)), j = int(std::floor(y)), k = int(std::floor(z)); const float a = x - i, b = y - j, c = z - k;
	auto g = [&](int p, int q, int r) { const uint32_t h = mele(uint32_t(((i + p) % f + f) % f) + s * 131u, uint32_t(((j + q) % f + f) % f), uint32_t(((k + r) % f + f) % f)); const float X = a - p, Y = b - q, Z = c - r; const int m = h & 15; const float u = m < 8 ? X : Y, v = m < 4 ? Y : (m == 12 || m == 14 ? X : Z); return (m & 1 ? -u : u) + (m & 2 ? -v : v); };
	auto w = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); }; const float u = w(a), v = w(b), t = w(c);
	return mix(mix(mix(g(0,0,0), g(1,0,0), u), mix(g(0,1,0), g(1,1,0), u), v), mix(mix(g(0,0,1), g(1,0,1), u), mix(g(0,1,1), g(1,1,1), u), v), t);
}
static float worley(float x, float y, float z, int f, int s)
{
	x *= f; y *= f; z *= f; const int i = int(std::floor(x)), j = int(std::floor(y)), k = int(std::floor(z)); float d = 9;
	for (int r = -1; r <= 1; ++r) for (int q = -1; q <= 1; ++q) for (int p = -1; p <= 1; ++p)
	{
		const int a = ((i + p) % f + f) % f + s * 977, b = ((j + q) % f + f) % f, c = ((k + r) % f + f) % f; const float X = i + p + al(a, b, c) - x, Y = j + q + al(a, b, c + 5003) - y, Z = k + r + al(a, b, c + 9001) - z;
		d = std::min(d, X * X + Y * Y + Z * Z);
	}
	return 1 - std::min(1.f, std::sqrt(d));
}
struct Vol { int n; vector<float> d; float operator()(float x, float y, float z) const
{
	x = (x - std::floor(x)) * n; y = (y - std::floor(y)) * n; z = (z - std::floor(z)) * n; const int i = int(x), j = int(y), k = int(z), m = n - 1; const float a = x - i, b = y - j, c = z - k;
	const int i0 = i & m, i1 = (i + 1) & m, j0 = (j & m) * n, j1 = ((j + 1) & m) * n, k0 = (k & m) * n * n, k1 = ((k + 1) & m) * n * n;
	return mix(mix(mix(d[k0 + j0 + i0], d[k0 + j0 + i1], a), mix(d[k0 + j1 + i0], d[k0 + j1 + i1], a), b), mix(mix(d[k1 + j0 + i0], d[k1 + j0 + i1], a), mix(d[k1 + j1 + i0], d[k1 + j1 + i1], a), b), c);
} };
static Vol base{ 128, {} }, detail{ 64, {} };
static void prepare()
{
	base.d.resize(128 * 128 * 128); detail.d.resize(64 * 64 * 64);
	fils(128, [&](int k) { for (int j = 0; j < 128; ++j) for (int i = 0; i < 128; ++i)
	{
		const float x = (i + .5f) / 128, y = (j + .5f) / 128, z = (k + .5f) / 128; float p = 0, a = 1, t = 0; for (int o = 0, f = 4; o < 4; ++o, f *= 2, a *= .5f) { p += a * perlin(x, y, z, f, o + 1); t += a; } p = 0.5f + 0.75f * p / t;
		const float w = 0.55f * worley(x, y, z, 5, 11) + 0.30f * worley(x, y, z, 11, 12) + 0.15f * worley(x, y, z, 23, 13);
		base.d[(k * 128 + j) * 128 + i] = sat(cale(p, w * 0.9f - 0.55f, 1, 0, 1) * 0.55f + w * 0.62f - 0.05f);
	} });
	fils(64, [&](int k) { for (int j = 0; j < 64; ++j) for (int i = 0; i < 64; ++i) { const float x = (i + .5f) / 64, y = (j + .5f) / 64, z = (k + .5f) / 64; detail.d[(k * 64 + j) * 64 + i] = 0.55f * worley(x, y, z, 5, 21) + 0.30f * worley(x, y, z, 10, 22) + 0.15f * worley(x, y, z, 20, 23); } });
}

// Le champ de nuages, en km. Chaque cumulus est une colonne avec son diametre et sa hauteur.
static constexpr float BAS = 0.82f, HAUT = 4.1f, TERRE = 6371.f;
static const V SOLEIL = [] { V s{ -0.80f, -0.42f, 0.50f }; const float l = std::sqrt(dot(s, s)); return V{ s.x / l, s.y / l, s.z / l }; }();
struct Boule { float x, y, z, r; };
struct Nuage { float x, y, R, h; vector<Boule> b; vector<float> g; };
static constexpr int GX = 40, GZ = 28; // forme de chaque nuage, precalculee
static constexpr int GR = 72; static constexpr float CASE = 3.2f; // grille de 230 km de cote
static vector<int> grille[GR * GR]; static vector<Nuage> nuages;
static void seme()
{
	int g = 1; auto a = [&] { return al(g++, 91, 7); }; auto e = [&](float p, float q) { return p + (q - p) * a(); };
	auto pose = [&](float x, float y, float R, float h)
	{
		const float D = std::sqrt(x * x + y * y), dv = (x * SOLEIL.x + y * SOLEIL.y) / (D * std::sqrt(SOLEIL.x * SOLEIL.x + SOLEIL.y * SOLEIL.y) + 1e-3f);
		// Le soleil et le dessus de la tete restent degages
		if (D < 2.6f + R || (dv > 0.94f && D < 14)) return;
		Nuage n{ x, y, 0, 0, {} }; const float an = e(0, 3.14f), al_ = e(0.62f, 1.0f); const int N = int(12 + 26 * std::min(1.f, R / 1.6f));
		auto met = [&](float u, float v, float z, float r) { const float X = x + (u * std::cos(an) - v * al_ * std::sin(an)) * R, Y = y + (u * std::sin(an) + v * al_ * std::cos(an)) * R; n.b.push_back({ X, Y, BAS + z, r }); n.R = std::max(n.R, std::hypot(X - x, Y - y) + r + 0.3f); n.h = std::max(n.h, z + r + 0.3f); };
		// Socle : des bourgeons bas, tasses
		for (int k = 0; k < N; ++k) { const float t = e(0, 6.283f), q = std::sqrt(a()), r = mix(0.36f, 0.17f, q) * std::min(R, h * 1.3f) * e(0.75f, 1.2f); met(q * std::cos(t), q * std::sin(t), r * 0.25f + h * 0.32f * (1 - q * q) * a(), r); }
		// Tours : des bourgeons empiles, de plus en plus petits
		const int T = R > 1 ? 2 + int(a() * 4.f) : int(a() * 2.4f);
		for (int k = 0; k < T; ++k)
		{
			const float t = e(0, 6.283f), q = k ? e(0.15f, 0.62f) : e(0, 0.25f), ht = h * (k ? e(0.45f, 0.85f) : 1.f); float r = std::min(R * 0.42f, ht * 0.36f) * e(0.8f, 1.1f), z = r * 0.5f, u = q * std::cos(t), v = q * std::sin(t);
			for (int et = 0; et < 9 && z < ht - r * 0.6f; ++et) { met(u, v, z, r); for (int m = 0; m < 4; ++m) { const float w = e(0, 6.283f), f = r * e(0.45f, 0.68f); met(u + std::cos(w) * r * 0.75f / R, v + std::sin(w) * r * 0.75f / R / al_, z + r * e(-0.35f, 0.6f), f); } z += r * 0.75f; r *= e(0.80f, 0.94f); u += e(-0.10f, 0.10f); v += e(-0.10f, 0.10f); }
			met(u, v, std::max(r, ht - r), r);
		}
		const int id = int(nuages.size()); nuages.push_back(n);
		for (int j = 0; j < GR; ++j) for (int i = 0; i < GR; ++i) { const float cx = (i - GR / 2 + .5f) * CASE, cy = (j - GR / 2 + .5f) * CASE; if (std::fabs(cx - x) < n.R + CASE * .5f && std::fabs(cy - y) < n.R + CASE * .5f) grille[j * GR + i].push_back(id); }
	};
	for (int j = -15; j < 15; ++j) for (int i = -15; i < 15; ++i) { const float m = 0.5f + 0.5f * std::sin(i * 1.13f + 0.7f) * std::cos(j * 0.97f + 2.1f); if (a() < 0.30f + 0.40f * m) pose((i + e(0.1f, 0.9f)) * 7.2f, (j + e(0.1f, 0.9f)) * 7.2f, e(1.2f, 2.9f), 0.95f + 1.9f * std::pow(a(), 1.4f)); }
	for (int j = -26; j < 26; ++j) for (int i = -26; i < 26; ++i) { const float m = 0.5f + 0.5f * std::sin(i * 0.61f + 2.7f) * std::cos(j * 0.53f + 0.4f); if (a() < 0.10f + 0.46f * m) pose((i + a()) * 3.6f, (j + a()) * 3.6f, e(0.28f, 0.80f), e(0.24f, 0.62f)); }
	fils(int(nuages.size()), [&](int id)
	{
		Nuage& n = nuages[id]; n.g.resize(GX * GX * GZ);
		for (int c = 0; c < GZ; ++c) for (int b = 0; b < GX; ++b) for (int e = 0; e < GX; ++e)
		{
			const float X = n.x + (e / (GX - 1.f) * 2 - 1) * n.R, Y = n.y + (b / (GX - 1.f) * 2 - 1) * n.R, Z = BAS - 0.1f + c / (GZ - 1.f) * (n.h + 0.1f); float d = 9;
			for (const Boule& q : n.b) { const float A = X - q.x, B = Y - q.y, C = Z - q.z, w = std::sqrt(A * A + B * B + C * C) - q.r, h = std::max(0.f, 0.10f - std::fabs(d - w)) * 10; d = std::min(d, w) - h * h * 0.025f; }
			n.g[(c * GX + b) * GX + e] = d;
		}
	});
	std::printf("%zu nuages\n", nuages.size());
}
/** Distance signee a la grappe (negative dedans), avec un raccord doux entre bourgeons. */
static float grappe(V p, float z, float& haut)
{
	const int i = int(std::floor(p.x / CASE)) + GR / 2, j = int(std::floor(p.y / CASE)) + GR / 2; if (i < 0 || j < 0 || i >= GR || j >= GR) return 9;
	float d = 9; haut = 1;
	for (int id : grille[j * GR + i])
	{
		const Nuage& n = nuages[id]; const float X = p.x - n.x, Y = p.y - n.y; if (X * X + Y * Y > n.R * n.R || z >= BAS + n.h || z <= BAS - 0.1f) continue;
		const float u = (X / n.R * 0.5f + 0.5f) * (GX - 1), v = (Y / n.R * 0.5f + 0.5f) * (GX - 1), w = (z - BAS + 0.1f) / (n.h + 0.1f) * (GZ - 1); const int e = std::min(int(u), GX - 2), b = std::min(int(v), GX - 2), c = std::min(int(w), GZ - 2); const float A = u - e, B = v - b, C = w - c; const float* g = &n.g[(c * GX + b) * GX + e];
		const float q = mix(mix(mix(g[0], g[1], A), mix(g[GX], g[GX + 1], A), B), mix(mix(g[GX * GX], g[GX * GX + 1], A), mix(g[GX * GX + GX], g[GX * GX + GX + 1], A), B), C);
		if (q < d) { d = q; haut = n.h; }
	}
	return d;
}
static float densite(V p, float z, bool fin)
{
	if (z < BAS - 0.05f) return 0; float h; float d = grappe(p, z, h); if (d > 0.22f) return 0;
	// Chou-fleur : trois tailles de bourgeons rongent la surface, moins vers la base
	const float t = sat((z - BAS) / 0.5f), k = mix(0.55f, 1.f, t);
	d += k * (0.20f - 0.34f * base(p.x / 2.3f, p.y / 2.3f, z / 2.3f)); d += k * 0.13f * (0.5f - detail(p.x / 0.95f, p.y / 0.95f, z / 0.95f)) * 1.5f;
	if (d > 0.07f) return 0;
	if (fin) d += 0.060f * (0.5f - detail(p.x / 0.33f + 0.3f, p.y / 0.33f, z / 0.33f)) * 1.7f + 0.022f * (0.5f - detail(p.x / 0.11f, p.y / 0.11f + 0.6f, z / 0.11f)) * 1.8f;
	d = std::max(d, (BAS + 0.03f + 0.05f * base(p.x / 1.9f, p.y / 1.9f, 0.3f) - z) * 1.2f);
	return sat(-d / 0.075f);
}
static float altitude(V p, float o) { const float X = p.x * p.x + p.y * p.y, r = TERRE + o + p.z; return std::sqrt(X + r * r) - TERRE; }
int main(int argc, char** argv)
{
	const int W = argc > 1 ? std::atoi(argv[1]) : 8192, H = W / 4; prepare(); seme();
	vector<uint8_t> O(size_t(W) * H * 4); const float O0 = 0.06f, SIG = 40.f; // extinction par km
	fils(H, [&](int y)
	{
		const float v = 1 - (y + 0.5f) / H, sz = v * v; // v = racine du sinus de la hauteur
		for (int x = 0; x < W; ++x)
		{
			const float az = (x + 0.5f) / W * 6.2831853f, cz = std::sqrt(std::max(0.f, 1 - sz * sz)); const V d{ std::cos(az) * cz, std::sin(az) * cz, sz };
			auto inter = [&](float A) { const float r = TERRE + O0, b = r * d.z, c = r * r - (TERRE + A) * (TERRE + A); return -b + std::sqrt(b * b - c); };
			const float t0 = inter(BAS), t1 = std::min(inter(HAUT), 95.f); float T = 1, S = 0, A = 0, B = 0, Ds = 0, Dw = 0; const float mu = dot(d, SOLEIL);
			auto hg = [](float m, float g) { return (1 - g * g) / std::pow(1 + g * g - 2 * g * m, 1.5f) * 0.25f; };
			float ph[4]; for (int o = 0; o < 4; ++o) { const float k = std::pow(0.55f, float(o)); ph[o] = 0.72f * hg(mu, 0.78f * k) + 0.28f * hg(mu, -0.22f * k); }
			float t = t0 + al(x, y, 3) * std::max(0.02f, t0 * 0.004f); int vide = 0;
			while (t < t1 && T > 0.01f)
			{
				const float pf = std::max(0.016f, t * 0.0030f); const V p = d * t; const float z = altitude(p, O0), r0 = densite(p, z, vide < 5);
				if (r0 <= 0) { ++vide; t += vide > 5 ? pf * 3.2f : pf; continue; }
				if (vide > 5) { vide = 0; t -= pf * 2.6f; continue; } vide = 0;
				// Lumiere du soleil a travers le nuage, avec rebonds internes
				float tau = 0, l = 0, pl = 0.03f; for (int k = 0; k < 7; ++k) { const V q = p + SOLEIL * (l + pl * 0.5f); tau += densite(q, altitude(q, O0), k < 3) * pl; l += pl; pl *= 1.62f; } tau *= SIG;
				float so = 0, a = 1, e = 1; for (int o = 0; o < 4; ++o) { so += a * ph[o] * std::exp(-tau * e); a *= 0.58f; e *= 0.36f; }
				const float pou = 1 - 0.55f * std::exp(-r0 * 5.0f); float hh; grappe(p, z, hh); const float tt = sat((z - BAS) / std::max(0.05f, hh));
				const float am = mix(0.30f, 1.0f, std::pow(tt, 0.8f)) * mix(1.f, 0.55f, r0), s = r0 * SIG * std::min(pf, 0.06f), dT = std::exp(-r0 * SIG * pf), g = T * (1 - dT); (void)s;
				S += g * so * pou * 3.55f; A += g * am; Ds += g * t; Dw += g; T *= dT; t += pf;
			}
			const float al_ = 1 - T, br = Dw > 0 ? 1 - std::exp(-std::pow(Ds / Dw / 62.f, 1.2f)) : 0; (void)B;
			// Cirrus : voile haut et file
			uint8_t* o = &O[(size_t(y) * W + x) * 4]; auto q = [](float k) { return uint8_t(sat(k) * 255 + 0.5f); };
			const float u = al_ > 1e-3f ? 1 / al_ : 0; o[2] = q(std::sqrt(S * u / 2.6f)); o[1] = q(A * u); o[0] = q(br); o[3] = q(al_ * (1 - lisse(60.f, 95.f, Dw > 0 ? Ds / Dw : 0)));
		}
	});
	// Couleur hors du nuage : celle du bord, pour un fondu propre
	for (int it = 0; it < 6; ++it) { const auto Q = O; fils(H, [&](int y) { for (int x = 0; x < W; ++x) { const size_t i = (size_t(y) * W + x) * 4; if (Q[i + 3] > 2) continue; int s[3] = { 0, 0, 0 }, m = 0; for (int k = 0; k < 9; ++k) { const int X = (x + k % 3 - 1 + W) % W, Y = std::clamp(y + k / 3 - 1, 0, H - 1); const size_t j = (size_t(Y) * W + X) * 4; if (Q[j + 1] == 0) continue; s[0] += Q[j]; s[1] += Q[j + 1]; s[2] += Q[j + 2]; ++m; } if (m) { O[i] = uint8_t(s[0] / m); O[i + 1] = uint8_t(s[1] / m); O[i + 2] = uint8_t(s[2] / m); } } }); }
	const uint8_t en[18] = { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, uint8_t(W & 255), uint8_t(W >> 8), uint8_t(H & 255), uint8_t(H >> 8), 32, 0x28 };
	FILE* f = std::fopen("Art/T_Nuages.tga", "wb"); std::fwrite(en, 1, 18, f); std::fwrite(O.data(), 1, O.size(), f); std::fclose(f); double c = 0; for (size_t i = 3; i < O.size(); i += 4) c += O[i]; std::printf("T_Nuages %d x %d, %.0f %% de l'image couverte\n", W, H, c / O.size() * 4 / 2.55);
}
