#pragma once
// Arret, pied a terre et depart du cycliste. Fichier independant d'Unreal : une machine a etats qu'on peut essayer sans lancer le jeu.
#include <algorithm>
#include <cmath>

namespace arret
{
	constexpr double POSE = 1.15, REDRESSE = 0.9, PENCHE = 0.28, ELAN = 1.05; // secondes : poser le pied, se redresser, se repencher, s'elancer
	constexpr double LENT = 2.5, POSER = 1.1; // m/s : sous 9 km/h sans pedaler on freine ; sous 4 km/h on sort le pied
	constexpr double ROUE_LIBRE = 0.75;       // manivelles a plat, pied gauche devant

	enum Etat { ROULE, POSE_LE_PIED, PIED_A_TERRE, SE_PENCHE, S_ELANCE };

	struct Cycliste
	{
		Etat etat = ROULE;
		double geste = 0;   // avancement du geste en cours, de 0 a 1 ; a l'arret : secondes passees pied a terre
		double redresse = 0; // a l'arret : 0 encore penche, 1 redresse
		double sans = 0;    // secondes sans pedaler
		double tour = ROUE_LIBRE, allure = 0; // manivelles : position (tours) et tours par seconde
		double v0 = 0, freine = 0; // vitesse au moment ou le pied sort ; freinage en cours, en m/s2
		bool retour = false;       // il se ravise : le geste repart en arriere

		/** Pied au sol, sur la ligne. */
		void enPlace() { *this = Cycliste(); etat = PIED_A_TERRE; redresse = 1; geste = 10; sans = 99; }
		/** Lance, en selle. */
		void enRoute() { *this = Cycliste(); }
		bool immobile() const { return etat == PIED_A_TERRE || etat == SE_PENCHE; }
		/** Le cycliste ne pese sur la route que s'il roule : ailleurs le geste decide de la vitesse. */
		bool roule() const { return etat == ROULE || (etat == POSE_LE_PIED && retour); }

		/** Une image de jeu. v : vitesse sortie de la physique ; pousse : il pedale ; cadence : en tours par minute ; pente : celle de la route. Rend la vitesse a appliquer. */
		double pas(double dt, double v, bool pousse, double cadence, double pente)
		{
			sans = pousse ? 0 : sans + dt;
			const bool file = pente < -0.008; // la route l'entraine toute seule : on se laisse rouler
			switch (etat)
			{
			case ROULE:
				if (pousse) { freine = 0; v = std::max(v, 0.55); } // jamais de surplace : la plus petite poussee fait avancer
				else if (sans > 2 && v < LENT && !file) { freine = std::min(freine + dt * 1.6, 1.0); v = std::max(0.0, v - freine * dt); }
				else freine = std::max(0.0, freine - dt * 2);
				jambes(dt, pousse, cadence);
				if (!pousse && sans > 1 && v < POSER && !file && (pret() || v < 0.15)) { etat = POSE_LE_PIED; geste = 0; v0 = v; retour = false; }
				break;
			case POSE_LE_PIED:
			{
				tour = ROUE_LIBRE; allure = 0;
				if (pousse && geste < 0.6) retour = true;
				if (!pousse) retour = false;
				const double duree = v0 > 0.5 ? POSE : POSE * 0.8;
				if (retour)
				{
					geste -= dt / duree * 1.4; v = std::max(v, 0.55);
					if (geste <= 0) { geste = 0; etat = ROULE; retour = false; }
					break;
				}
				const double avant = v0 * std::max(0.0, 1 - geste / 0.84);
				geste += dt / duree;
				v = std::min(avant, v0 * std::max(0.0, 1 - geste / 0.84));
				if (geste >= 1) { etat = PIED_A_TERRE; geste = 0; redresse = 0; v = 0; }
				break;
			}
			case PIED_A_TERRE:
				v = 0; geste += dt;
				if (pousse) { etat = SE_PENCHE; geste = 0; break; }
				redresse = std::min(1.0, redresse + dt / REDRESSE);
				break;
			case SE_PENCHE: // il se repenche sur le guidon avant de pousser
				v = 0;
				redresse = std::max(0.0, redresse - dt / PENCHE);
				if (redresse <= 0) { etat = S_ELANCE; geste = 0; }
				break;
			case S_ELANCE:
				geste += dt / ELAN;
				v = depart(std::min(1.0, geste));
				tour = PRET + (1 - PRET) * std::min(1.0, geste); allure = (1 - PRET) / ELAN;
				if (geste >= 1) { etat = ROULE; tour = 0; geste = 0; sans = pousse ? 0 : 0.6; }
				break;
			}
			return v;
		}
		/** Vitesse pendant l'elan : la premiere poussee lance doucement le velo. */
		static double depart(double g) { return 1.15 * ELAN * g; }
		/** Chemin parcouru depuis le debut de l'elan, en metres : le pied encore au sol recule d'autant. */
		static double chemin(double g) { return 0.575 * ELAN * ELAN * g * g; }

	private:
		static constexpr double PRET = 2.0 / 3;
		bool pret() const { return allure == 0 && std::fabs(tour - ROUE_LIBRE) < 1e-6; }
		/** Les jambes suivent la cadence ; quand il arrete de pousser, elles finissent leur tour et se posent pedales a plat, sans a-coup. */
		void jambes(double dt, bool pousse, double cadence)
		{
			if (pousse) { allure += (cadence / 60 - allure) * (1 - std::exp(-dt * 5)); tour += allure * dt; tour -= std::floor(tour); return; }
			if (pret()) return;
			double reste = ROUE_LIBRE - tour; reste -= std::floor(reste);
			const double frein = allure * allure / (2 * std::max(reste, 1e-4));
			if (frein > 3.0 && allure > 0.3) {} // trop lance pour s'arreter la : encore un tour
			else if (allure * dt >= reste || reste < 1e-4) { tour = ROUE_LIBRE; allure = 0; return; }
			else if (frein >= 1.5) allure = std::max(0.15, allure - frein * dt);
			else if (allure < 0.75) allure = std::min(0.75, allure + 2 * dt);
			tour += allure * dt; tour -= std::floor(tour);
		}
	};
}
