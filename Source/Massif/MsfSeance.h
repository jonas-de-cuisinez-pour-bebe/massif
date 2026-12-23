#pragma once
// La seance : ce qui a ete roule, ses totaux, et le fichier d'activite (TCX) que lisent Strava, Garmin et les autres. Fichier independant d'Unreal.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

namespace seance
{
	/** Ce que le jeu sait a un instant. dist, monte : depuis le depart, en metres ; x vers l'est, y vers le sud ; cadence negative : l'appareil ne la donne pas. */
	struct Instant { double dist = 0, monte = 0, alt = 0, x = 0, y = 0, v = 0, watts = 0, cadence = -1, place = 0; };
	/** t : secondes depuis le depart, arrets compris. reprise : premier point apres un arret. */
	struct Point : Instant { double t = 0; bool reprise = false; };

	struct Bilan { double km = 0, roule = 0, monte = 0, watts = 0, pointe = 0, kmh = 0, kmhMax = 0, kcal = 0, haut = 0; };

	/** Un point par seconde tant qu'il roule. Pied a terre, le temps passe mais rien n'est compte. */
	struct Journal
	{
		std::vector<Point> points;
		double t = 0, roule = 0;   // secondes depuis le depart, puis secondes en mouvement
		double travail = 0;        // joules
		double vmax = 0;
		double vrai = 0;           // metres parcourus a la force des jambes, home trainer relie

		bool vide() const { return points.empty(); }

		/** Une image de jeu. avance : il roule ; jambes : les watts viennent d'un vrai home trainer. */
		void pas(double dt, bool avance, bool jambes, const Instant& e)
		{
			t += dt;
			if (!avance) { ferme(e); return; }
			if (!enRoute) { pose(e, true); enRoute = true; seconde = pousse = 0; }
			roule += dt; travail += e.watts * dt; vmax = std::max(vmax, e.v);
			if (jambes) vrai += std::max(0.0, e.dist - avant);
			avant = e.dist;
			seconde += dt; pousse += e.watts * dt;
			if (seconde < 1) return;
			Instant m = e; m.watts = pousse / seconde; // les watts d'un point sont la moyenne de sa seconde
			pose(m, false); seconde = pousse = 0;
		}
		/** Fin d'un morceau de route : le dernier point dit ou il s'est arrete. */
		void ferme(const Instant& e)
		{
			if (!enRoute) return;
			enRoute = false;
			Instant m = e; m.v = 0; m.watts = seconde > 0 ? pousse / seconde : 0;
			if (t - points.back().t > 0.05) pose(m, false); else { const bool r = points.back().reprise; static_cast<Instant&>(points.back()) = m; points.back().reprise = r; }
			avant = e.dist;
		}
		Bilan bilan() const
		{
			Bilan b;
			if (points.empty()) return b;
			b.km = points.back().dist / 1000; b.monte = points.back().monte; b.roule = roule;
			b.watts = roule > 0 ? travail / roule : 0; b.kmh = roule > 0 ? points.back().dist / roule * 3.6 : 0; b.kmhMax = vmax * 3.6;
			b.kcal = travail / 1000; // le corps rend un quart de ce qu'il brule, et une calorie vaut quatre joules : les deux se compensent
			// La meilleure moyenne sur cinq secondes d'affilee
			double s = 0; int n = 0;
			for (size_t k = 0; k < points.size(); ++k)
			{
				if (points[k].reprise) { s = 0; n = 0; continue; }
				s += points[k].watts; if (++n > 5) { s -= points[k - 5].watts; n = 5; }
				if (n == 5) b.pointe = std::max(b.pointe, s / 5);
				b.haut = std::max(b.haut, points[k].alt);
			}
			return b;
		}

	private:
		bool enRoute = false;
		double seconde = 0, pousse = 0, avant = 0;
		void pose(const Instant& e, bool reprise) { Point p; static_cast<Instant&>(p) = e; p.t = t; p.reprise = reprise; points.push_back(p); }
	};

	/** Heure universelle, au millieme : 2026-12-23T19:32:11.250Z */
	inline std::string heure(double secondes)
	{
		const std::time_t s = std::time_t(std::floor(secondes)); int ms = int(std::floor((secondes - double(s)) * 1000)); ms = std::clamp(ms, 0, 999);
		std::tm g; gmtime_r(&s, &g);
		char b[40]; std::snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday, g.tm_hour, g.tm_min, g.tm_sec, ms); return b;
	}

	/** Massif n'existe pas. Sa trace est posee sur Swains, un atoll du Pacifique de la meme taille et presque de la meme forme, sans habitants : toute la boucle y passe entre la mer et le lagon.
	 *  LATITUDE, LONGITUDE : le milieu de l'ile du jeu. TOURNE : de combien elle tourne vers la gauche, en degres. */
	constexpr double LATITUDE = -11.055113, LONGITUDE = -171.079174, TOURNE = 168.69;
	/** x vers l'est et y vers le sud, en metres dans le jeu. */
	inline void gps(double x, double y, double& latitude, double& longitude)
	{
		const double a = TOURNE * 3.14159265358979 / 180, c = std::cos(a), s = std::sin(a);
		latitude = LATITUDE + (x * s - y * c) / 110614.0;
		longitude = LONGITUDE + (x * c + y * s) / 109267.0;
	}

	/** Le fichier d'activite. depart : secondes depuis 1970. L'altitude est celle du jeu, exacte : le nom de l'appareil le dit, sinon Strava la recalcule au niveau de la mer. */
	inline std::string tcx(const Journal& j, double depart)
	{
		std::string o; o.reserve(600 + j.points.size() * 420);
		char b[700];
		const Bilan t = j.bilan();
		const std::string d = heure(depart);
		o += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<TrainingCenterDatabase xmlns=\"http://www.garmin.com/xmlschemas/TrainingCenterDatabase/v2\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" xmlns:ns3=\"http://www.garmin.com/xmlschemas/ActivityExtension/v2\" "
			"xsi:schemaLocation=\"http://www.garmin.com/xmlschemas/TrainingCenterDatabase/v2 http://www.garmin.com/xmlschemas/TrainingCenterDatabasev2.xsd\">\n";
		std::snprintf(b, sizeof b, " <Activities>\n  <Activity Sport=\"Biking\">\n   <Id>%s</Id>\n   <Lap StartTime=\"%s\">\n    <TotalTimeSeconds>%.1f</TotalTimeSeconds>\n    <DistanceMeters>%.1f</DistanceMeters>\n    <MaximumSpeed>%.3f</MaximumSpeed>\n    <Calories>%d</Calories>\n    <Intensity>Active</Intensity>\n    <TriggerMethod>Manual</TriggerMethod>\n",
			d.c_str(), d.c_str(), j.roule, t.km * 1000, j.vmax, std::clamp(int(std::lround(t.kcal)), 0, 65535)); o += b;
		bool ouvert = false;
		for (const Point& p : j.points)
		{
			if (p.reprise || !ouvert) { if (ouvert) o += "    </Track>\n"; o += "    <Track>\n"; ouvert = true; }
			double la, lo; gps(p.x, p.y, la, lo);
			std::snprintf(b, sizeof b, "     <Trackpoint><Time>%s</Time><Position><LatitudeDegrees>%.7f</LatitudeDegrees><LongitudeDegrees>%.7f</LongitudeDegrees></Position><AltitudeMeters>%.2f</AltitudeMeters><DistanceMeters>%.2f</DistanceMeters>",
				heure(depart + p.t).c_str(), la, lo, p.alt, p.dist); o += b;
			if (p.cadence >= 0) { std::snprintf(b, sizeof b, "<Cadence>%d</Cadence>", std::clamp(int(std::lround(p.cadence)), 0, 254)); o += b; }
			std::snprintf(b, sizeof b, "<Extensions><ns3:TPX><ns3:Speed>%.3f</ns3:Speed><ns3:Watts>%d</ns3:Watts></ns3:TPX></Extensions></Trackpoint>\n", p.v, std::max(0, int(std::lround(p.watts)))); o += b;
		}
		if (ouvert) o += "    </Track>\n";
		std::snprintf(b, sizeof b, "    <Extensions><ns3:LX><ns3:AvgSpeed>%.3f</ns3:AvgSpeed><ns3:AvgWatts>%d</ns3:AvgWatts></ns3:LX></Extensions>\n   </Lap>\n   <Creator xsi:type=\"Device_t\"><Name>Massif with barometer</Name><UnitId>0</UnitId><ProductID>0</ProductID><Version><VersionMajor>1</VersionMajor><VersionMinor>0</VersionMinor></Version></Creator>\n  </Activity>\n </Activities>\n</TrainingCenterDatabase>\n",
			t.kmh / 3.6, int(std::lround(t.watts))); o += b;
		return o;
	}

	/** Un titre qui raconte la sortie. boucle : longueur du tour de l'ile, en metres. */
	inline std::string titre(const Bilan& b, double boucle)
	{
		const int tours = int(b.km * 1000 / boucle + 0.03);
		if (tours > 1) return "Massif : " + std::to_string(tours) + " tours de l'île";
		if (tours == 1) return "Massif : le tour de l'île";
		if (b.haut > 95) return "Massif : montée au col du Cratère";
		return "Massif : balade sur l'île";
	}
	/** Virgule et non point, a la francaise. */
	inline std::string nombre(double v, int decimales) { char b[40]; std::snprintf(b, sizeof b, "%.*f", decimales, v); for (char& c : b) if (c == '.') c = ','; return b; }
	/** 42:10, ou 1:02:10 au-dela d'une heure */
	inline std::string duree(double s) { const int n = int(s); char b[40]; if (n < 3600) std::snprintf(b, sizeof b, "%d:%02d", n / 60, n % 60); else std::snprintf(b, sizeof b, "%d:%02d:%02d", n / 3600, n / 60 % 60, n % 60); return b; }
}
