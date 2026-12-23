#pragma once
// Allegement des corps : on sculpte fin, puis on replie une a une les aretes qui changent le moins la silhouette (quadriques d'erreur).
// Jamais de trou, meme sur un poignet, et les limites de couleur restent nettes. Fichier independant d'Unreal.
#include "MsfBody.h"
#include <cstring>
#include <queue>
#include <unordered_map>

namespace corps
{
class Allege
{
	/** Somme des carres des distances a des plans. */
	struct Quadrique
	{
		double xx = 0, xy = 0, xz = 0, yy = 0, yz = 0, zz = 0, x = 0, y = 0, z = 0, c = 0, w = 0;
		void plan(V3 n, V3 o, double k)
		{
			const double a = n.x, b = n.y, e = n.z, d = -(a * o.x + b * o.y + e * o.z);
			xx += k * a * a; xy += k * a * b; xz += k * a * e; yy += k * b * b; yz += k * b * e; zz += k * e * e;
			x += k * a * d; y += k * b * d; z += k * e * d; c += k * d * d; w += k;
		}
		void plus(const Quadrique& o) { xx += o.xx; xy += o.xy; xz += o.xz; yy += o.yy; yz += o.yz; zz += o.zz; x += o.x; y += o.y; z += o.z; c += o.c; w += o.w; }
		double erreur(V3 o) const
		{
			const double a = o.x, b = o.y, e = o.z;
			return std::max(0.0, a * (xx * a + 2 * (xy * b + xz * e + x)) + b * (yy * b + 2 * (yz * e + y)) + e * (zz * e + 2 * z) + c);
		}
		/** Point le plus proche de tous les plans, retenu pres de m quand il est mal defini. */
		V3 fond(V3 m) const
		{
			const double r = 0.004 * (xx + yy + zz) + 1e-12, A = xx + r, B = yy + r, C = zz + r, p = r * m.x - x, q = r * m.y - y, s = r * m.z - z;
			const double c0 = B * C - yz * yz, c1 = xz * yz - xy * C, c2 = xy * yz - xz * B, det = A * c0 + xy * c1 + xz * c2;
			if (std::fabs(det) < 1e-30) return m;
			return V3((c0 * p + c1 * q + c2 * s) / det, (c1 * p + (A * C - xz * xz) * q + (xy * xz - A * yz) * s) / det, (c2 * p + (xy * xz - A * yz) * q + (A * B - xy * xy) * s) / det);
		}
	};
	struct Pli { double cout; int u, v; uint32_t su, sv; V3 o; bool operator<(const Pli& b) const { return cout > b.cout; } };
	struct Hache { size_t operator()(const V3& a) const { uint32_t b[3]; std::memcpy(b, &a, 12); return size_t(b[0] * 73856093u ^ b[1] * 19349663u ^ b[2] * 83492791u); } };
	struct Pareil { bool operator()(const V3& a, const V3& b) const { return a.x == b.x && a.y == b.y && a.z == b.z; } };

	std::vector<V3> pos, nor;
	std::vector<Quadrique> som;
	std::vector<int> tri, coul, part;   // trois sommets, couleur et partie du corps de chaque triangle
	std::vector<int> prem, suiv;        // coins de chaque sommet, en liste
	std::vector<uint32_t> age;
	std::vector<int> vu;
	std::vector<C4> pal;
	std::priority_queue<Pli> tas;
	int marque = 0, reste = 0;

	static bool meme(const C4& a, const C4& b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a && a.m == b.m; }
	bool mort(int coin) const { return coul[size_t(coin / 3)] < 0; }
	template<class F> void autour(int v, F f)
	{
		int* lien = &prem[size_t(v)];
		while (*lien >= 0)
		{
			const int c = *lien;
			if (mort(c)) { *lien = suiv[size_t(c)]; continue; }
			f(c);
			lien = &suiv[size_t(c)];
		}
	}
	int autre(int c, int k) const { const int t = c / 3; return tri[size_t(t * 3 + (c - t * 3 + k) % 3)]; }

	void propose(int u, int v)
	{
		Quadrique s = som[size_t(u)];
		s.plus(som[size_t(v)]);
		const V3 a = pos[size_t(u)], b = pos[size_t(v)], m = mix(a, b, 0.5), e = b - a;
		const double l2 = dot(e, e);
		V3 o = s.fond(m);
		if (dot(o - m, o - m) > l2) o = m;
		double c = s.erreur(o);
		for (const V3& x : { a, b }) { const double d = s.erreur(x); if (d < c) { c = d; o = x; } }
		// A erreur egale, les aretes courtes d'abord : les triangles restent bien formes.
		tas.push({ c / std::max(1e-9, s.w) + 2e-5 * l2, u, v, age[size_t(u)], age[size_t(v)], o });
	}
	/** Un triangle qui se retourne ou s'ecrase interdit le pli. */
	bool tient(int u, int v, V3 o)
	{
		bool ok = true;
		autour(u, [&](int c)
		{
			const int i = autre(c, 1), j = autre(c, 2);
			if (!ok || i == v || j == v) return;
			const V3 a = pos[size_t(i)], b = pos[size_t(j)], n0 = cross(a - pos[size_t(u)], b - pos[size_t(u)]), n1 = cross(a - o, b - o);
			const float l0 = len(n0), l1 = len(n1), g1 = std::max(dot(a - o, a - o), std::max(dot(b - o, b - o), dot(a - b, a - b)));
			if (dot(n0, n1) < 0.25f * l0 * l1 || l1 < 0.02f * g1) ok = false;
		});
		return ok;
	}
	bool plie(const Pli& x)
	{
		const int u = x.u, v = x.v;
		// Voisins communs : exactement ceux des triangles qui disparaissent, sinon la surface se pincerait.
		int partages = 0, communs = 0, mince = 0, op[4] = { -1, -1, -1, -1 };
		marque += 2;
		autour(u, [&](int c) { for (int k = 1; k < 3; ++k) vu[size_t(autre(c, k))] = marque; });
		autour(v, [&](int c)
		{
			const int i = autre(c, 1), j = autre(c, 2);
			if (i == u || j == u) { if (partages < 4) op[partages] = i == u ? j : i; ++partages; }
			for (int w : { i, j }) if (w != u && vu[size_t(w)] == marque) { vu[size_t(w)] = marque + 1; ++communs; }
		});
		if (partages != 2 || communs != 2) return false;
		for (int k = 0; k < 2; ++k) { int n = 0; autour(op[k], [&](int) { ++n; }); if (n <= 3) ++mince; }
		if (mince) return false;
		if (!tient(u, v, x.o) || !tient(v, u, x.o)) return false;
		const V3 e = pos[size_t(v)] - pos[size_t(u)];
		const float t = sat(dot(x.o - pos[size_t(u)], e) / std::max(1e-9f, dot(e, e)));
		nor[size_t(u)] = norm(mix(nor[size_t(u)], nor[size_t(v)], t));
		pos[size_t(u)] = x.o;
		som[size_t(u)].plus(som[size_t(v)]);
		int dernier = -1;
		autour(v, [&](int c)
		{
			if (autre(c, 1) == u || autre(c, 2) == u) { coul[size_t(c / 3)] = -1; --reste; return; }
			tri[size_t(c)] = u;
			dernier = c;
		});
		// La liste de v rejoint celle de u
		if (dernier >= 0)
		{
			int c = prem[size_t(v)];
			while (c >= 0 && mort(c)) c = suiv[size_t(c)];
			prem[size_t(v)] = c;
			int fin = c;
			while (suiv[size_t(fin)] >= 0) fin = suiv[size_t(fin)];
			suiv[size_t(fin)] = prem[size_t(u)];
			prem[size_t(u)] = c;
		}
		prem[size_t(v)] = -1;
		++age[size_t(u)]; ++age[size_t(v)];
		marque += 2;
		vu[size_t(u)] = marque;
		std::vector<int>& w = voisins;
		w.clear();
		autour(u, [&](int c) { for (int k = 1; k < 3; ++k) { const int i = autre(c, k); if (vu[size_t(i)] != marque) { vu[size_t(i)] = marque; w.push_back(i); } } });
		for (int i : w) propose(u, i);
		return true;
	}
	std::vector<int> voisins;

public:
	explicit Allege(const Mesh& m)
	{
		std::unordered_map<V3, int, Hache, Pareil> carte;
		carte.reserve(m.p.size() * 2);
		std::vector<int> id(m.p.size());
		for (size_t i = 0; i < m.p.size(); ++i)
		{
			const auto r = carte.emplace(m.p[i], int(pos.size()));
			id[i] = r.first->second;
			if (r.second) { pos.push_back(m.p[i]); nor.push_back(m.n[i]); } else nor[size_t(id[i])] = nor[size_t(id[i])] + m.n[i];
		}
		for (V3& n : nor) n = norm(n);
		const size_t V = pos.size();
		som.resize(V); age.assign(V, 0); vu.assign(V, 0); prem.assign(V, -1);
		int derniere = 0;
		for (size_t i = 0; i + 2 < m.t.size(); i += 3)
		{
			const int a = id[size_t(m.t[i])];
			int b = id[size_t(m.t[i + 1])], c = id[size_t(m.t[i + 2])];
			if (a == b || b == c || a == c) continue;
			// Toutes les faces dans le meme sens
			if (dot(cross(pos[size_t(b)] - pos[size_t(a)], pos[size_t(c)] - pos[size_t(a)]), nor[size_t(a)] + nor[size_t(b)] + nor[size_t(c)]) < 0) std::swap(b, c);
			const C4& k = m.c[size_t(m.t[i])];
			if (pal.empty() || !meme(pal[size_t(derniere)], k))
			{
				derniere = 0;
				while (derniere < int(pal.size()) && !meme(pal[size_t(derniere)], k)) ++derniere;
				if (derniere == int(pal.size())) pal.push_back(k);
			}
			tri.push_back(a); tri.push_back(b); tri.push_back(c);
			coul.push_back(derniere);
			part.push_back(i / 3 < m.tp.size() ? m.tp[i / 3] : -1);
		}
		suiv.resize(tri.size());
		for (int c = int(tri.size()) - 1; c >= 0; --c) { suiv[size_t(c)] = prem[size_t(tri[size_t(c)])]; prem[size_t(tri[size_t(c)])] = c; }
		reste = int(coul.size());
		for (size_t t = 0; t < coul.size(); ++t)
		{
			const V3 a = pos[size_t(tri[t * 3])], b = pos[size_t(tri[t * 3 + 1])], c = pos[size_t(tri[t * 3 + 2])], n = cross(b - a, c - a);
			const float l = len(n);
			if (l < 1e-9f) continue;
			for (size_t k = 0; k < 3; ++k) som[size_t(tri[t * 3 + k])].plan(n * (1.0 / l), a, l * 0.5);
		}
		// Limites de couleur : un plan debout sur l'arete la retient en place. On en profite pour proposer chaque arete une fois.
		for (int v = 0; v < int(V); ++v) autour(v, [&](int c)
		{
			const int w = autre(c, 1);
			int face = -1;
			autour(w, [&](int d) { if (autre(d, 1) == v) face = d / 3; });
			const int ici = c / 3;
			if (face >= 0 && coul[size_t(face)] == coul[size_t(ici)]) return;
			const V3 a = pos[size_t(v)], b = pos[size_t(w)], o = pos[size_t(autre(c, 2))], n = cross(b - a, o - a), d = cross(b - a, n);
			const double k = 4.0 * dot(b - a, b - a);
			if (len(d) < 1e-9f) return;
			som[size_t(v)].plan(norm(d), a, k); som[size_t(w)].plan(norm(d), a, k);
		});
		for (int v = 0; v < int(V); ++v) autour(v, [&](int c) { const int w = autre(c, 1); if (v < w) propose(v, w); });
	}

	/** Replie tant que l'erreur reste sous « erreur » (cm), et toujours jusqu'a passer sous « maxi » triangles ; jamais sous « mini ». */
	int jusqua(int mini, int maxi, double erreur)
	{
		const double e2 = erreur * erreur;
		while (!tas.empty() && reste > mini)
		{
			const Pli x = tas.top();
			if (age[size_t(x.u)] != x.su || age[size_t(x.v)] != x.sv) { tas.pop(); continue; }
			if (x.cout > e2 && reste <= maxi) break;
			tas.pop();
			plie(x);
		}
		return reste;
	}

	/** Le corps allege. Le grain (tour, longueur) est relu sur la forme finale : il suit chaque membre. */
	Mesh rendre(const Corps& qui) const
	{
		struct Coin { int c, p, tour, id, suivant; };
		std::vector<Coin> coins;
		std::vector<int> tete(pos.size(), -1), chez(pos.size(), -2);
		Mesh o;
		coins.reserve(pos.size() * 2);
		for (size_t t = 0; t < coul.size(); ++t)
		{
			if (coul[t] < 0) continue;
			V2 g[3];
			float tour = 0;
			for (size_t k = 0; k < 3; ++k) g[k] = qui.grain(pos[size_t(tri[t * 3 + k])], part[t], tour);
			const float haut = std::max(g[0].x, std::max(g[1].x, g[2].x)), bas = std::min(g[0].x, std::min(g[1].x, g[2].x));
			const bool coupe = tour > 0 && haut - bas > tour * 0.5f; // a cheval sur le raccord : on fait le tour
			int r[3];
			for (size_t k = 0; k < 3; ++k)
			{
				const int v = tri[t * 3 + k], w = coupe && g[k].x < 0 ? 1 : 0;
				if (chez[size_t(v)] == -2) chez[size_t(v)] = part[t];
				int e = tete[size_t(v)];
				while (e >= 0 && (coins[size_t(e)].c != coul[t] || coins[size_t(e)].p != part[t] || coins[size_t(e)].tour != w)) e = coins[size_t(e)].suivant;
				if (e < 0)
				{
					e = int(coins.size());
					coins.push_back({ coul[t], part[t], w, o.add(pos[size_t(v)], nor[size_t(v)], pal[size_t(coul[t])]), tete[size_t(v)] });
					o.uv.back() = V2{ g[k].x + float(w) * tour, g[k].y };
					o.pp.push_back(chez[size_t(v)]);
					tete[size_t(v)] = e;
				}
				r[k] = coins[size_t(e)].id;
			}
			o.tri(r[0], r[1], r[2]);
		}
		return o;
	}
};
} // namespace corps
