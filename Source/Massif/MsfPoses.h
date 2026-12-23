#pragma once
// Poses de sport et de plage. Meme repere que MsfBody.h : pieds au sol a Z = 0, regard vers +X.
#include "MsfBody.h"

namespace corps
{
enum Geste { DEBOUT, HANCHE, MARCHE, SALUT, ACCLAME, APPLAUDIT, PLANCHE, ASSIS, ALLONGE, RECEPTION, PASSE, SMASH, CONTRE, RAQUETTE, SQUAT, SOULEVE, KETTLE, TRAINEAU, WALLBALL, POMPE, VENDEUR, BOIT, PANCARTE, NB_GESTES, TRACTE, COURSE, PRET, ELAN, FRAPPE };

inline M3 pied(double yaw, double pitch = 0) { return rot(yaw, pitch); }

inline Pose pose(const Look& l, Geste g)
{
	const Prop p = prop(l);
	Pose q = debout(l);
	const double H = p.hip, ep = p.epaule, s = l.taille, c = p.cheville;
	auto jambe = [&](int i, V3 a, V3 k, M3 m) { q.cheville[i] = a; q.genou[i] = k; q.fp[i] = m; };
	auto bras = [&](int i, V3 w, V3 e, V3 doigts, V3 dos, double po = 0.15) { q.main[i] = w; q.coude[i] = e; q.fm[i] = face(doigts, dos); q.poing[i] = po; };
	switch (g)
	{
	case HANCHE: // appui sur une jambe, main sur la hanche
		q.bassin = V3(0, 3.2, H - 1.2); q.fb = rot(4, 4, -5); q.ft = rot(-4, -3, 4); q.fh = rot(-18, 4, -3);
		jambe(1, V3(0, 6.5, c), V3(1, 0.1, 0), pied(14)); jambe(0, V3(9, -13, c), V3(1, -0.4, 0), pied(-22));
		bras(1, q.bassin + V3(1.5, 17.5 * s, 11), V3(-0.55, 1, -0.1), V3(0.75, -0.7, -0.25), V3(-0.1, 0.6, 0.8), 0.35);
		bras(0, V3(6, -ep - 7, H - 4), V3(-1, -0.4, 0), V3(0.2, 0.05, -1), V3(0.2, -1, 0));
		break;
	case MARCHE:
		q.bassin = V3(0, 0, H - 2.5); q.fb = rot(6, 5); q.ft = rot(-7, 2); q.fh = rot(5, 2);
		jambe(1, V3(24, 6, c + 1.5), V3(1, 0, 0), pied(4, -14)); jambe(0, V3(-27, -6, c + 6), V3(1, 0, 0), pied(-4, 34));
		bras(0, V3(24, -ep - 3, H + 5), V3(-1, -0.3, -0.2), V3(0.7, 0.1, -0.7), V3(0.4, -1, 0.3), 0.3);
		bras(1, V3(-19, ep + 5, H + 1), V3(-1, 0.3, 0.1), V3(-0.35, 0, -1), V3(-0.2, 1, 0), 0.3);
		break;
	case SALUT:
		q = pose(l, HANCHE);
		q.fh = rot(8, -4, 4);
		bras(0, V3(12, -ep - 21, H + 77), V3(-0.2, -1, -0.6), V3(0.05, -0.12, 1), V3(-1, 0, 0), 0.05);
		break;
	case ACCLAME:
		q.bassin = V3(0, 0, H + 1.5); q.fb = rot(0, 2); q.ft = rot(0, -10); q.fh = rot(0, -14);
		jambe(0, V3(-4, -14, c + 4), V3(1, -0.3, 0), pied(-12, 18)); jambe(1, V3(5, 14, c + 4), V3(1, 0.3, 0), pied(12, 18));
		bras(0, V3(4, -ep - 19, H + 101), V3(-0.4, -1, 0), V3(0.1, -0.25, 1), V3(-0.4, -1, 0), 0.95); bras(1, V3(10, ep + 16, H + 103), V3(-0.4, 1, 0), V3(0.1, 0.22, 1), V3(-0.4, 1, 0), 0.95);
		break;
	case APPLAUDIT:
		q.bassin = V3(0, 0, H - 1.5); q.ft = rot(0, 2); q.fh = rot(-10, 0);
		jambe(0, V3(-2, -11, c), V3(1, -0.2, 0), pied(-12)); jambe(1, V3(4, 11, c), V3(1, 0.2, 0), pied(14));
		bras(0, V3(27, -7, H + 40), V3(-0.4, -1, -0.8), V3(0.55, 0.2, 0.8), V3(0, -1, 0.1), 0.05); bras(1, V3(28, 7, H + 40), V3(-0.4, 1, -0.8), V3(0.6, -0.2, 0.75), V3(0, 1, 0.1), 0.05);
		break;
	case PLANCHE: // planche de surf sous le bras droit
		q = pose(l, MARCHE);
		bras(1, V3(8, ep + 13, H - 6), V3(-1, 0.6, 0), V3(0.35, -0.15, -1), V3(0.1, 1, 0), 0.4);
		break;
	case ASSIS: // sur une serviette, jambes serrees et allongees, en appui arriere, visage au soleil
		q.bassin = V3(0, 0, 11 * s); q.fb = rot(0, -22); q.ft = rot(0, -20); q.fh = rot(-18, 4);
		jambe(0, V3((p.cuisse + p.tibia) * 0.985, -3.4, 5.5), V3(0.1, 0.62, 0.45), pied(-3, -62)); jambe(1, V3((p.cuisse + p.tibia) * 0.965, 3.6, 5.5), V3(0.1, -0.62, 0.45), pied(3, -58));
		bras(0, V3(-33, -ep - 8, 4), V3(-1, -0.4, 0.3), V3(-0.45, -0.7, -0.05), V3(-0.1, 0, 1), 0.02); bras(1, V3(-33, ep + 8, 4), V3(-1, 0.4, 0.3), V3(-0.45, 0.7, -0.05), V3(-0.1, 0, 1), 0.02);
		break;
	case ALLONGE: // sur le ventre, en appui sur les coudes, livre devant
		q.bassin = V3(0, 0, 10.5 * s); q.fb = rot(0, 90); q.ft = rot(0, 62); q.fh = rot(0, 20);
		jambe(0, V3(-78, -9, 9), V3(0, 0, -1), pied(0, 95)); jambe(1, V3(-46, 9, 38), V3(-0.4, 0, -1), pied(0, 160));
		bras(0, V3(66, -10, 7), V3(-0.3, -0.5, -1), V3(0.8, 0.5, -0.1), V3(0, -0.4, 1), 0.3); bras(1, V3(66, 10, 7), V3(-0.3, 0.5, -1), V3(0.8, -0.5, -0.1), V3(0, 0.4, 1), 0.3);
		break;
	case RECEPTION: // manchette
		q.bassin = V3(-10, 0, H - 25); q.fb = rot(0, 36); q.ft = rot(0, 44); q.fh = rot(0, -4);
		jambe(0, V3(12, -21, c), V3(1, -0.3, 0), pied(-8)); jambe(1, V3(-9, 20, c + 3), V3(1, 0.3, 0), pied(12, 14));
		bras(0, V3(53, -2.6, H - 20), V3(0, -0.4, -1), V3(0.9, 0.12, -0.42), V3(0.1, -1, 0.35), 0.75); bras(1, V3(53, 2.6, H - 20), V3(0, 0.4, -1), V3(0.9, -0.12, -0.42), V3(0.1, 1, 0.35), 0.75);
		break;
	case PASSE: // passe haute
		q.bassin = V3(0, 0, H - 9); q.fb = rot(0, 8); q.ft = rot(0, -10); q.fh = rot(0, -34);
		jambe(0, V3(14, -14, c), V3(1, -0.2, 0), pied(-6)); jambe(1, V3(-14, 13, c + 4), V3(1, 0.2, 0), pied(10, 18));
		bras(0, V3(17, -11, H + 87), V3(0.35, -1, -0.2), V3(-0.15, 0.25, 1), V3(-0.8, -0.3, -0.1), 0.12); bras(1, V3(17, 11, H + 87), V3(0.35, 1, -0.2), V3(-0.15, -0.25, 1), V3(-0.8, 0.3, -0.1), 0.12);
		break;
	case SMASH: // en l'air, bras droit arme
		q.bassin = V3(0, 0, H + 52); q.fb = rot(16, -10); q.ft = rot(34, -22, -8); q.fh = rot(4, -16);
		jambe(0, V3(-25, -8, 80), V3(1, -0.1, -0.2), pied(0, 62)); jambe(1, V3(-46, 11, 98), V3(1, 0.15, -0.5), pied(0, 82));
		bras(1, V3(-15, ep + 14, H + 131), V3(-0.7, 1, 0.35), V3(-0.55, 0.1, 0.9), V3(-0.8, 0.3, -0.5), 0.1); bras(0, V3(36, -13, H + 141), V3(0, -1, -0.5), V3(0.45, 0.1, 1), V3(-0.8, -0.5, 0.3), 0.1);
		break;
	case CONTRE: // bloc au filet
		q.bassin = V3(0, 0, H + 44); q.fb = rot(0, 6); q.ft = rot(0, 5); q.fh = rot(0, -13);
		jambe(0, V3(-9, -9, 53), V3(1, 0, 0), pied(-3, 55)); jambe(1, V3(-13, 9, 57), V3(1, 0, 0), pied(3, 58));
		bras(0, V3(18, -14, H + 149), V3(-0.3, -1, 0), V3(0.35, -0.12, 1), V3(-1, -0.1, 0.35), 0.02); bras(1, V3(18, 14, H + 149), V3(-0.3, 1, 0), V3(0.35, 0.12, 1), V3(-1, 0.1, 0.35), 0.02);
		break;
	case RAQUETTE:
		q.bassin = V3(-4, 0, H - 15); q.fb = rot(14, 16); q.ft = rot(30, 14); q.fh = rot(-4, 0);
		jambe(0, V3(24, -15, c), V3(1, -0.25, 0), pied(-2)); jambe(1, V3(-23, 20, c + 5), V3(1, 0.4, 0), pied(32, 20));
		bras(1, V3(8, ep + 29, H + 25), V3(-0.8, 0.6, -0.6), V3(0.75, 0.55, 0.35), V3(-0.5, 1, 0.1), 0.95); bras(0, V3(32, -17, H + 33), V3(-0.2, -1, -0.6), V3(0.8, 0.1, 0.45), V3(-0.2, -0.8, 0.5), 0.2);
		break;
	case SQUAT: // barre sur les trapezes
		q.bassin = V3(-23, 0, H - 40); q.fb = rot(0, 34); q.ft = rot(0, 33); q.fh = rot(0, 0);
		jambe(0, V3(0, -21, c), V3(1, -0.55, 0.1), pied(-20)); jambe(1, V3(0, 21, c), V3(1, 0.55, 0.1), pied(20));
		q.barre = true;
		bras(0, V3(0, -ep - 22, 0), V3(-0.7, -0.35, -1), V3(-0.25, 0, 0.97), V3(-0.97, 0, -0.25), 0.95); bras(1, V3(0, ep + 22, 0), V3(-0.7, 0.35, -1), V3(-0.25, 0, 0.97), V3(-0.97, 0, -0.25), 0.95);
		break;
	case SOULEVE: // souleve de terre, presque en haut
		q.bassin = V3(-13, 0, H - 9); q.fb = rot(0, 34); q.ft = rot(0, 38); q.fh = rot(0, 14);
		jambe(0, V3(0, -13, c), V3(1, -0.15, 0), pied(-10)); jambe(1, V3(0, 13, c), V3(1, 0.15, 0), pied(10));
		bras(0, V3(17, -ep - 5, H - 16), V3(-0.6, -1, 0), V3(0.05, 0.05, -1), V3(1, -0.1, 0), 0.97); bras(1, V3(17, ep + 5, H - 16), V3(-0.6, 1, 0), V3(0.05, -0.05, -1), V3(1, 0.1, 0), 0.97);
		break;
	case KETTLE: // swing, bras a l'horizontale
		q.bassin = V3(2, 0, H - 1); q.fb = rot(0, -4); q.ft = rot(0, -6); q.fh = rot(0, 2);
		jambe(0, V3(0, -19, c), V3(1, -0.4, 0), pied(-15)); jambe(1, V3(0, 19, c), V3(1, 0.4, 0), pied(15));
		bras(0, V3(47, -3.4, H + 43), V3(0, -1, -0.5), V3(1, 0.05, 0.08), V3(0.1, -0.15, 1), 0.92); bras(1, V3(47, 3.4, H + 43), V3(0, 1, -0.5), V3(1, -0.05, 0.08), V3(0.1, 0.15, 1), 0.92);
		break;
	case TRAINEAU: // pousse, corps tendu
		q.bassin = V3(-34, 0, H - 17); q.fb = rot(0, 56); q.ft = rot(0, 58); q.fh = rot(0, 24);
		jambe(0, V3(-34, -10, c + 3), V3(1, -0.1, 0.4), pied(-2, 18)); jambe(1, V3(-98, 9, c + 6), V3(1, 0.1, 0), pied(4, 46));
		bras(0, V3(56, -21, H + 9), V3(-0.2, -1, -0.8), V3(0.75, 0.1, 0.66), V3(-0.6, -0.2, 0.75), 0.9); bras(1, V3(56, 21, H + 9), V3(-0.2, 1, -0.8), V3(0.75, -0.1, 0.66), V3(-0.6, 0.2, 0.75), 0.9);
		break;
	case WALLBALL: // ballon a la poitrine, genoux flechis
		q.bassin = V3(-12, 0, H - 21); q.fb = rot(0, 22); q.ft = rot(0, 12); q.fh = rot(0, -18);
		jambe(0, V3(0, -20, c), V3(1, -0.5, 0), pied(-18)); jambe(1, V3(0, 20, c), V3(1, 0.5, 0), pied(18));
		bras(0, V3(22, -16, H + 25), V3(-0.2, -0.7, -1), V3(0.75, 0.35, 0.6), V3(-0.3, -1, 0.1), 0.1); bras(1, V3(22, 16, H + 25), V3(-0.2, 0.7, -1), V3(0.75, -0.35, 0.6), V3(-0.3, 1, 0.1), 0.1);
		break;
	case POMPE: // planche, bras tendus
		q.bassin = V3(-20, 0, 42 * s); q.fb = rot(0, 75); q.ft = rot(0, 72); q.fh = rot(0, 60);
		jambe(0, V3(-98, -8, 15), V3(0.2, 0, -1), pied(0, 72)); jambe(1, V3(-98, 8, 15), V3(0.2, 0, -1), pied(0, 72));
		bras(0, V3(37, -ep - 4, 5), V3(-1, -0.5, 0), V3(1, 0.05, -0.1), V3(0.1, 0, 1), 0.02); bras(1, V3(37, ep + 4, 5), V3(-1, 0.5, 0), V3(1, -0.05, -0.1), V3(0.1, 0, 1), 0.02);
		break;
	case VENDEUR: // tend un fruit au-dessus de l'etal
		q.fh = rot(10, 4); q.ft = rot(8, 6);
		bras(1, V3(42, 12, H + 27), V3(-0.4, 0.8, -1), V3(0.95, -0.1, 0.1), V3(0, 0.3, -1), 0.25); bras(0, V3(17, -ep - 4, H + 12), V3(-1, -0.6, 0), V3(0.8, 0.3, -0.4), V3(0, -0.3, 1), 0.2);
		break;
	case BOIT: // noix de coco a la main
		q = pose(l, HANCHE);
		q.fh = rot(6, 6);
		bras(0, V3(21, -12, H + 38), V3(-0.3, -1, -0.8), V3(0.55, 0.65, 0.35), V3(0.4, -0.8, 0.1), 0.45);
		break;
	case PANCARTE: // tient un panneau au-dessus de la tete
		q.bassin = V3(0, 0, H); q.ft = rot(0, -5); q.fh = rot(-8, -4);
		jambe(0, V3(-3, -13, c), V3(1, -0.2, 0), pied(-14)); jambe(1, V3(4, 12, c), V3(1, 0.2, 0), pied(12));
		bras(0, V3(13, -31, H + 92), V3(-0.3, -1, 0), V3(0.1, 0.1, 1), V3(-1, 0, 0.1), 0.85); bras(1, V3(13, 31, H + 92), V3(-0.3, 1, 0), V3(0.1, -0.1, 1), V3(-1, 0, 0.1), 0.85);
		break;
	case PRET: // attente au volley, genoux flechis
		q.bassin = V3(-8, 0, H - 14); q.fb = rot(0, 24); q.ft = rot(0, 24); q.fh = rot(0, -4);
		jambe(0, V3(4, -20, c), V3(1, -0.3, 0), pied(-10)); jambe(1, V3(-6, 19, c + 1), V3(1, 0.3, 0), pied(12, 6));
		bras(0, V3(27, -19, H + 8), V3(-0.5, -1, -0.6), V3(0.8, 0.25, 0.4), V3(0, -0.8, 0.6), 0.2); bras(1, V3(27, 19, H + 8), V3(-0.5, 1, -0.6), V3(0.8, -0.25, 0.4), V3(0, 0.8, 0.6), 0.2);
		break;
	case ELAN: // appel du saut, bras en arriere
		q.bassin = V3(-12, 0, H - 25); q.fb = rot(0, 36); q.ft = rot(0, 38); q.fh = rot(0, -10);
		jambe(0, V3(6, -15, c), V3(1, -0.2, 0), pied(-4)); jambe(1, V3(-12, 14, c + 3), V3(1, 0.2, 0), pied(8, 14));
		bras(0, V3(-37, -ep - 9, H + 6), V3(-0.6, -0.7, 0.3), V3(-0.7, 0, -0.7), V3(-0.3, -1, 0.4), 0.3); bras(1, V3(-37, ep + 9, H + 6), V3(-0.6, 0.7, 0.3), V3(-0.7, 0, -0.7), V3(-0.3, 1, 0.4), 0.3);
		break;
	case FRAPPE: // la main passe au-dessus du ballon
		q.bassin = V3(4, 0, H + 47); q.fb = rot(-6, 12); q.ft = rot(-16, 16, 6); q.fh = rot(2, 4);
		jambe(0, V3(6, -9, 50), V3(1, -0.1, 0), pied(0, 42)); jambe(1, V3(-14, 11, 58), V3(1, 0.1, 0), pied(0, 58));
		bras(1, V3(38, 13, H + 128), V3(-0.2, 1, 0.2), V3(0.95, 0, -0.15), V3(0.15, 0.2, 1), 0.05); bras(0, V3(15, -ep - 5, H + 59), V3(-0.8, -0.7, -0.4), V3(0.6, 0.5, -0.4), V3(0, -1, 0.3), 0.4);
		break;
	default: break;
	}
	return q;
}

/** Pose intermediaire. */
inline Pose entre(const Pose& a, const Pose& b, double t)
{
	auto m = [t](const M3& x, const M3& y) { return face(mix(x.f, y.f, t), mix(x.u, y.u, t)); };
	Pose q;
	q.barre = a.barre && b.barre;
	q.bassin = mix(a.bassin, b.bassin, t); q.fb = m(a.fb, b.fb); q.ft = m(a.ft, b.ft); q.fh = m(a.fh, b.fh);
	for (int i = 0; i < 2; ++i)
	{
		q.main[i] = mix(a.main[i], b.main[i], t); q.coude[i] = mix(norm(a.coude[i]), norm(b.coude[i]), t); q.fm[i] = m(a.fm[i], b.fm[i]); q.poing[i] = a.poing[i] + (b.poing[i] - a.poing[i]) * t;
		q.cheville[i] = mix(a.cheville[i], b.cheville[i], t); q.genou[i] = mix(norm(a.genou[i]), norm(b.genou[i]), t); q.fp[i] = m(a.fp[i], b.fp[i]);
	}
	return q;
}

/** Courbe fermee passant par n points (instants kt, valeurs y). */
inline double boucle(const double* kt, const double* y, int n, double u)
{
	u -= std::floor(u);
	int i = 0;
	while (u > kt[i + 1]) ++i;
	const double h = kt[i + 1] - kt[i], a = (u - kt[i]) / h, a2 = a * a, a3 = a2 * a;
	auto T = [&](int j) { return kt[(j + n) % n] + (j >= n ? 1 : j < 0 ? -1 : 0); };
	auto Y = [&](int j) { return y[(j + n) % n]; };
	const double m0 = (Y(i + 1) - Y(i - 1)) / (T(i + 1) - T(i - 1)), m1 = (Y(i + 2) - Y(i)) / (T(i + 2) - T(i));
	return (2 * a3 - 3 * a2 + 1) * Y(i) + (a3 - 2 * a2 + a) * h * m0 + (-2 * a3 + 3 * a2) * Y(i + 1) + (a3 - a2) * h * m1;
}

/** Foulee de course, t de 0 a 1. */
inline Pose foulee(const Look& l, double t)
{
	const Prop p = prop(l);
	Pose q = debout(l);
	const double L = (p.cuisse + p.tibia) / 79.0, H = p.hip;
	static const double kt[9] = { 0, 0.10, 0.25, 0.38, 0.52, 0.66, 0.80, 0.92, 1 };
	static const double kx[8] = { 24, 1, -35, -47, -24, 11, 37, 34 }, kz[8] = { 1.5, 0, 9, 33, 48, 37, 21, 7 }, kp[8] = { -10, 0, 48, 92, 84, 38, 2, -14 };
	auto courbe = [&](const double* y, double u) { return boucle(kt, y, 8, u); };
	const double w = 2 * 3.14159265 * t;
	q.bassin = V3(0, 0, H - 4.5 + 2.6 * std::sin(2 * w - 1.9));
	q.fb = rot(9 * std::cos(w), 9, 3 * std::sin(w)); q.ft = rot(-13 * std::cos(w), 8); q.fh = rot(-2 * std::cos(w), 3);
	for (int i = 0; i < 2; ++i)
	{
		const double u = t + (i ? 0 : 0.5), sd = i ? 1 : -1, b = std::cos(w + (i ? 3.14159265 : 0) - 0.2);
		q.cheville[i] = V3(courbe(kx, u) * L, sd * 5.0, p.cheville + courbe(kz, u) * L);
		q.genou[i] = V3(1, sd * 0.04, 0.05);
		q.fp[i] = pied(sd * 3, courbe(kp, u));
		q.main[i] = V3(7 + 21 * b, sd * (p.epaule + 4 - 5.5 * b), H + 19 + 9 * b);
		q.coude[i] = V3(-1, sd * 0.35, -0.35);
		q.fm[i] = face(V3(0.8, -sd * 0.25, 0.35 + 0.35 * b), V3(-0.1, sd, 0.15));
		q.poing[i] = 0.75;
	}
	return q;
}

/** Marche, t de 0 a 1. Un cycle avance de 1,35 m environ. */
inline Pose marche(const Look& l, double t)
{
	const Prop p = prop(l);
	Pose q = debout(l);
	const double L = (p.cuisse + p.tibia) / 79.0, H = p.hip, w = 2 * 3.14159265 * t;
	static const double kt[9] = { 0, 0.09, 0.30, 0.52, 0.63, 0.75, 0.88, 0.96, 1 };
	static const double kx[8] = { 31, 25, 0, -27, -31, -8, 22, 32 }, kz[8] = { 2, 0, 0, 3, 13, 13, 7, 4 }, kp[8] = { -17, 0, 0, 18, 52, 28, -6, -17 };
	q.bassin = V3(0, 1.4 * std::sin(w - 0.6), H - 2.6 + 1.5 * std::cos(2 * w - 3.7));
	q.fb = rot(7 * std::cos(w), 5, 3 * std::sin(w - 0.4)); q.ft = rot(-8 * std::cos(w), 1); q.fh = rot(-2 * std::cos(w), 3);
	for (int i = 0; i < 2; ++i)
	{
		const double u = t + (i ? 0 : 0.5), sd = i ? 1 : -1, b = std::cos(w + (i ? 3.14159265 : 0) - 0.15);
		q.cheville[i] = V3(boucle(kt, kx, 8, u) * L, sd * 5.6, p.cheville + boucle(kt, kz, 8, u) * L);
		q.genou[i] = V3(1, sd * 0.05, 0); q.fp[i] = pied(sd * 6, boucle(kt, kp, 8, u));
		q.main[i] = V3(4 + 19 * b, sd * (p.epaule + 6.5 - 2.5 * b), H - 2 + 5 * std::max(0.0, b));
		q.coude[i] = V3(-1, sd * 0.4, -0.1); q.fm[i] = face(V3(0.35 + 0.3 * b, -sd * 0.1, -1), V3(0.2, sd, 0)); q.poing[i] = 0.3;
	}
	return q;
}

/** Traction, t de 0 a 1 (0 = suspendu). Barre a la hauteur hb. */
inline Pose traction(const Look& l, double t, double hb)
{
	const Prop p = prop(l);
	Pose q = debout(l);
	const double k = 0.5 - 0.5 * std::cos(2 * 3.14159265 * t), z = hb - (p.bras + p.avbras) * 0.985 - p.tronc + 3 + 41 * k * l.taille;
	q.bassin = V3(-3 - 5 * k, 0, z); q.fb = rot(0, 4 - 10 * k); q.ft = rot(0, -4 - 12 * k); q.fh = rot(0, -8 - 14 * k);
	for (int i = 0; i < 2; ++i)
	{
		const double sd = i ? 1 : -1;
		q.main[i] = V3(-1, sd * (p.epaule + 11), hb - 6.5);
		q.coude[i] = V3(-0.25, sd * 1.0, -0.8);
		q.fm[i] = face(V3(0.15, 0, 1), V3(-1, 0, 0.1));
		q.poing[i] = 0.97;
		q.cheville[i] = V3(-30 - 6 * k, sd * 4.5, z - p.cuisse - p.tibia * 0.62);
		q.genou[i] = V3(1, 0, -0.2);
		q.fp[i] = pied(0, 62);
	}
	return q;
}

/** Velo : cotes communes au cadre et au cycliste. */
struct Velo { double pedalier = 27, manivelle = 17.2, q = 8.2; V3 cocotte = V3(53, 20.5, 95); };
inline V3 pedale(const Velo& v, double t, int i) { const double a = 2 * 3.14159265 * (t + (i ? 0 : 0.5)); return V3(v.manivelle * std::sin(a), (i ? 1 : -1) * v.q, v.pedalier + v.manivelle * std::cos(a)); }

/** Pedalage, t de 0 a 1 (0 = pied droit en haut), roue libre comprise. */
inline Pose pedalage(const Look& l, double t)
{
	const Prop p = prop(l);
	const Velo v;
	Pose q;
	const double w = 2 * 3.14159265 * t, r = (p.cuisse + p.tibia) / 86.0;
	q.bassin = V3(-17.5 * r, 0.5 * std::sin(w), v.pedalier + 77.0 * r);
	q.fb = rot(0, 33, 1.6 * std::sin(w)); q.ft = rot(1.2 * std::sin(w), 49, -1.0 * std::sin(w)); q.fh = rot(0, 9);
	for (int i = 0; i < 2; ++i)
	{
		const double sd = i ? 1 : -1, a = w + (i ? 0 : 3.14159265), inc = 13 - 9 * std::cos(a) + 7 * std::sin(a + 2.6);
		q.fp[i] = pied(sd * 2, inc);
		q.cheville[i] = pedale(v, t, i) - q.fp[i].f * (11.0 * l.taille) + q.fp[i].u * (9.4 * l.taille) + V3(0, sd * 0.6, 0);
		q.genou[i] = V3(1, sd * 0.05, 0.35);
		q.main[i] = V3(v.cocotte.x - 9.5, sd * (v.cocotte.y - 0.4), v.cocotte.z + 2.6);
		q.coude[i] = V3(-0.30, sd * 0.30, -1);
		q.fm[i] = face(V3(0.97, -sd * 0.10, -0.16), V3(0.05, sd * 0.55, 1));
		q.poing[i] = 0.55;
	}
	return q;
}

/** Gestes animes : nombre d'images, duree d'un cycle, et aller-retour ou non. */
struct Anim { int n; double duree; bool miroir; };
inline Anim anim(Geste g)
{
	switch (g)
	{
	case MARCHE: return { 16, 1.06, false };
	case COURSE: return { 16, 0.70, false };
	case SALUT: return { 8, 0.95, true };
	case ACCLAME: return { 8, 0.60, true };
	case APPLAUDIT: return { 6, 0.40, true };
	case RAQUETTE: return { 10, 1.7, true };
	case SQUAT: return { 14, 3.3, true };
	case SOULEVE: return { 14, 3.8, true };
	case KETTLE: return { 14, 1.7, true };
	case WALLBALL: return { 14, 2.3, true };
	case POMPE: return { 10, 1.9, true };
	case TRACTE: return { 12, 2.7, true };
	default: return { 1, 1, false };
	}
}
constexpr double BARRE = 222; // hauteur de la barre de traction

inline Pose geste(const Look& l, Geste g, double t)
{
	const Prop p = prop(l);
	const double H = p.hip, ep = p.epaule, c = p.cheville, k = 0.5 - 0.5 * std::cos(2 * 3.14159265 * t);
	if (g == COURSE) return foulee(l, t);
	if (g == MARCHE) return marche(l, t);
	if (g == TRACTE) return traction(l, t, BARRE);
	const Pose a = pose(l, g);
	if (anim(g).n == 1) return a;
	Pose b = a;
	switch (g)
	{
	case SALUT: b.main[0] = a.main[0] + V3(2, -19, -7); b.fm[0] = face(V3(0.05, -0.55, 1), V3(-1, 0, 0)); break;
	case ACCLAME:
		b.bassin = V3(0, 0, H - 7);
		for (int i = 0; i < 2; ++i) { b.cheville[i].z = float(c); b.fp[i] = pied(i ? 12 : -12); b.main[i] = b.main[i] - V3(-6, i ? 5 : -5, 26); }
		break;
	case APPLAUDIT: for (int i = 0; i < 2; ++i) b.main[i].y = i ? 2.2f : -2.2f; break;
	case RAQUETTE: b.bassin = a.bassin + V3(7, -2, 4); b.ft = rot(-14, 12); b.main[1] = V3(47, ep - 4, H + 36); b.fm[1] = face(V3(0.9, -0.2, 0.4), V3(0.3, 1, 0)); break;
	case SQUAT:
		b.bassin = V3(-4, 0, H - 1.6); b.fb = rot(0, 9); b.ft = rot(0, 10);
		for (int i = 0; i < 2; ++i) { b.genou[i] = V3(1, (i ? 1 : -1) * 0.35, 0); }
		break;
	case SOULEVE:
		b.bassin = V3(-35, 0, H - 37); b.fb = rot(0, 60); b.ft = rot(0, 60); b.fh = rot(0, 22);
		for (int i = 0; i < 2; ++i) b.main[i] = V3(16, (i ? 1 : -1) * (ep + 5), 30);
		break;
	case KETTLE:
		b.bassin = V3(-27, 0, H - 17); b.fb = rot(0, 66); b.ft = rot(0, 68); b.fh = rot(0, 34);
		for (int i = 0; i < 2; ++i) { b.main[i] = V3(-13, (i ? 1 : -1) * 3.4, H - 27); b.fm[i] = face(V3(-0.75, 0, -0.7), V3(0.6, (i ? 1 : -1) * 0.2, -0.7)); }
		break;
	case WALLBALL:
		b.bassin = V3(0, 0, H + 1.5); b.fb = rot(0, 2); b.ft = rot(0, -6); b.fh = rot(0, -24);
		for (int i = 0; i < 2; ++i) { b.main[i] = V3(19, (i ? 1 : -1) * 15, H + 99); b.fm[i] = face(V3(0.25, 0, 1), V3(-0.3, i ? 1 : -1, 0)); b.fp[i] = pied(i ? 14 : -14, 12); b.cheville[i].z = float(c + 3); }
		break;
	case POMPE:
		b.bassin = V3(-22, 0, 24 * l.taille); b.fb = rot(0, 85); b.ft = rot(0, 86); b.fh = rot(0, 66);
		for (int i = 0; i < 2; ++i) b.coude[i] = V3(-0.8, (i ? 1 : -1) * 0.9, 0.9);
		break;
	default: break;
	}
	return entre(a, b, k);
}

/** Echange de volley : 5,2 s, chacun son role. Renvoie les poses utiles et la partition (instant, numero de pose). */
constexpr double ECHANGE = 5.2;
/** La meme pose un souffle plus tard : la poitrine se leve, la tete tourne, le poids passe d'une jambe a l'autre. Mains et pieds poses ne bougent pas. */
inline Pose souffle(const Pose& a, Geste g)
{
	auto tourne = [](const M3& m, const M3& d) { M3 r; r.f = m.at(d.f.x, d.f.y, d.f.z); r.r = m.at(d.r.x, d.r.y, d.r.z); r.u = m.at(d.u.x, d.u.y, d.u.z); return r; };
	Pose b = a;
	const bool sol = g == ASSIS || g == ALLONGE || g == TRAINEAU;
	b.ft = tourne(a.ft, rot(sol ? 0.8 : 2.5, -1.8));
	b.fh = tourne(a.fh, rot(g == ALLONGE || g == TRAINEAU ? 5 : 17, 3.5));
	if (!sol) { b.bassin.y += 1.5f; b.fb = tourne(a.fb, rot(1.5, 0, 1.2)); }
	if (g == PANCARTE) for (V3& m : b.main) m.z += 5;
	if (g == BOIT) b.main[0].z += 1.5f;
	return b;
}

/** Combien d'etapes pour aller de a vers b sans tordre un membre : entre deux poses sculptees, chaque point file tout droit. */
inline int etapes(const Pose& a, const Pose& b)
{
	double d = 0;
	const V3 m = b.bassin - a.bassin;
	for (int i = 0; i < 2; ++i) d = std::max({ d, double(len(b.main[i] - a.main[i] - m)), len(b.cheville[i] - a.cheville[i] - m) * 0.8, std::acos(std::min(1.f, std::max(-1.f, dot(norm(a.coude[i]), norm(b.coude[i]))))) * 26.0 });
	return std::max(1, std::min(6, int(std::ceil(d / 19))));
}

struct Partition { std::vector<Pose> poses; std::vector<std::pair<float, int>> notes; };
inline Partition volley(const Look& l, bool attaque)
{
	const Pose R = pose(l, RECEPTION), W = pose(l, PRET), E = pose(l, ELAN), S = pose(l, SMASH), F = pose(l, FRAPPE), P = pose(l, PASSE), C = pose(l, CONTRE);
	if (attaque) return { { R, entre(R, W, 0.5), W, entre(W, E, 0.6), E, entre(E, S, 0.35), entre(E, S, 0.7), S, entre(S, F, 0.5), F, entre(F, W, 0.55) },
		{ { 0.f, 0 }, { 0.12f, 1 }, { 0.26f, 2 }, { 1.60f, 3 }, { 1.70f, 4 }, { 1.80f, 5 }, { 1.88f, 6 }, { 1.95f, 7 }, { 2.04f, 8 }, { 2.09f, 9 }, { 2.24f, 10 }, { 2.36f, 2 }, { 5.05f, 1 } } };
	return { { W, entre(W, P, 0.5), P, entre(P, C, 0.35), entre(W, E, 0.5), entre(W, C, 0.55), C },
		{ { 0.f, 0 }, { 0.82f, 1 }, { 0.95f, 2 }, { 1.08f, 3 }, { 1.24f, 1 }, { 1.38f, 0 }, { 4.34f, 4 }, { 4.47f, 5 }, { 4.58f, 6 }, { 4.84f, 5 }, { 4.97f, 4 }, { 5.08f, 0 } } };
}
} // namespace corps
