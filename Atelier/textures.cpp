// Matieres de Massif, calculees : aucune image achetee ni telechargee. Chaque texture se repete sans couture.
// Se lance avec Scripts/textures.sh (dossier de travail : la racine du projet) ; des noms en argument pour n'en refaire que certaines.
// Rouge et vert = pente du relief, bleu = creux (1 = sommet), alpha = clarte (0,5 = moyenne).
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <thread>
#include <vector>
using std::vector;
struct Im { int n; vector<float> h, v; Im(int k) : n(k), h(size_t(k) * k, 0.f), v(size_t(k) * k, 0.5f) {} float& H(int x, int y) { return h[size_t((y + n) % n) * n + (x + n) % n]; } float& V(int x, int y) { return v[size_t((y + n) % n) * n + (x + n) % n]; } };
static void lignes(int n, const std::function<void(int)>& f) { vector<std::thread> t; for (int k = 0; k < 10; ++k) t.emplace_back([&, k] { for (int y = k; y < n; y += 10) f(y); }); for (auto& a : t) a.join(); }
static uint32_t mele(uint32_t a, uint32_t b, uint32_t s) { uint32_t h = a * 374761393u + b * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; h *= 2654435761u; return h ^ (h >> 15); }
static float al(int a, int b, uint32_t s) { return mele(uint32_t(a), uint32_t(b), s) / 4294967295.f; }
static float lisse(float a, float b, float x) { x = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return x * x * (3 - 2 * x); }
static float mix(float a, float b, float t) { return a + (b - a) * t; }
/** Bruit a gradient, periodique : f motifs par tuile. */
static float bruit(float u, float v, int f, uint32_t s)
{
	const float x = u * f, y = v * f; const int i = int(std::floor(x)), j = int(std::floor(y)); const float a = x - i, b = y - j;
	auto g = [&](int p, int q) { const float w = al(((i + p) % f + f) % f, ((j + q) % f + f) % f, s) * 6.2831853f; return std::cos(w) * (a - p) + std::sin(w) * (b - q); };
	const float k = a * a * a * (a * (a * 6 - 15) + 10), l = b * b * b * (b * (b * 6 - 15) + 10);
	return 1.5f * mix(mix(g(0, 0), g(1, 0), k), mix(g(0, 1), g(1, 1), k), l);
}
static float fbm(float u, float v, int f, int o, uint32_t s, float p = 0.5f) { float r = 0, a = 1, t = 0; for (int k = 0; k < o; ++k, f *= 2, a *= p) { r += a * bruit(u, v, f, s + k); t += a; } return r / t; }
static float crete(float u, float v, int f, int o, uint32_t s) { float r = 0, a = 1, t = 0; for (int k = 0; k < o; ++k, f *= 2, a *= 0.5f) { r += a * (1 - std::min(1.f, std::fabs(bruit(u, v, f, s + k)) * 1.9f)); t += a; } return r / t; }
struct Cel { float f1, f2, id, dx, dy; };
static Cel cellules(float u, float v, int f, uint32_t s, float gigue = 1)
{
	const float x = u * f, y = v * f; const int i = int(std::floor(x)), j = int(std::floor(y)); Cel c{ 9, 9, 0, 0, 0 };
	for (int q = -1; q <= 1; ++q) for (int p = -1; p <= 1; ++p)
	{
		const int a = ((i + p) % f + f) % f, b = ((j + q) % f + f) % f;
		const float X = i + p + 0.5f + (al(a, b, s) - 0.5f) * gigue - x, Y = j + q + 0.5f + (al(a, b, s + 1) - 0.5f) * gigue - y, d = std::sqrt(X * X + Y * Y);
		if (d < c.f1) { c.f2 = c.f1; c.f1 = d; c.id = al(a, b, s + 2); c.dx = X; c.dy = Y; } else if (d < c.f2) c.f2 = d;
	}
	return c;
}
/** metres : cote de la tuile ; pente : inclinaison qui sature la texture. Relief en metres. */
static void ecrit(Im& m, const char* nom, float metres, float pente, int flou = 5, const vector<float>* creux = nullptr)
{
	const int n = m.n; vector<uint8_t> o(size_t(n) * n * 4);
	// Creux : hauteur comparee a la moyenne du voisinage
	vector<float> b(m.h), t(b.size());
	const int r = std::max(1, n / 1024 * flou);
	for (int k = 0; k < 2; ++k)
	{
		lignes(n, [&](int y) { double s = 0; for (int x = -r; x <= r; ++x) s += b[size_t(y) * n + (x + n) % n]; for (int x = 0; x < n; ++x) { t[size_t(y) * n + x] = float(s / (2 * r + 1)); s += b[size_t(y) * n + (x + r + 1) % n] - b[size_t(y) * n + (x - r + n) % n]; } });
		lignes(n, [&](int x) { double s = 0; for (int y = -r; y <= r; ++y) s += t[size_t((y + n) % n) * n + x]; for (int y = 0; y < n; ++y) { b[size_t(y) * n + x] = float(s / (2 * r + 1)); s += t[size_t((y + r + 1) % n) * n + x] - t[size_t((y - r + n) % n) * n + x]; } });
	}
	double e = 0; for (size_t i = 0; i < b.size(); ++i) e += std::fabs(m.h[i] - b[i]); e = std::max(1e-7, e / b.size());
	double mv = 0; for (float x : m.v) mv += x; mv /= m.v.size();
	const float px = metres / n; double sat = 0;
	auto q = [](float x) { return uint8_t(std::min(255.f, std::max(0.f, x * 255 + 0.5f))); };
	for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x)
	{
		const float gx = (m.H(x + 1, y) - m.H(x - 1, y)) / (2 * px) / pente, gy = (m.H(x, y + 1) - m.H(x, y - 1)) / (2 * px) / pente;
		const size_t i = size_t(y) * n + x; uint8_t* p = &o[i * 4];
		sat += std::fabs(gx) > 1 || std::fabs(gy) > 1;
		// TGA : bleu, vert, rouge, alpha
		p[2] = q(0.5f + 0.5f * gx); p[1] = q(0.5f + 0.5f * gy); p[0] = q(creux ? (*creux)[i] : 0.72f + 0.16f * float((m.h[i] - b[i]) / e)); p[3] = q(float(m.v[i] / mv) * 0.5f);
	}
	const uint8_t en[18] = { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, uint8_t(n & 255), uint8_t(n >> 8), uint8_t(n & 255), uint8_t(n >> 8), 32, 0x28 };
	FILE* f = std::fopen((std::string("Art/") + nom + ".tga").c_str(), "wb"); std::fwrite(en, 1, 18, f); std::fwrite(o.data(), 1, o.size(), f); std::fclose(f);
	std::printf("%-14s %d px, tuile %.1f m, pentes saturees %.2f %%\n", nom, n, metres, 100 * sat / b.size());
}
#define PARTOUT(n) lignes(n, [&](int y) { for (int x = 0; x < n; ++x) { const float u = (x + 0.5f) / n, v = (y + 0.5f) / n; float &h = m.H(x, y), &c = m.V(x, y);
#define FIN } });

static void bitume()
{
	Im m(2048);
	PARTOUT(2048)
		// Gravillons enrobes : trois tailles, plus ou moins degages de la gomme
		const float us = fbm(u, v, 5, 4, 1), du = 0.0016f * bruit(u, v, 160, 7), dv = 0.0016f * bruit(u, v, 160, 8);
		h = 0; c = 0.40f + 0.10f * us;
		const int F[3] = { 210, 340, 520 }; const float Z[3] = { 0.0032f, 0.0020f, 0.0012f };
		for (int k = 0; k < 3; ++k)
		{
			const Cel e = cellules(u + du, v + dv, F[k], 20 + k * 5, 0.95f);
			const float r = 0.34f + 0.20f * al(int(e.id * 1e6f), k, 3), d = e.f1 / r;
			if (d > 1 || e.id < (k == 0 ? 0.22f : 0.35f)) continue;
			const float z = Z[k] * (0.55f + 0.45f * std::sqrt(1 - d * d)) * (0.75f + 0.5f * al(int(e.id * 1e6f), k, 4)) + us * 0.0006f;
			if (z > h) { h = z; const float g = al(int(e.id * 1e6f), k, 5); c = (0.36f + 0.42f * g * g + 0.10f * us) * mix(0.72f, 1.f, lisse(1.f, 0.6f, d)); }
		}
		h += 0.0005f * bruit(u, v, 700, 9) + 0.0012f * us;
		c += 0.05f * bruit(u, v, 900, 10);
	FIN
	ecrit(m, "T_Bitume", 2.0f, 1.6f, 4);
}
static void sable()
{
	Im m(2048);
	PARTOUT(2048)
		// Rides du vent, effacees par endroits, et grain
		const float a = fbm(u, v, 3, 4, 40), b = fbm(u, v, 3, 4, 41), k = lisse(-0.25f, 0.30f, fbm(u, v, 2, 3, 42));
		const float ph = (u * 6 + v * 27) + 2.6f * a + 1.1f * bruit(u, v, 9, 43), w = ph - std::floor(ph), q = w < 0.68f ? w / 0.68f : (1 - w) / 0.32f, s = q * q * (3 - 2 * q);
		const float g = bruit(u, v, 1000, 44), g2 = bruit(u, v, 420, 45), bo = fbm(u, v, 9, 4, 46);
		h = 0.0105f * s * k * (0.55f + 0.45f * b + 0.45f) + 0.012f * bo + 0.0007f * g + 0.0006f * g2;
		c = 0.50f + 0.10f * bo + 0.035f * (s - 0.5f) * k + 0.085f * g + 0.05f * g2 + (al(x, y, 47) > 0.996f ? 0.22f : 0.f) - (al(x, y, 48) > 0.9955f ? 0.20f : 0.f);
	FIN
	ecrit(m, "T_Sable", 3.0f, 0.75f, 12);
}
static void traces()
{
	// Plage pietinee : empreintes, buttes, a plus grande echelle
	Im m(1024);
	PARTOUT(1024) h = 0.030f * fbm(u, v, 5, 5, 60) + 0.010f * fbm(u, v, 22, 3, 61); c = 0.5f + 0.13f * fbm(u, v, 4, 5, 62); FIN
	const float M = 9.0f;
	auto pas = [&](float px, float py, float an, float tl)
	{
		const int R = int(0.30f / M * 1024);
		for (int j = -R; j <= R; ++j) for (int i = -R; i <= R; ++i)
		{
			const float X = i * M / 1024, Y = j * M / 1024, a = X * std::cos(an) + Y * std::sin(an), b = -X * std::sin(an) + Y * std::cos(an);
			auto el = [](float p, float q, float rp, float rq) { return std::sqrt(p * p / (rp * rp) + q * q / (rq * rq)); };
			const float d = std::min(el(a + 0.075f, b, 0.055f * tl, 0.042f * tl), el(a - 0.045f, b - 0.006f, 0.090f * tl, 0.052f * tl));
			const float z = d < 1 ? -0.022f * (1 - d * d * d) : 0.0085f * std::exp(-(d - 1) * (d - 1) * 18);
			m.H(int(px * 1024) + i, int(py * 1024) + j) += z; m.V(int(px * 1024) + i, int(py * 1024) + j) += z * 2.2f;
		}
	};
	for (int k = 0; k < 15; ++k)
	{
		float x = al(k, 1, 70), y = al(k, 2, 70), an = al(k, 3, 70) * 6.283f; const int n = 5 + int(al(k, 4, 70) * 7);
		for (int i = 0; i < n; ++i) { const float s = i % 2 ? 0.09f : -0.09f; pas(x - std::sin(an) * s / M, y + std::cos(an) * s / M, an + (al(k, i, 71) - 0.5f) * 0.3f, 0.92f + 0.2f * al(k, 5, 70)); x += std::cos(an) * 0.66f / M; y += std::sin(an) * 0.66f / M; an += (al(k, i, 72) - 0.5f) * 0.25f; }
	}
	ecrit(m, "T_Traces", M, 0.55f, 10);
}
static void herbe()
{
	Im m(2048); const float M = 2.4f, px = M / 2048;
	PARTOUT(2048) h = 0.010f * fbm(u, v, 12, 4, 80); c = 0.20f + 0.05f * fbm(u, v, 30, 3, 81); FIN
	// Brins poses un a un, les plus hauts recouvrent les autres
	for (int k = 0; k < 150000; ++k)
	{
		const float t = float(k) / 150000, x0 = al(k, 0, 90) * 2048, y0 = al(k, 1, 90) * 2048;
		const float tf = bruit(x0 / 2048, y0 / 2048, 7, 91), an = al(k, 2, 90) * 6.283f + tf * 1.5f, L = mix(0.045f, 0.135f, al(k, 3, 90)) * (1 + 0.5f * tf) / px, W = mix(0.0016f, 0.0036f, al(k, 4, 90)) / px, co = (al(k, 5, 90) - 0.5f) * 1.8f;
		const float z0 = 0.012f + 0.035f * t, cl = mix(0.36f, 0.72f, al(k, 6, 90)) + 0.16f * tf + (al(k, 7, 90) > 0.93f ? 0.20f : 0.f);
		float x = x0, y = y0; const int N = int(L);
		for (int i = 0; i < N; ++i)
		{
			const float s = float(i) / N, a = an + co * s, w = W * (1 - s * s) + 0.5f, z = z0 + 0.030f * std::sin(s * 2.4f) * (0.5f + t);
			x += std::cos(a); y += std::sin(a);
			const int r = int(w + 1);
			for (int q = -r; q <= r; ++q)
			{
				if (std::fabs(float(q)) > w) continue;
				const int X = int(x - std::sin(a) * q + 4096), Y = int(y + std::cos(a) * q + 4096); const float e = q / w, zz = z - 0.0016f * e * e;
				float& H = m.H(X % 2048, Y % 2048);
				if (zz > H) { H = zz; m.V(X % 2048, Y % 2048) = cl * (0.62f + 0.50f * s) * (1 - 0.18f * std::fabs(e)) * (std::fabs(e) < 0.2f ? 1.12f : 1.f); }
			}
		}
	}
	ecrit(m, "T_Herbe", M, 3.0f, 14);
}
static void terre()
{
	Im m(1024);
	PARTOUT(1024)
		const float a = fbm(u, v, 5, 7, 100, 0.58f), wx = 0.012f * bruit(u, v, 14, 101), wy = 0.012f * bruit(u, v, 14, 102), g0 = fbm(u, v, 64, 4, 103, 0.75f);
		h = 0.034f * a + 0.0045f * g0; c = 0.5f + 0.20f * a + 0.09f * g0;
		for (int k = 0; k < 3; ++k)
		{
			const int F[3] = { 26, 60, 130 }; const Cel e = cellules(u + wx * 0.6f + 0.004f * bruit(u, v, 60, 105), v + wy * 0.6f + 0.004f * bruit(u, v, 60, 106), F[k], 110 + k * 4); const int q = int(e.id * 1e6f);
			const float r = 0.10f + 0.26f * al(q, k, 6), an = al(q, k, 8) * 6.283f, X = e.dx * std::cos(an) + e.dy * std::sin(an), Y = (-e.dx * std::sin(an) + e.dy * std::cos(an)) * 1.45f, d = std::sqrt(X * X + Y * Y) / r;
			if (e.id > 0.66f && d < 1) { const float z = (k == 0 ? 0.017f : k == 1 ? 0.008f : 0.004f) * (r / 0.3f) * std::pow(1 - d * d, 0.42f); h += z; c = mix(c, 0.38f + 0.40f * al(q, k, 7), lisse(1.f, 0.75f, d)); }
		}
		const Cel f = cellules(u + wx, v + wy, 11, 120); const float g = lisse(0.035f, 0.f, f.f2 - f.f1) * lisse(0.05f, 0.35f, fbm(u, v, 4, 3, 121)); h -= 0.009f * g; c -= 0.13f * g;
	FIN
	ecrit(m, "T_Terre", 3.0f, 1.0f, 6);
}
/** Facettes inclinees, une par cellule, raccordees sur une bande etroite. */
static float facettes(float u, float v, int f, uint32_t s, float raide)
{
	const float x = u * f, y = v * f; const int i = int(std::floor(x)), j = int(std::floor(y)); float so = 0, sw = 0;
	for (int q = -1; q <= 1; ++q) for (int p = -1; p <= 1; ++p)
	{
		const int a = ((i + p) % f + f) % f, b = ((j + q) % f + f) % f;
		const float X = x - (i + p + 0.5f + (al(a, b, s) - 0.5f) * 0.9f), Y = y - (j + q + 0.5f + (al(a, b, s + 1) - 0.5f) * 0.9f);
		const float w = std::exp(-raide * std::sqrt(X * X + Y * Y)); so += w * (al(a, b, s + 2) + X * (al(a, b, s + 3) - 0.5f) * 1.7f + Y * (al(a, b, s + 4) - 0.5f) * 1.7f); sw += w;
	}
	return so / sw;
}
static void roche()
{
	Im m(1024);
	PARTOUT(1024)
		// Basalte casse : grands pans, eclats, strates, et quelques fissures seulement
		const float wx = 0.06f * fbm(u, v, 4, 5, 130), wy = 0.06f * fbm(u, v, 4, 5, 131), U = u + wx, V = v + wy;
		const float g1 = facettes(U, V, 5, 132, 16), g2 = facettes(U, V, 12, 142, 18), g3 = facettes(U, V, 31, 152, 16), r = crete(U, V, 4, 6, 140), b = fbm(u, v, 22, 6, 141, 0.62f), st = bruit(u * 1.f + 0.2f * wx, v + 0.25f * wx, 7, 143);
		const Cel e = cellules(U, V, 6, 160); const float fi = lisse(0.030f, 0.f, e.f2 - e.f1) * lisse(0.0f, 0.4f, fbm(u, v, 3, 3, 161));
		h = 0.34f * g1 + 0.15f * g2 + 0.055f * g3 + 0.15f * r + 0.05f * b + 0.03f * st - 0.07f * fi;
		c = 0.44f + 0.15f * (g1 - 0.5f) + 0.13f * (g2 - 0.5f) + 0.10f * (g3 - 0.5f) + 0.16f * (r - 0.5f) + 0.17f * b - 0.13f * fi;
	FIN
	ecrit(m, "T_Roche", 8.0f, 1.9f, 9);
}
/** Foret vue de loin : les couronnes des arbres, serrees. */
static void canopee()
{
	Im m(1024);
	PARTOUT(1024)
		h = 0; c = 0.18f;
		const int F[3] = { 9, 15, 27 }; const float Z[3] = { 6.0f, 4.2f, 2.4f };
		for (int k = 0; k < 3; ++k)
		{
			const float x = u * F[k], y = v * F[k]; const int i = int(std::floor(x)), j = int(std::floor(y));
			for (int q = -1; q <= 1; ++q) for (int p = -1; p <= 1; ++p)
			{
				const int a = ((i + p) % F[k] + F[k]) % F[k], b = ((j + q) % F[k] + F[k]) % F[k]; if (k == 0 && al(a, b, 300) < 0.35f) continue;
				const float X = i + p + 0.5f + (al(a, b, 301 + k * 9) - 0.5f) - x, Y = j + q + 0.5f + (al(a, b, 302 + k * 9) - 0.5f) - y, r = 0.50f + 0.34f * al(a, b, 303 + k * 9), d = std::sqrt(X * X + Y * Y) / (r * (1 + 0.16f * bruit(u, v, F[k] * 5, 304 + k)));
				if (d > 1) continue;
				const float z = Z[k] * (0.62f + 0.38f * std::sqrt(1 - d * d)) * (0.8f + 0.4f * al(a, b, 305 + k * 9)) + 0.62f * bruit(u, v, F[k] * 4, 306) + 0.34f * bruit(u, v, 90, 307) + 0.22f * bruit(u, v, 190, 308);
				if (z > h) { h = z; c = 0.34f + 0.34f * al(a, b, 309 + k * 9) + 0.12f * bruit(u, v, 90, 307) - 0.10f * d; }
			}
		}
	FIN
	ecrit(m, "T_Canopee", 64.0f, 1.6f, 14);
}
static void lave()
{
	Im m(1024);
	PARTOUT(1024)
		// Lave cordee : plis serres emportes par le courant, dalles et croutes
		const float wx = fbm(u, v, 3, 4, 150), wy = fbm(u, v, 3, 4, 151); const Cel e = cellules(u + wx * 0.05f, v + wy * 0.05f, 5, 152);
		const float an = e.id * 6.283f, d = std::sqrt(e.dx * e.dx + e.dy * e.dy), ph = (e.dx * std::cos(an) + e.dy * std::sin(an)) * 9 + d * 6 + wx * 3.5f + 0.7f * bruit(u, v, 26, 153);
		const float co = std::pow(0.5f + 0.5f * std::sin(ph * 3.1f), 0.7f), g = lisse(0.07f, 0.f, e.f2 - e.f1), b = fbm(u, v, 40, 4, 154);
		h = 0.085f * co * lisse(1.f, 0.15f, g) + 0.10f * e.id + 0.028f * b - 0.13f * g; c = 0.42f + 0.16f * (co - 0.5f) + 0.13f * b + 0.10f * (e.id - 0.5f) - 0.15f * g;
	FIN
	ecrit(m, "T_Lave", 6.0f, 1.7f, 8);
}
static void ecorce()
{
	Im m(1024);
	PARTOUT(1024)
		const float wx = 0.035f * fbm(u, v, 5, 4, 160); const float p = crete(u + wx, v * 0.25f + 0.13f * bruit(u, v, 4, 161), 12, 3, 162);
		const float a = 0.5f + 0.5f * std::sin((u + wx * 1.6f) * 6.2831853f * 17 + 3.5f * fbm(u, v, 6, 3, 163)), f = lisse(0.60f, 0.92f, bruit(u, v, 9, 164) * 0.5f + 0.5f), b = fbm(u, v, 48, 4, 165);
		h = 0.012f * std::pow(a, 0.6f) + 0.010f * (1 - p) + 0.004f * b - 0.004f * f; c = 0.33f + 0.28f * std::pow(a, 0.8f) + 0.12f * b + 0.10f * (0.5f - p);
	FIN
	ecrit(m, "T_Ecorce", 1.0f, 1.8f, 7);
}
static void fft(vector<std::complex<float>>& a, int n, bool col)
{
	lignes(n, [&](int k)
	{
		vector<std::complex<float>> t(n);
		for (int i = 0; i < n; ++i) t[i] = a[col ? size_t(i) * n + k : size_t(k) * n + i];
		for (int i = 1, j = 0; i < n; ++i) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(t[i], t[j]); }
		for (int l = 2; l <= n; l <<= 1) { const std::complex<float> w = std::polar(1.f, 6.2831853f / l); for (int i = 0; i < n; i += l) { std::complex<float> z(1, 0); for (int j = 0; j < l / 2; ++j) { const auto p = t[i + j], q = t[i + j + l / 2] * z; t[i + j] = p + q; t[i + j + l / 2] = p - q; z *= w; } } }
		for (int i = 0; i < n; ++i) a[col ? size_t(i) * n + k : size_t(k) * n + i] = t[i];
	});
}
static void mer()
{
	// Houle calculee sur un spectre de vent : vagues qui se croisent, jamais de sinus isole
	const int n = 1024; const float M = 40; Im m(n); vector<std::complex<float>> a(size_t(n) * n);
	for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i)
	{
		const float kx = 6.2831853f / M * (i < n / 2 ? i : i - n), ky = 6.2831853f / M * (j < n / 2 ? j : j - n), k = std::sqrt(kx * kx + ky * ky);
		if (k < 0.3f || i == n / 2 || j == n / 2) continue;
		const float Lw = 3.4f, dir = (kx * 0.35f + ky * 0.94f) / k, sp = std::exp(-1 / (k * k * Lw * Lw)) / (k * k * k * k) * (0.25f + 0.75f * dir * dir) * std::exp(-k * k * 0.0009f);
		const float r = std::sqrt(-2 * std::log(std::max(1e-6f, al(i, j, 170)))), t = 6.2831853f * al(i, j, 171);
		a[size_t(j) * n + i] = std::polar(r * std::sqrt(sp), t);
	}
	fft(a, n, false); fft(a, n, true);
	double e = 0; for (auto& z : a) e += z.real() * z.real(); e = std::sqrt(e / a.size());
	for (size_t i = 0; i < a.size(); ++i) m.h[i] = float(a[i].real() / e) * 0.085f;
	// Bleu : dentelle d'ecume. Alpha : lumiere qui danse sur le fond
	vector<float> ec(m.h.size());
	lignes(n, [&](int y) { for (int x = 0; x < n; ++x)
	{
		const float u = (x + 0.5f) / n, v = (y + 0.5f) / n, wx = 0.012f * fbm(u, v, 9, 3, 180), wy = 0.012f * fbm(u, v, 9, 3, 181);
		const Cel p = cellules(u + wx, v + wy, 26, 182), q = cellules(u - wx, v + wy, 58, 186), r = cellules(u + wy, v - wx, 120, 190);
		const float t = std::max(std::max(lisse(0.30f, 0.02f, p.f2 - p.f1), 0.85f * lisse(0.34f, 0.04f, q.f2 - q.f1)), 0.6f * lisse(0.4f, 0.05f, r.f2 - r.f1));
		ec[size_t(y) * n + x] = std::min(1.f, std::max(0.f, t * (0.72f + 0.5f * fbm(u, v, 7, 4, 194)) + 0.15f * fbm(u, v, 40, 3, 195)));
		const Cel c1 = cellules(u + 0.02f * bruit(u, v, 12, 196), v + 0.02f * bruit(u, v, 12, 197), 16, 198, 0.9f), c2 = cellules(u + 0.02f * bruit(u, v, 14, 199), v - 0.02f * bruit(u, v, 14, 200), 21, 201, 0.9f);
		const float k1 = std::exp(-(c1.f2 - c1.f1) * 9), k2 = std::exp(-(c2.f2 - c2.f1) * 9); m.V(x, y) = 0.26f + 0.55f * k1 + 0.45f * k2 + 0.8f * k1 * k2;
	} });
	ecrit(m, "T_Mer", M, 0.55f, 5, &ec);
}
static void bois()
{
	Im m(1024);
	PARTOUT(1024)
		// Veines dans le sens de la hauteur, quelques noeuds
		const float w = 0.045f * fbm(u, v, 3, 3, 210), n1 = fbm(u + w, v * 0.f + 0.31f, 26, 4, 211), fi = bruit(u + w * 0.6f, v * 0.12f + 0.2f, 170, 212), a = 0.5f + 0.5f * std::sin((u + w * 2.2f) * 6.2831853f * 11 + 4 * n1);
		h = 0.0016f * a + 0.0012f * fi + 0.0008f * bruit(u, v, 300, 213); c = 0.48f + 0.13f * (a - 0.5f) + 0.12f * fi + 0.10f * n1 + 0.05f * fbm(u, v, 6, 3, 214);
	FIN
	ecrit(m, "T_Bois", 1.0f, 0.8f, 6);
}
static void toile()
{
	Im m(512);
	PARTOUT(512)
		// Tissage : deux fils sur, deux fils sous, et quelques faux plis
		const int F = 64; const float X = u * F, Y = v * F; const int i = int(X), j = int(Y); const float a = X - i - 0.5f, b = Y - j - 0.5f; const bool s = ((i + j) / 2) % 2 == 0;
		const float fa = std::sqrt(std::max(0.f, 1 - 3.4f * a * a)), fb = std::sqrt(std::max(0.f, 1 - 3.4f * b * b)), p = fbm(u, v, 3, 4, 220);
		h = 0.00035f * (s ? fa * (0.7f + 0.3f * std::cos(b * 3)) : fb * (0.7f + 0.3f * std::cos(a * 3))) + 0.0016f * p; c = 0.46f + 0.10f * (s ? fa : fb) - 0.05f + 0.05f * p + 0.05f * al(s ? i : j, s ? 1 : 2, 221);
	FIN
	ecrit(m, "T_Toile", 0.10f, 0.9f, 5);
}
/** Peau : quadrillage fin, pores, et surtout les marbrures qui la rendent vivante. Tuile de 8 cm, comme le tissu et les cheveux. */
static void peau()
{
	Im m(512);
	PARTOUT(512)
		const float wu = u + 0.02f * bruit(u, v, 6, 240), wv = v + 0.02f * bruit(u, v, 6, 241); const Cel a = cellules(wu, wv, 72, 242), b = cellules(wu, wv, 25, 245);
		const float g = std::min(1.f, (a.f2 - a.f1) * 2.6f), po = 1 - lisse(0.05f, 0.24f, b.f1), t = fbm(u, v, 2, 4, 248), r = fbm(u, v, 5, 3, 252);
		h = 0.00005f * g - 0.00010f * po + 0.00045f * r + 0.0009f * t; c = 0.50f + 0.15f * t + 0.07f * r - 0.05f * po - 0.025f * (1 - g);
	FIN
	ecrit(m, "T_Peau", 0.08f, 0.30f, 9);
}
/** Maille du maillot : colonnes de jersey et plis souples en travers du membre. */
static void jersey()
{
	Im m(512);
	PARTOUT(512)
		const int F = 56; const float X = u * F, Y = v * F; const float a = X - std::floor(X) - 0.5f, b = Y - std::floor(Y) + 1.1f * std::fabs(a), q = b - std::floor(b) - 0.5f;
		const float bo = std::sqrt(std::max(0.f, 1 - 3.0f * q * q)) * (1 - 1.3f * std::fabs(a));
		const float w = v + 0.05f * fbm(u, v, 2, 3, 260), p = std::pow(0.5f + 0.5f * std::sin(6.2831853f * (3 * w + 0.6f * bruit(u, v, 2, 263))), 1.6f) * lisse(-0.25f, 0.35f, bruit(u, v, 2, 264)), g = fbm(u, v, 3, 3, 266);
		h = 0.00028f * bo + 0.0021f * p + 0.0016f * g; c = 0.47f + 0.07f * bo + 0.05f * g + 0.03f * p;
	FIN
	ecrit(m, "T_Jersey", 0.08f, 0.60f, 10);
}
/** Cheveux : meches fines dans le sens de la longueur. */
static void cheveux()
{
	Im m(512);
	PARTOUT(512)
		const float w = u + 0.030f * bruit(u, v, 3, 270) + 0.010f * bruit(u, v, 7, 271), f = fbm(w, v * 0.f + 0.17f, 22, 3, 272), g = fbm(w + 0.004f * bruit(u, v, 9, 276), v * 0.f + 0.63f, 90, 2, 277), l = 0.5f + 0.5f * std::sin(6.2831853f * 9 * w + 3 * f);
		h = 0.0011f * l + 0.0009f * f + 0.0004f * g; c = 0.40f + 0.16f * l + 0.22f * f + 0.26f * g;
	FIN
	ecrit(m, "T_Cheveux", 0.08f, 0.90f, 8);
}
static void tga(const char* nom, int L, int H, const vector<uint8_t>& o)
{
	const uint8_t en[18] = { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, uint8_t(L & 255), uint8_t(L >> 8), uint8_t(H & 255), uint8_t(H >> 8), 32, 0x28 };
	FILE* f = std::fopen((std::string("Art/") + nom + ".tga").c_str(), "wb"); std::fwrite(en, 1, 18, f); std::fwrite(o.data(), 1, o.size(), f); std::fclose(f); std::printf("%-14s %d x %d\n", nom, L, H);
}
static uint8_t oct(float x) { return uint8_t(std::min(255.f, std::max(0.f, x * 255 + 0.5f))); }
/** Quatre bruits independants dans une seule image : une lecture, quatre valeurs. */
static void bruits()
{
	const int n = 1024; vector<uint8_t> o(size_t(n) * n * 4);
	lignes(n, [&](int y) { for (int x = 0; x < n; ++x)
	{
		const float u = (x + 0.5f) / n, v = (y + 0.5f) / n; uint8_t* p = &o[(size_t(y) * n + x) * 4];
		p[2] = oct(0.5f + 0.80f * fbm(u, v, 5, 6, 400)); p[1] = oct(0.5f + 0.80f * fbm(u, v, 9, 6, 410)); p[0] = oct(0.5f + 0.80f * fbm(u, v, 17, 5, 420, 0.6f)); p[3] = oct(crete(u + 0.03f * bruit(u, v, 6, 431), v + 0.03f * bruit(u, v, 6, 432), 6, 5, 430));
	} });
	tga("T_Bruits", n, n, o);
}

// ------------------------------------------------------------------ Feuilles
struct Co { float r, g, b; Co operator*(float k) const { return { r * k, g * k, b * k }; } };
static Co melange(Co a, Co b, float t) { return { mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t) }; }
static Co hx(uint32_t h) { auto f = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); }; return { f(((h >> 16) & 255) / 255.f), f(((h >> 8) & 255) / 255.f), f((h & 255) / 255.f) }; }
struct Pl // une case de la planche, dessinee deux fois trop grande
{
	int L, H; vector<Co> c; vector<float> nx, ny, z, tr; uint32_t g;
	Pl(int l, int h, uint32_t s) : L(l), H(h), c(size_t(l) * h, Co{ 0, 0, 0 }), nx(size_t(l) * h, 0.f), ny(nx), z(size_t(l) * h, -1.f), tr(nx), g(s) {}
	float a() { return al(int(g++), 7, 500); }
	float e(float p, float q) { return p + (q - p) * a(); }
	void px(float x, float y, float zz, Co k, float X, float Y, float t) { const int i = int(x), j = int(y); if (i < 1 || j < 1 || i >= L - 1 || j >= H - 1) return; const size_t q = size_t(j) * L + i; if (zz < z[q]) return; z[q] = zz; c[q] = k; nx[q] = X; ny[q] = Y; tr[q] = t; }
};
enum Fo { LANCE, OVALE, OBOVALE, COEUR, LAME, PETALE_ };
static float contour(Fo f, float s)
{
	const float P = 3.14159265f; auto w = [&](float a, float b) { return std::pow(std::max(0.f, std::sin(P * std::pow(s, a))), b); };
	switch (f) { case LANCE: return w(0.80f, 0.85f) * (1 - 0.35f * s * s); case OVALE: return w(0.72f, 0.62f) * (1 - 0.30f * s * s * s); case OBOVALE: return w(1.30f, 0.60f); case COEUR: return w(0.48f, 0.62f) * (1 - 0.35f * s * s); case LAME: return std::min(1.f, s * 9) * (1 - s * s * 0.96f); default: return w(1.7f, 0.5f); }
}
struct Fe { float x, y, an, L, W; Fo f; Co k; float z = 0, courbe = 0, pli = 0.35f, d0 = 0.1f, chute = 0.5f, nerv = 26, tr = 0.8f; bool cote = true; };
static void feuille(Pl& p, Fe f)
{
	for (int k = 0; k < 9; ++k) { const float a = f.an + f.courbe * 0.5f, X = f.x + std::cos(a) * f.L, Y = f.y + std::sin(a) * f.L, m = 14 + f.W * 0.3f; if (X > m && Y > m && X < p.L - m && Y < p.H - m * 0.3f) break; if (k == 8) return; f.L *= 0.86f; f.W *= 0.94f; }
	float x = f.x, y = f.y; const int N = int(f.L * 1.7f) + 3; const float br = p.a() * 9, vie = p.a();
	for (int i = 0; i <= N; ++i)
	{
		const float s = float(i) / N, a = f.an + f.courbe * s, ca = std::cos(a), sa = std::sin(a), de = f.d0 + f.chute * s, w = f.W * 0.5f * contour(f.f, s); const int M = std::max(1, int(w * 1.7f) + 1);
		x += ca * std::cos(de) * f.L / N; y += sa * std::cos(de) * f.L / N;
		for (int j = -M; j <= M; ++j)
		{
			const float t = float(j) / M, r = std::fabs(t), ph = (t < 0 ? -1 : 1) * f.pli * (0.55f + 0.45f * r), o = f.nerv > 0 ? std::sin((s * f.L - r * w * 0.9f) / f.nerv * 6.2831853f) : 0;
			// Normale : pli de part et d'autre de la nervure, chute vers la pointe, petites nervures
			const float A = std::sin(de) + 0.13f * o * (1 - r), B = std::sin(ph);
			Co k = f.k * (0.86f + 0.20f * s + 0.05f * o + 0.10f * bruit(s * 0.9f + br * 0.1f, t * 0.4f + 0.5f, 6, 501));
			if (f.cote && r * w < 1.6f + 1.6f * (1 - s)) k = melange(k, Co{ k.r * 1.5f + 0.06f, k.g * 1.35f + 0.06f, k.b * 1.2f + 0.02f }, 0.75f);
			if (r > 0.86f) k = melange(k, Co{ k.r * 1.25f + 0.02f, k.g * 1.08f, k.b * 0.8f }, 0.6f);
			if (vie > 0.84f && s > 0.72f) k = melange(k, hx(0xB08A3A), lisse(0.72f, 1.f, s + 0.1f * bruit(s, t * 0.5f + 0.5f, 9, 502)) * 0.7f);
			p.px(x - sa * t * w, y + ca * t * w, f.z + 0.3f * (1 - r), k, ca * A - sa * B, sa * A + ca * B, f.tr * (1 - 0.35f * (r * w < 2)));
		}
	}
}
static void tige(Pl& p, float x0, float y0, float x1, float y1, float W, Co k, float z, float bomb = 0)
{
	const float dx = x1 - x0, dy = y1 - y0, L = std::sqrt(dx * dx + dy * dy); const int N = int(L * 1.6f) + 2;
	for (int i = 0; i <= N; ++i) { const float s = float(i) / N, w = W * (1 - 0.6f * s) * 0.5f, b = bomb * 4 * s * (1 - s); const int M = int(w * 1.8f) + 1; for (int j = -M; j <= M; ++j) { const float t = float(j) / M; p.px(x0 + dx * s - dy / L * (t * w + b), y0 + dy * s + dx / L * (t * w + b), z, k * (1 - 0.25f * std::fabs(t)), -dy / L * t * 0.8f, dx / L * t * 0.8f, 0.1f); } }
}
static constexpr float HAUT = -1.5707963f;
/** Rameau : feuilles tout autour d'une tige, serrees vers le bout. */
static void rameau(Pl& p, float x, float y, float an, float L, int n, Fo f, float l0, float l1, float ra, Co k0, Co k1, float z, float ouv, Co jeune, float pj, float nerv = 26, float pli = 0.35f)
{
	const float cb = p.e(-0.25f, 0.25f); tige(p, x, y, x + std::cos(an + cb * 0.5f) * L, y + std::sin(an + cb * 0.5f) * L, 9, hx(0x6B5A35), z - 3, cb * 20);
	for (int i = 0; i < n; ++i)
	{
		const float s = 0.12f + 0.88f * (i + 0.5f) / n, sg = i % 2 ? 1.f : -1.f, a = an + cb * s + sg * ouv * (1.12f - 0.72f * s) * p.e(0.75f, 1.25f), l = p.e(l0, l1) * (0.72f + 0.5f * std::sin(3.1f * s));
		const Co k = p.a() < pj ? jeune * p.e(0.8f, 1.1f) : melange(k0, k1, p.a()) * p.e(0.78f, 1.18f);
		feuille(p, { x + std::cos(an + cb * s * 0.5f) * L * s, y + std::sin(an + cb * s * 0.5f) * L * s, a, l, l * ra * p.e(0.85f, 1.15f), f, k, z + i * 0.7f + p.e(0, 2), p.e(-0.5f, 0.5f), pli * p.e(0.5f, 1.4f), p.e(-0.5f, 0.35f), p.e(0.2f, 1.0f), nerv });
	}
}
static void case_(int k, Pl& p)
{
	const float L = float(p.L), H = float(p.H); const Co jeune = hx(0xA5562E);
	switch (k)
	{
	case 0: for (int i = 0; i < 9; ++i) { const float a = HAUT + (i - 4) * 0.21f; rameau(p, L * 0.5f, H * 0.97f, a, H * p.e(0.45f, 0.80f), 13, LANCE, 190, 275, 0.21f, hx(0x2F5A1C), hx(0x5E8A2A), float(i % 3) * 12, 1.05f, jeune, i == 4 ? 0.35f : 0.05f, 22, 0.42f); } break;
	case 1: for (int i = 0; i < 12; ++i) { const float a = HAUT + (i - 5.5f) * 0.18f; rameau(p, L * 0.5f, H * 0.97f, a, H * p.e(0.42f, 0.86f), 19, LANCE, 110, 170, 0.30f, hx(0x2A5220), hx(0x55852C), float(i % 3) * 12, 0.95f, hx(0x9C6A34), 0.06f, 16); } break;
	case 2: for (int i = 0; i < 9; ++i) { const float a = HAUT + (i - 4) * 0.23f; rameau(p, L * 0.5f, H * 0.97f, a, H * p.e(0.45f, 0.82f), 13, OBOVALE, 140, 200, 0.52f, hx(0x2F5C22), hx(0x6A9430), float(i % 3) * 12, 1.0f, hx(0xA08A34), 0.07f, 24, 0.28f); } break;
	case 3: for (int i = 0; i < 12; ++i) { const float a = HAUT + (i - 5.5f) * 0.18f; rameau(p, L * 0.5f, H * 0.97f, a, H * p.e(0.42f, 0.86f), 18, OVALE, 95, 150, 0.46f, hx(0x35601E), hx(0x7A9A34), float(i % 3) * 14, 1.0f, hx(0x9AA83C), 0.12f, 18); } break;
	case 4: for (int i = 0; i < 9; ++i) { const float a = HAUT + (i - 4) * 0.23f; rameau(p, L * 0.5f, H * 0.97f, a, H * p.e(0.40f, 0.78f), 7, COEUR, 210, 300, 0.66f, hx(0x2C5C28), hx(0x5F9238), float(i % 2) * 9, 0.9f, hx(0x8FB04A), 0.12f, 34, 0.24f); } break;
	case 5: case 6:
	{
		// Flamboyant : au bout du rameau, une rosette de longues feuilles plumeuses bien separees ; les fleurs se serrent au milieu
		const int NF = k == 5 ? 13 : 11; const float cx = L * 0.5f, cy = H * 0.52f;
		tige(p, cx, H * 0.98f, cx, cy, 9, hx(0x6B5A35), -4);
		for (int i = 0; i < NF; ++i)
		{
			const float a0 = HAUT + (i + 0.5f) * 2.39996f, R = H * (i % 3 == 0 ? p.e(0.30f, 0.36f) : p.e(0.40f, 0.47f)), cb = p.e(-0.55f, 0.55f), z = i * 9.f;
			const Co kv = melange(hx(0x3F7A22), hx(0xA9CC4C), std::clamp(0.15f + 0.75f * i / NF + p.e(-0.2f, 0.2f), 0.f, 1.f));
			float x = cx + std::cos(a0) * H * 0.02f, y = cy + std::sin(a0) * H * 0.02f; const int nq = 15;
			for (int q = 0; q < nq; ++q)
			{
				const float s = (q + 0.5f) / nq, A = a0 + cb * s, X = x + std::cos(A) * R / nq, Y = y + std::sin(A) * R / nq; tige(p, x, y, X, Y, 4, hx(0x9AA84A), z);
				if (q > 1) for (int d = -1; d <= 1; d += 2)
				{
					const float B = A + d * (1.12f - 0.45f * s) + p.e(-0.07f, 0.07f), l = R * 0.235f * std::pow(std::sin(3.0f * (0.10f + s * 0.86f)), 0.8f) * p.e(0.88f, 1.1f); float u = X, v = Y; const int n = std::max(3, int(l / 7.f));
					for (int r = 0; r < n; ++r) { const float C = B - d * 0.30f * r / n; u += std::cos(C) * l / n; v += std::sin(C) * l / n; for (int e = -1; e <= 1; e += 2) feuille(p, { u, v, C + e * 0.95f, p.e(9, 12) * (1 - 0.45f * r / n), 6.0f, OVALE, kv * p.e(0.84f, 1.16f), z + 1 + p.a(), 0, 0.2f, 0, 0.3f, 0, 1.0f, false }); }
				}
				x = X; y = Y;
			}
		}
		if (k == 6) for (int i = 0; i < 64; ++i)
		{
			// Grappes : trois bouquets serres et quelques fleurs isolees
			const int g = i % 4; const float ga = HAUT + g * 2.0944f + 0.4f, gr = H * 0.17f, a = p.e(0, 6.28f), R = H * (g == 3 ? 0.36f : 0.155f) * std::sqrt(p.a());
			const float x = cx + (g == 3 ? 0 : std::cos(ga) * gr) + std::cos(a) * R, y = cy + (g == 3 ? 0 : std::sin(ga) * gr) + std::sin(a) * R, t = p.e(0, 6.28f), z = 130 + i * 3.f; const Co ro = melange(hx(0xCB1A10), hx(0xF25A1E), p.a());
			for (int q = 0; q < 5; ++q) feuille(p, { x, y, t + q * 1.2566f, p.e(48, 66), p.e(32, 42), PETALE_, q == 0 ? melange(ro, hx(0xF6D9A0), 0.45f) : ro * p.e(0.80f, 1.15f), z + q * 0.2f, p.e(-0.2f, 0.2f), 0.2f, 0.45f, -0.7f, 11, 0.95f, false });
			for (int q = 0; q < 6; ++q) { const float b = p.e(0, 6.28f); tige(p, x, y, x + std::cos(b) * 34, y + std::sin(b) * 34, 3, hx(0xF0B03A), z + 2); }
		}
		break;
	}
	case 7: // Bougainvillee : bractees minces comme du papier
		for (int i = 0; i < 12; ++i) { const float a = HAUT + (i - 5.5f) * 0.19f; rameau(p, L * 0.5f, H * 0.97f, a, H * p.e(0.45f, 0.88f), 15, OVALE, 80, 120, 0.52f, hx(0x3A6A26), hx(0x7CA038), float(i % 3) * 6, 1.0f, hx(0x9AA83C), 0.1f, 16); }
		for (int i = 0; i < 118; ++i)
		{
			const float a = HAUT + p.e(-1.0f, 1.0f), R = H * std::sqrt(p.e(0.06f, 0.80f)), x = L * 0.5f + std::cos(a) * R, y = H * 0.95f + std::sin(a) * R, t = p.e(0, 6.28f), z = 40 + i * 2.f; const Co ma = melange(hx(0xC4186E), hx(0xF062A8), p.a());
			for (int q = 0; q < 3; ++q) feuille(p, { x, y, t + q * 2.094f, p.e(50, 66), p.e(40, 50), OVALE, ma * p.e(0.85f, 1.15f), z + q * 0.2f, p.e(-0.2f, 0.2f), 0.30f, -0.2f, 0.7f, 9, 1.0f });
			p.px(x, y, z + 3, hx(0xF6EBC0), 0, 0, 0.5f); tige(p, x - 3, y, x + 4, y, 7, hx(0xF6EBC0), z + 3);
		}
		break;
	case 8: for (int i = 0; i < 12; ++i) { const float a = HAUT + (i - 5.5f) * 0.18f; rameau(p, L * 0.5f, H * 0.97f, a, H * p.e(0.42f, 0.86f), 17, OVALE, 95, 140, 0.60f, hx(0x2E6420), hx(0x74A036), float(i % 3) * 14, 1.0f, hx(0xA2B648), 0.14f, 15, 0.42f); } break;
	case 9:
	{
		// Fougere arborescente : une fronde, de bas en haut
		float x = L * 0.5f, y = H * 0.985f; const int N = 40; const float R = H * 0.80f;
		for (int q = 0; q < N; ++q)
		{
			const float s = float(q) / N, Y = y - R / N; tige(p, x, y, x, Y, 9 * (1 - s) + 3, hx(0x7E7A3A), 50); y = Y;
			for (int d = -1; d <= 1; d += 2)
			{
				const float l = L * 0.47f * std::pow(std::sin(3.1416f * (0.10f + 0.89f * s)), 0.75f), B = HAUT + d * (1.28f - 0.42f * s - 0.72f * lisse(0.72f, 1.f, s)) + p.e(-0.05f, 0.05f); float u = x, v = y; const int n = std::max(5, int(l / 8.5f)); const Co kv = melange(hx(0x3C7A24), hx(0x90BC46), s * 0.7f + 0.3f * p.a()) * p.e(0.82f, 1.1f); const float z = q + p.e(0, 6);
				for (int r = 0; r < n; ++r) { const float t = float(r) / n, C = B - d * 0.22f * t; u += std::cos(C) * l / n; v += std::sin(C) * l / n; for (int e = -1; e <= 1; e += 2) feuille(p, { u, v, C + e * 1.12f, 21 * (1 - 0.75f * t) + 5, 9.5f, OVALE, kv * p.e(0.85f, 1.12f), z + 0.5f * p.a(), 0, 0.2f, 0, 0.4f, 0, 0.95f, false }); }
			}
		}
		break;
	}
	case 10: // Palme de cocotier : longues folioles, la nervure en bas
	{
		const int N = 74; const float R = H * 0.90f; float y = H * 0.988f;
		for (int q = 0; q < N; ++q)
		{
			const float s = float(q) / N; y = H * 0.988f - R * s;
			for (int d = -1; d <= 1; d += 2)
			{
				if (s < 0.055f) continue;
				const float l = L * 0.60f * std::pow(std::sin(3.1416f * (0.075f + 0.90f * s)), 0.60f) * p.e(0.9f, 1.05f), B = HAUT + d * (1.02f - 0.42f * s - 0.50f * lisse(0.80f, 1.f, s)) + p.e(-0.045f, 0.045f);
				const Co kv = (p.a() < 0.06f ? hx(0xB59A48) : melange(hx(0x446F20), hx(0x9DB63E), 0.25f + 0.5f * s + 0.25f * p.a())) * p.e(0.80f, 1.14f);
				feuille(p, { L * 0.5f, y, B, l, p.e(17, 21), LAME, kv, q + p.e(0, 3), d * p.e(0.05f, 0.32f), 0.75f, 0.0f, p.e(0.3f, 0.9f), 0, 0.85f });
			}
		}
		tige(p, L * 0.5f, H * 0.995f, L * 0.5f, H * 0.09f, 22, hx(0xB4AE58), 200);
		break;
	}
	case 11: // Bananier : limbe large, nervures paralleles, dechirures du vent
	{
		const float R = H * 0.97f, y0 = H * 0.988f, W = L * 0.47f; const int N = int(R * 1.6f); float dec[2][64]; for (auto& a : dec) for (float& x : a) x = p.a();
		for (int i = 0; i <= N; ++i)
		{
			const float s = float(i) / N, y = y0 - R * s, w = W * std::pow(std::max(0.f, std::sin(3.1416f * std::pow(s, 0.86f))), 0.42f); const int M = int(w * 1.6f) + 1;
			for (int j = -M; j <= M; ++j)
			{
				const float t = float(j) / M, r = std::fabs(t), q = s * 24 - r * w / R * 24 * 0.42f + 0.10f * bruit(s, t * 0.5f + 0.5f, 26, 504); const int b = int(std::floor(q)); const float f = q - b, prof = dec[t < 0][(b + 64) % 64]; // chaque lambeau suit les nervures
				if (b >= 0 && prof > 0.30f && r > 1.12f - 0.95f * prof && std::fabs(f - 0.5f) > 0.5f - 0.30f * (r + 0.95f * prof - 1.12f) * (0.4f + dec[t < 0][(b + 81) % 64])) continue;
				if (r > 0.965f + 0.035f * bruit(s, 0.3f, 34, 505)) continue;
				const float o = std::sin(q * 6.2831853f * 5), on = dec[t < 0][(b + 65) % 64] - 0.5f;
				Co k = melange(hx(0x4F8A22), hx(0x93B93A), 0.35f + 0.35f * s + 0.25f * bruit(s, t * 0.5f + 0.5f, 7, 503)) * (0.94f + 0.05f * o + 0.16f * on * (prof > 0.30f));
				if (r > 0.94f) k = melange(k, hx(0xA98A42), 0.65f); if (r * w < 9 * (1.15f - s)) k = hx(0xC6CF78);
				p.px(L * 0.5f + t * w, y + r * w * 0.06f, 1 - r * 0.2f, k, (t < 0 ? -1 : 1) * 0.28f, 0.10f * o + 0.75f * on * (prof > 0.30f) * r, 0.95f);
			}
		}
		break;
	}
	case 12: case 13: // Touffes d'herbe : verte et grasse, puis haute et seche
		for (int i = 0; i < (k == 12 ? 95 : 74); ++i)
		{
			const float x = L * 0.5f + p.e(-0.20f, 0.20f) * L, a = HAUT + (x / L - 0.5f) * 2.1f + p.e(-0.30f, 0.30f), l = H * (k == 12 ? p.e(0.40f, 0.86f) : p.e(0.45f, 0.93f)); const Co kv = k == 12 ? melange(hx(0x4E7A1E), hx(0xA4B84A), p.a()) : melange(hx(0x8E8A34), hx(0xDCC478), p.a());
			feuille(p, { x, H * 0.99f, a, l, p.e(13, 23) * (k == 12 ? 1.f : 0.72f), LAME, kv * p.e(0.75f, 1.15f), float(i), p.e(-0.75f, 0.75f), 0.5f, 0, p.e(0.1f, 0.7f), 0, 0.9f });
			if (k == 13 && i % 4 == 0) { const float cb = p.e(-0.18f, 0.18f), X = x + std::cos(a + cb) * l * 0.93f, Y = H * 0.99f + std::sin(a + cb) * l * 0.93f; tige(p, x, H * 0.99f, X, Y, 6, hx(0xC8AC62), i + 0.5f, 0); for (int q = 0; q < 16; ++q) feuille(p, { mix(X, x, q * 0.012f), mix(Y, H * 0.99f, q * 0.012f), a + (q % 2 ? 1 : -1) * p.e(0.15f, 0.6f), 38, 10, OVALE, hx(0xE6D09A) * p.e(0.8f, 1.1f), i + 1.f, 0, 0.3f, 0, 0.4f, 0, 0.9f, false }); }
		}
		break;
	}
}
static void feuilles()
{
	// Planche 4 x 4 : palme et bananier occupent deux cases en hauteur
	const int n = 2048, C = 512; vector<uint8_t> A(size_t(n) * n * 4), N(size_t(n) * n * 4);
	struct Ca { int x, y, h; }; static const Ca G[14] = { {0,0,1},{1,0,1},{2,0,1},{3,0,1},{0,1,1},{1,1,1},{2,1,1},{3,1,1},{0,2,1},{1,2,1},{3,2,2},{2,2,2},{0,3,1},{1,3,1} };
	vector<std::thread> fil;
	for (int k = 0; k < 14; ++k) fil.emplace_back([&, k]
	{
		const int w = C * 2, h = C * 2 * G[k].h; Pl p(w, h, 1000 + k * 7919); case_(k, p);
		// Ombre des feuilles du dessus sur celles du dessous
		vector<float> b(p.z), t(b.size()); const int R = 13;
		for (float& x : b) x = std::max(0.f, x);
		float zm = 1; for (float x : b) zm = std::max(zm, x);
		for (int q = 0; q < 2; ++q)
		{
			for (int y = 0; y < h; ++y) { double s = 0; for (int x = -R; x <= R; ++x) s += b[size_t(y) * w + std::clamp(x, 0, w - 1)]; for (int x = 0; x < w; ++x) { t[size_t(y) * w + x] = float(s / (2 * R + 1)); s += b[size_t(y) * w + std::min(w - 1, x + R + 1)] - b[size_t(y) * w + std::max(0, x - R)]; } }
			for (int x = 0; x < w; ++x) { double s = 0; for (int y = -R; y <= R; ++y) s += t[size_t(std::clamp(y, 0, h - 1)) * w + x]; for (int y = 0; y < h; ++y) { b[size_t(y) * w + x] = float(s / (2 * R + 1)); s += t[size_t(std::min(h - 1, y + R + 1)) * w + x] - t[size_t(std::max(0, y - R)) * w + x]; } }
		}
		const int W2 = w / 2, H2 = h / 2; struct Px { float r, g, b, a, x, y, o, t; }; vector<Px> o(size_t(W2) * H2);
		for (int y = 0; y < H2; ++y) for (int x = 0; x < W2; ++x)
		{
			Px q{}; for (int d = 0; d < 4; ++d) { const size_t i = size_t(y * 2 + d / 2) * w + x * 2 + d % 2; if (p.z[i] < -0.5f) continue; const float om = std::clamp(1.f - 1.7f * std::max(0.f, b[i] - p.z[i]) / zm - 0.30f * (1 - p.z[i] / zm), 0.28f, 1.f); q.r += p.c[i].r; q.g += p.c[i].g; q.b += p.c[i].b; q.x += p.nx[i]; q.y += p.ny[i]; q.o += om; q.t += p.tr[i]; q.a += 1; }
			if (q.a > 0) { q.r /= q.a; q.g /= q.a; q.b /= q.a; q.x /= q.a; q.y /= q.a; q.o /= q.a; q.t /= q.a; } q.a /= 4; o[size_t(y) * W2 + x] = q;
		}
		// La couleur deborde hors du contour : pas de lisere sombre sur les bords
		vector<uint8_t> pl(o.size()); for (size_t i = 0; i < o.size(); ++i) pl[i] = o[i].a > 0;
		for (int it = 0; it < 40; ++it) { const auto o2 = o; const auto p2 = pl; for (int y = 0; y < H2; ++y) for (int x = 0; x < W2; ++x) { const size_t i = size_t(y) * W2 + x; if (p2[i]) continue; Px s{}; int m = 0; for (int d = 0; d < 9; ++d) { const int X = x + d % 3 - 1, Y = y + d / 3 - 1; if (X < 0 || Y < 0 || X >= W2 || Y >= H2) continue; const size_t j = size_t(Y) * W2 + X; if (!p2[j]) continue; s.r += o2[j].r; s.g += o2[j].g; s.b += o2[j].b; s.x += o2[j].x; s.y += o2[j].y; s.o += o2[j].o; s.t += o2[j].t; ++m; } if (m) { o[i] = { s.r / m, s.g / m, s.b / m, 0, s.x / m, s.y / m, s.o / m, s.t / m }; pl[i] = 1; } } }
		double mr = 0, mg = 0, mb = 0, ma = 0; for (auto& q : o) { mr += q.r * q.a; mg += q.g * q.a; mb += q.b * q.a; ma += q.a; }
		auto sr = [](float v) { return oct(v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f); };
		for (int y = 0; y < H2; ++y) for (int x = 0; x < W2; ++x)
		{
			Px q = o[size_t(y) * W2 + x]; if (!pl[size_t(y) * W2 + x]) q = { float(mr / ma), float(mg / ma), float(mb / ma), 0, 0, 0, 0.8f, 0.8f };
			const size_t i = (size_t(G[k].y * C + y) * n + G[k].x * C + x) * 4; A[i + 2] = sr(q.r); A[i + 1] = sr(q.g); A[i] = sr(q.b); A[i + 3] = oct(q.a); N[i + 2] = oct(0.5f + 0.5f * std::clamp(q.x, -1.f, 1.f)); N[i + 1] = oct(0.5f + 0.5f * std::clamp(q.y, -1.f, 1.f)); N[i] = oct(q.o); N[i + 3] = oct(q.t);
		}
		std::printf("  case %2d : %4.1f %% couverts\n", k, 100 * ma / o.size());
	});
	for (auto& t : fil) t.join();
	tga("T_Feuilles", n, n, A); tga("T_FeuillesN", n, n, N);
}
int main(int c, char** v)
{
	struct { const char* n; void (*f)(); } T[] = { {"bitume",bitume},{"sable",sable},{"traces",traces},{"herbe",herbe},{"terre",terre},{"roche",roche},{"canopee",canopee},{"lave",lave},{"ecorce",ecorce},{"mer",mer},{"bois",bois},{"toile",toile},{"peau",peau},{"jersey",jersey},{"cheveux",cheveux},{"bruits",bruits},{"feuilles",feuilles} };
	for (auto& t : T) { bool ok = c < 2; for (int i = 1; i < c; ++i) ok |= std::string(v[i]) == t.n; if (ok) t.f(); }
}
