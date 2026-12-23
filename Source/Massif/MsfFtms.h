#pragma once
// Le langage Bluetooth commun des home trainers (FTMS) et des capteurs de puissance (CPS). Fichier independant d'Unreal.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ftms
{
	/** Une mesure recue. Valeur negative : l'appareil ne la donne pas dans ce message. */
	struct Mesure { double watts = -1, cadence = -1, kmh = -1; };

	struct Lecture
	{
		const uint8_t* p; size_t n; size_t i = 0; bool bon = true;
		unsigned u8() { if (i >= n) { bon = false; return 0; } return p[i++]; }
		unsigned u16() { const unsigned a = u8(); return a | u8() << 8; }
		int s16() { return int16_t(uint16_t(u16())); }
		void saute(int k) { while (k-- > 0) u8(); }
	};

	/** Indoor Bike Data (2AD2) : les drapeaux disent quels champs suivent, toujours dans le meme ordre. Un message tronque est ignore. */
	inline Mesure velo(const uint8_t* p, size_t n)
	{
		Lecture r{ p, n };
		Mesure m;
		const unsigned f = r.u16();
		if (!(f & 1)) m.kmh = r.u16() * 0.01;
		if (f & 1 << 1) r.saute(2);                  // vitesse moyenne
		if (f & 1 << 2) m.cadence = r.u16() * 0.5;
		if (f & 1 << 3) r.saute(2);                  // cadence moyenne
		if (f & 1 << 4) r.saute(3);                  // distance
		if (f & 1 << 5) r.saute(2);                  // resistance
		if (f & 1 << 6) m.watts = std::max(0, r.s16());
		return r.bon ? m : Mesure();
	}

	/** Cycling Power Measurement (2A63) : la cadence se deduit de deux passages de la manivelle. */
	struct Manivelle { bool vue = false; unsigned tours = 0, temps = 0; double rpm = 0, depuis = 0; };
	inline Mesure puissance(const uint8_t* p, size_t n, Manivelle& c, double maintenant)
	{
		Lecture r{ p, n };
		Mesure m;
		const unsigned f = r.u16();
		m.watts = std::max(0, r.s16());
		if (f & 1) r.saute(1);                       // equilibre gauche-droite
		if (f & 1 << 2) r.saute(2);                  // couple cumule
		if (f & 1 << 4) r.saute(6);                  // tours de roue
		if (f & 1 << 5)
		{
			const unsigned tours = r.u16(), temps = r.u16();
			if (!r.bon) return Mesure();
			const unsigned dt = (temps - c.temps) & 0xFFFF, dn = (tours - c.tours) & 0xFFFF; // les compteurs repartent de zero
			if (c.vue && dn > 0 && dn < 20 && dt > 0) { c.rpm = dn * 61440.0 / dt; c.depuis = maintenant; }
			else if (maintenant - c.depuis > 2.5) c.rpm = 0;
			c.vue = true; c.tours = tours; c.temps = temps;
			m.cadence = std::min(c.rpm, 200.0);
		}
		return r.bon ? m : Mesure();
	}

	/** Zwift Click (deux boitiers) : message 23, un nombre dont chaque bit a zero est un bouton enfonce. Rend les boutons enfonces :
	    F000 le +, 0F00 le -, 00F0 les lettres, 000F les fleches. */
	inline unsigned boutons(const uint8_t* p, size_t n)
	{
		if (n < 3 || p[0] != 0x23 || p[1] != 0x08) return 0;
		uint64_t m = 0;
		for (size_t i = 2; i < n && i < 7; ++i) { m |= uint64_t(p[i] & 127) << 7 * (i - 2); if (!(p[i] & 128)) break; }
		return ~unsigned(m) & 0xFFFF;
	}

	/** Set Indoor Bike Simulation Parameters (commande 11) : sans vent ; pente en fraction (0,05 = 5 %), roulement, air en kg/m. */
	inline void pente(uint8_t o[7], double g, double crr, double cw)
	{
		const int16_t s = int16_t(std::lround(std::clamp(g, -0.4, 0.4) * 10000));
		o[0] = 0x11; o[1] = o[2] = 0;
		o[3] = uint8_t(uint16_t(s) & 0xFF); o[4] = uint8_t(uint16_t(s) >> 8);
		o[5] = uint8_t(std::lround(std::clamp(crr, 0.0, 0.0255) * 10000));
		o[6] = uint8_t(std::lround(std::clamp(cw, 0.0, 2.55) * 100));
	}
}
