// La séance : ce qui a été roulé, ses totaux, et le fichier d'activité (TCX) que lisent Strava, Garmin et les autres. Portage de MsfSeance.h.
import { borne } from './outils.js';

const CHAMPS = ['dist', 'monte', 'alt', 'x', 'y', 'v', 'watts', 'cadence', 'place'];
/** Un point par seconde tant qu'il roule. Pied à terre, le temps passe mais rien n'est compté. */
export class Journal {
  points = [];
  t = 0; roule = 0;  // secondes depuis le départ, puis secondes en mouvement
  travail = 0;       // joules
  vmax = 0;
  vrai = 0;          // mètres parcourus à la force des jambes, home trainer relié
  enRoute = false; seconde = 0; pousse = 0; avant = 0;
  get vide() { return this.points.length === 0; }

  /** Une image de jeu. avance : il roule ; jambes : les watts viennent d'un vrai home trainer ; e : ce que le jeu sait à cet instant. */
  pas(dt, avance, jambes, e) {
    this.t += dt;
    if (!avance) { this.ferme(e); return; }
    if (!this.enRoute) { this.pose(e, true); this.enRoute = true; this.seconde = this.pousse = 0; }
    this.roule += dt; this.travail += e.watts * dt; this.vmax = Math.max(this.vmax, e.v);
    if (jambes) this.vrai += Math.max(0, e.dist - this.avant);
    this.avant = e.dist;
    this.seconde += dt; this.pousse += e.watts * dt;
    if (this.seconde < 1) return;
    this.pose({ ...e, watts: this.pousse / this.seconde }, false); // les watts d'un point sont la moyenne de sa seconde
    this.seconde = this.pousse = 0;
  }
  /** Fin d'un morceau de route : le dernier point dit où il s'est arrêté. */
  ferme(e) {
    if (!this.enRoute) return;
    this.enRoute = false;
    const m = { ...e, v: 0, watts: this.seconde > 0 ? this.pousse / this.seconde : 0 }, d = this.points[this.points.length - 1];
    if (this.t - d.t > 0.05) this.pose(m, false); else for (const c of CHAMPS) d[c] = m[c];
    this.avant = e.dist;
  }
  pose(e, reprise) { const p = { t: this.t, reprise }; for (const c of CHAMPS) p[c] = e[c]; this.points.push(p); }
  bilan() {
    const b = { km: 0, roule: 0, monte: 0, watts: 0, pointe: 0, kmh: 0, kmhMax: 0, kcal: 0, haut: 0 }, P = this.points;
    if (!P.length) return b;
    const f = P[P.length - 1];
    b.km = f.dist / 1000; b.monte = f.monte; b.roule = this.roule;
    b.watts = this.roule > 0 ? this.travail / this.roule : 0; b.kmh = this.roule > 0 ? f.dist / this.roule * 3.6 : 0; b.kmhMax = this.vmax * 3.6;
    b.kcal = this.travail / 1000; // le corps rend un quart de ce qu'il brûle, et une calorie vaut quatre joules : les deux se compensent
    // La meilleure moyenne sur cinq secondes d'affilée
    let s = 0, n = 0;
    for (let k = 0; k < P.length; ++k) {
      if (P[k].reprise) { s = 0; n = 0; continue; }
      s += P[k].watts; if (++n > 5) { s -= P[k - 5].watts; n = 5; }
      if (n === 5) b.pointe = Math.max(b.pointe, s / 5);
      b.haut = Math.max(b.haut, P[k].alt);
    }
    return b;
  }
  /** Des points en abrégé, de quoi garder la sortie si l'onglet se ferme. */
  tranche(a, b) { return this.points.slice(a, b).map(p => [+p.t.toFixed(3), p.reprise ? 1 : 0, ...CHAMPS.map(c => +p[c].toFixed(3))]); }
  /** Et la reprendre. */
  static relit(o) {
    const j = Object.assign(new Journal(), { t: o.t, roule: o.roule, travail: o.travail, vmax: o.vmax, vrai: o.vrai });
    j.points = o.points.map(l => { const p = { t: l[0], reprise: !!l[1] }; CHAMPS.forEach((c, k) => { p[c] = l[k + 2]; }); return p; });
    j.avant = j.points.length ? j.points[j.points.length - 1].dist : 0;
    return j;
  }
}

/** Heure universelle, au millième : 2026-12-23T19:32:11.250Z. t : secondes depuis 1970. */
export function heure(t) {
  const s = Math.floor(t), ms = borne(Math.floor((t - s) * 1000), 0, 999);
  return new Date(s * 1000).toISOString().slice(0, 19) + '.' + String(ms).padStart(3, '0') + 'Z';
}
/** Massif n'existe pas. Sa trace est posée sur Swains, un atoll du Pacifique de la même taille et presque de la même forme, sans habitants ni route : toute la boucle y passe entre la mer et le lagon.
 *  LATITUDE, LONGITUDE : le milieu de l'île du jeu. TOURNE : de combien elle tourne vers la gauche, en degrés. */
export const LATITUDE = -11.055113, LONGITUDE = -171.079174, TOURNE = 168.69;
const A = TOURNE * 3.14159265358979 / 180, COS = Math.cos(A), SIN = Math.sin(A);
/** x vers l'est et y vers le sud, en mètres dans le jeu ; rend [latitude, longitude]. */
export const gps = (x, y) => [LATITUDE + (x * SIN - y * COS) / 110614, LONGITUDE + (x * COS + y * SIN) / 109267];
/** Comme printf : un demi exact va vers le chiffre pair. */
const fixe = (v, d) => { const x = v * 10 ** d, f = Math.floor(x); return x - f === 0.5 && f % 2 === 0 ? (f / 10 ** d).toFixed(d) : v.toFixed(d); };
const rond = x => x < 0 ? -Math.floor(-x + 0.5) : Math.floor(x + 0.5);

/** Le fichier d'activité. L'altitude est celle du jeu, exacte : le nom de l'appareil le dit, sinon Strava la recalcule au niveau de la mer. */
export function tcx(j, depart) {
  const t = j.bilan(), d = heure(depart), o = [];
  o.push('<?xml version="1.0" encoding="UTF-8"?>\n<TrainingCenterDatabase xmlns="http://www.garmin.com/xmlschemas/TrainingCenterDatabase/v2" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:ns3="http://www.garmin.com/xmlschemas/ActivityExtension/v2" xsi:schemaLocation="http://www.garmin.com/xmlschemas/TrainingCenterDatabase/v2 http://www.garmin.com/xmlschemas/TrainingCenterDatabasev2.xsd">\n');
  o.push(` <Activities>\n  <Activity Sport="Biking">\n   <Id>${d}</Id>\n   <Lap StartTime="${d}">\n    <TotalTimeSeconds>${fixe(j.roule, 1)}</TotalTimeSeconds>\n    <DistanceMeters>${fixe(t.km * 1000, 1)}</DistanceMeters>\n    <MaximumSpeed>${fixe(j.vmax, 3)}</MaximumSpeed>\n    <Calories>${borne(rond(t.kcal), 0, 65535)}</Calories>\n    <Intensity>Active</Intensity>\n    <TriggerMethod>Manual</TriggerMethod>\n`);
  let ouvert = false;
  for (const p of j.points) {
    if (p.reprise || !ouvert) { if (ouvert) o.push('    </Track>\n'); o.push('    <Track>\n'); ouvert = true; }
    const [la, lo] = gps(p.x, p.y);
    o.push(`     <Trackpoint><Time>${heure(depart + p.t)}</Time><Position><LatitudeDegrees>${la.toFixed(7)}</LatitudeDegrees><LongitudeDegrees>${lo.toFixed(7)}</LongitudeDegrees></Position><AltitudeMeters>${fixe(p.alt, 2)}</AltitudeMeters><DistanceMeters>${fixe(p.dist, 2)}</DistanceMeters>`);
    if (p.cadence >= 0) o.push(`<Cadence>${borne(rond(p.cadence), 0, 254)}</Cadence>`);
    o.push(`<Extensions><ns3:TPX><ns3:Speed>${fixe(p.v, 3)}</ns3:Speed><ns3:Watts>${Math.max(0, rond(p.watts))}</ns3:Watts></ns3:TPX></Extensions></Trackpoint>\n`);
  }
  if (ouvert) o.push('    </Track>\n');
  o.push(`    <Extensions><ns3:LX><ns3:AvgSpeed>${fixe(t.kmh / 3.6, 3)}</ns3:AvgSpeed><ns3:AvgWatts>${rond(t.watts)}</ns3:AvgWatts></ns3:LX></Extensions>\n   </Lap>\n   <Creator xsi:type="Device_t"><Name>Massif with barometer</Name><UnitId>0</UnitId><ProductID>0</ProductID><Version><VersionMajor>1</VersionMajor><VersionMinor>0</VersionMinor></Version></Creator>\n  </Activity>\n </Activities>\n</TrainingCenterDatabase>\n`);
  return o.join('');
}

/** Un titre qui raconte la sortie. boucle : longueur du tour de l'île, en mètres. */
export function titre(b, boucle) {
  const tours = Math.trunc(b.km * 1000 / boucle + 0.03);
  if (tours > 1) return `Massif : ${tours} tours de l'île`;
  if (tours === 1) return "Massif : le tour de l'île";
  if (b.haut > 95) return 'Massif : montée au col du Cratère';
  return "Massif : balade sur l'île";
}
/** Virgule et non point, à la française. */
export const nombre = (v, decimales) => fixe(v, decimales).replace('.', ',');
/** 42:10, ou 1:02:10 au-delà d'une heure */
export function duree(s) { const n = Math.trunc(s), d = x => String(x).padStart(2, '0'); return n < 3600 ? `${Math.trunc(n / 60)}:${d(n % 60)}` : `${Math.trunc(n / 3600)}:${d(Math.trunc(n / 60) % 60)}:${d(n % 60)}`; }
