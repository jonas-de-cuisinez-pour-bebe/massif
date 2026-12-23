#pragma once
// Boite de vitesses virtuelle : le velo n'a qu'un pignon sur le home trainer, le jeu imite toute une gamme en reglant le frein. Fichier independant d'Unreal.
#include <algorithm>
#include <cmath>

namespace boite
{
	constexpr int VITESSES = 24;
	constexpr double ROUE = 2.1;                                // metres par tour de roue
	constexpr double MASSE = 83, CRR = 0.004, AIR = 1.2 * 0.32; // les memes que FMsfPhysics

	/** Tours de roue pour un tour de pedale : 11 % d'ecart entre deux vitesses, de quoi monter au col a 90 W et pedaler encore a 50 km/h. */
	inline double rapport(int n) { return 0.42 * std::pow(1.11, n); }

	/** Vitesse que cette puissance permet de tenir sur cette pente, en m/s. */
	inline double allure(double watts, double pente)
	{
		double a = 0, b = 25;
		for (int k = 0; k < 24; ++k) { const double v = (a + b) / 2; (v * (MASSE * 9.81 * (pente + CRR) + 0.5 * AIR * v * v) < watts ? a : b) = v; }
		return a;
	}

	/** Pente ressentie dans les pedales : entiere en montee, adoucie en descente pour qu'il reste quelque chose a pousser. */
	inline double ressentie(double pente) { return pente > 0 ? pente : pente * 0.3; }
	/** Ce qu'une pente demande de plus qu'un plat : la boite soulage le cycliste sans effacer la montee. */
	inline double relief(double pente) { return 1 + 4 * std::clamp(pente, -0.06, 0.1); }

	struct Frein { double pente = 0, roulement = CRR, air = AIR; };
	/** Loi du frein. Valeurs de depart mesurees sur un Van Rysel D100 ; les autres s'apprennent en roulant. */
	struct Loi
	{
		double masse = 67.3, frottement = 2.6, raide = 0.06; // raide : pente la plus forte qu'il sait imiter
		double force(const Frein& f, double v) const { return masse * 9.81 * (f.pente + f.roulement) + 0.5 * f.air * v * v + frottement; }
		/** f : la commande en vigueur depuis assez longtemps ; reel : la force mesuree. */
		void apprend(double dt, const Frein& f, double v, double reel)
		{
			const double a = 70 * 9.81 * (f.pente + f.roulement), b = 3, e = (reel - force(f, v)) / (a * a + b * b) * std::min(dt / 6, 1.0);
			masse = std::clamp(masse + 70 * a * e, 35.0, 140.0);
			frottement = std::clamp(frottement + 3 * b * e, 0.0, 12.0);
		}
	};

	/** Traduit la force voulue a la vitesse v en ce que ce frein sait faire. Tout passe par la pente ; la resistance de l'air, que certains
	    home trainers ignorent, garde sa valeur normale et ne bouge que si la pente est au bout de ses limites. */
	inline Frein traduit(double force, double v, const Loi& L)
	{
		Frein f;
		const double poids = L.masse * 9.81, u = std::max(v, 3.0), s = (force - L.frottement - 0.5 * f.air * v * v) / poids - CRR;
		f.pente = std::clamp(s, 0.0, L.raide);
		f.air = std::clamp(f.air + 2 * (s - f.pente) * poids / (u * u), 0.0, 2.55);
		return f;
	}

	/** Les jambes, devinees d'apres la roue quand le home trainer ne donne pas la cadence. Un seul pignon : la vitesse dit la cadence.
	    Et si le volant ralentit autant que le frein le retient, c'est que plus personne ne pousse. */
	struct Jambes
	{
		double developpement = 5.0;  // metres par tour de pedale, sur le vrai pignon
		double inertie = 15.5;       // kg, mesuree en laissant le volant s'arreter
		bool tournent = false;
		double cadence = 0;
		struct { double t, v, w; } vus[4] = {};
		int n = 0;

		void mesure(double t, double kmh, double watts)
		{
			const double v = kmh / 3.6;
			vus[n++ % 4] = { t, v, watts };
			if (n < 4) return;
			const auto& a = vus[n % 4];
			const double dt = t - a.t, moyen = (vus[0].w + vus[1].w + vus[2].w + vus[3].w) / 4;
			if (dt > 0.2 && dt < 4)
			{
				const double pousse = moyen + inertie * (v + a.v) / 2 * (v - a.v) / dt;
				if (tournent ? pousse < 0.25 * moyen : pousse > 0.6 * moyen) tournent = !tournent;
			}
			if (v < 0.6) tournent = false;
			cadence = tournent ? v / developpement * 60 : 0;
		}
	};

	struct Boite
	{
		bool automatique = true;
		int vitesse = 13;
		double effort = 90;      // puissance recente du cycliste, ramenee au plat
		double base = 84;        // cadence de croisiere sur le plat ; les boutons la deplacent, et elle reste ou on l'a mise
		double gout = 84;        // la meme, tiree vers celle que le cycliste garde vraiment
		Loi loi;
		double calme = 0, repos = 9, elan = 0, stable = 0; // secondes : depuis le dernier changement, sans pedaler, depuis le depart, a commande constante
		Frein tenue;

		/** On appuie davantage en montee, donc on y tourne moins vite. */
		static double retenue(double pente) { return 1 - 1.7 * std::clamp(pente, 0.0, 0.1); }
		/** Cadence visee dans cette pente. */
		double visee(double pente) const { return gout * retenue(pente); }

		/** Bouton + ou -. En automatique, la boite garde le decalage : + pour des jambes plus lentes et plus dures, - pour mouliner. */
		void change(int d)
		{
			vitesse = std::clamp(vitesse + d, 0, VITESSES - 1);
			calme = 0;
			if (!automatique) return;
			const double k = std::pow(1.11, -d);
			base = std::clamp(base * k, 60.0, 108.0);
			gout = std::clamp(gout * k, 60.0, 108.0);
		}

		/** Une image de jeu. watts et cadence : le cycliste ; v : sa roue sur le home trainer, en m/s ; pente : celle de la route, prise un peu en avance sur le retard du frein. */
		Frein pas(double dt, double watts, double cadence, double v, double developpement, double pente)
		{
			const bool roule = cadence > 15 && watts > 6;
			calme += dt; stable += dt;
			repos = roule ? 0 : repos + dt;
			elan = repos > 1 ? 0 : elan + dt;
			const bool peine = roule && elan > 4 && cadence < 50;
			if (roule) effort += (std::clamp(watts / relief(pente), 40.0, 600.0) - effort) * (1 - std::exp(-dt / (peine ? 1.5 : 5)));
			else if (repos > 8) effort += (80 - effort) * (1 - std::exp(-dt / 2)); // de quoi repartir en douceur
			if (roule && calme > 3 && std::fabs(pente) < 0.02 && cadence > 60 && cadence < 110) gout += ((std::clamp(cadence / retenue(pente), 60.0, 108.0) - gout) / 15 + (base - gout) / 30) * dt;
			if (roule && stable > 2.5 && v > 3 && watts > 25) loi.apprend(dt, tenue, v, watts / v);
			if (automatique)
			{
				const double tours = allure(effort * relief(pente), ressentie(pente)) * 60 / ROUE / visee(pente);
				const double ecart = peine ? -3 : std::clamp(std::log(std::max(tours, 0.01) / 0.42) / std::log(1.11), 0.0, VITESSES - 1.0) - vitesse;
				if ((ecart > 0.9 || ecart < -0.9) && calme > std::clamp(1.4 / std::fabs(ecart), 0.3, 1.2)) { vitesse = std::clamp(vitesse + (ecart > 0 ? 1 : -1), 0, VITESSES - 1); calme = 0; }
			}
			// Le vrai pignon tourne k fois moins vite que la roue imitee : la meme puissance demande une autre pente et un autre air.
			const double k = rapport(vitesse) * ROUE / developpement;
			const Frein f = traduit(k * MASSE * 9.81 * (ressentie(pente) + CRR) + 0.5 * k * k * k * AIR * v * v, v, loi);
			if (std::fabs(f.pente - tenue.pente) > 0.0025 || std::fabs(f.air - tenue.air) > 0.06) { tenue = f; stable = 0; }
			return tenue;
		}
	};
}
