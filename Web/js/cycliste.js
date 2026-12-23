// Le cycliste du joueur : watts, vitesse, arrêt, silhouette et caméras. Portage de AMsfRider::Ride, Place, Fidget et Film.
import { borne, entre, lisse, reste, versBut, plus, moins, cap, quat, DEG, TOUR } from './outils.js';
import { talus } from './ile.js';
import { avance, allureVirage, cadencePour } from './physique.js';
import * as arret from './arret.js';

export const VOIE = 1.6, RAYON_ROUE = 0.338; // on roule à droite
export const TOURNE = 16, POSE = 6, ELAN = 6, REPOS = 4, SILHOUETTES = TOURNE + POSE + ELAN + REPOS;

export class Coureur {
  /** penchePied, pencheElan : inclinaison du vélo à chaque étape des deux gestes, en degrés. */
  constructor(ile, penchePied, pencheElan) {
    this.ile = ile; this.penchePied = penchePied; this.pencheElan = pencheElan;
    this.S = 0; this.V = 6; this.watts = 150; this.but = 180; this.cadence = 80;
    this.monte = 0; this.roule = 0; this.chrono = 0; this.croisiere = 180;
    this.roues = 0; this.penche = 0; this.lieu = ''; this.ageLieu = 100;
    this.geste = 0; this.lequel = 0; // à l'arrêt : temps du petit geste en cours, et lequel
    this.corps = new arret.Cycliste(); this.pousse = false; this.vue = 0; this.elle = false; this.parti = null;
  }
  /** Sur la ligne : du plat, une ligne droite, la mer à droite. Il attend, pied à terre. */
  enPlace() { this.S = this.ile.sA(1.95); this.V = 0; this.but = 0; this.watts = 0; this.cadence = 0; this.corps.enPlace(); this.lieu = ''; }
  vaA(T) { this.S = this.ile.sA(T); this.V = Math.max(this.V, 6); if (this.corps.etat !== arret.ROULE) this.corps.enRoute(); this.lieu = ''; }
  /** Touche N : le lieu suivant. */
  suivant() {
    const t = this.ile.tA(this.S); let mieux = this.ile.lieux[0].T + 15;
    for (const l of this.ile.lieux) if (l.T > t + 0.05 && l.T < mieux) mieux = l.T;
    this.vaA((mieux + 0.01) % 15);
  }

  /** Une image de jeu. pilote : { main, attend, watts, cadence, pousse } ; journal : la séance ; clos : la sortie est finie. */
  avance(dt, pilote, journal, clos) {
    const I = this.ile, main = pilote.main;
    this.watts = clos ? versBut(this.watts, 0, dt, 4) : main ? versBut(this.watts, pilote.watts, dt, 2.5) : versBut(this.watts, pilote.attend ? 0 : this.but, dt, 1.5);
    // On freine avant une épingle, pas dedans.
    let limite = 1e9;
    for (let k = 0; k < 12; ++k) { const c = allureVirage(I.courbe(this.S + k * 4)); limite = Math.min(limite, Math.sqrt(c * c + 2 * 3.2 * k * 4)); }
    this.pousse = !clos && (main ? pilote.pousse : !pilote.attend && this.but > 5);
    let fait = 0;
    if (this.corps.roule) for (let il = dt; il > 1e-6; il -= 0.01) {
      const h = Math.min(il, 0.01);
      this.V = avance(this.V, this.watts, I.pente(this.S + fait), h);
      if (this.V > limite) this.V = Math.max(limite, this.V - 7 * h);
      fait += this.V * h;
    }
    const g = I.pente(this.S), libre = this.V;
    // L'arrêt, le pied à terre et le départ ont leur propre allure.
    this.V = this.corps.pas(dt, this.V, this.pousse, Math.max(this.cadence, 40), g);
    if (this.V !== libre) fait = this.V * dt;
    this.S += fait;
    if (this.S > I.tour) this.S -= I.tour;
    if (!clos) {
      const immobile = this.corps.immobile, frais = journal.vide;
      this.roule += fait; this.monte += Math.max(0, g) * fait;
      if (!immobile) this.chrono += dt;
      if (frais && !immobile) this.parti = Date.now();
      if (!frais || !immobile) journal.pas(dt, !immobile, main, this.ici(pilote));
    }
    this.cadence = main ? versBut(this.cadence, pilote.cadence, dt, 4) : versBut(this.cadence, cadencePour(this.watts, g), dt, 1.2);
    this.roues = (this.roues + fait / RAYON_ROUE) % TOUR;
    this.penche = versBut(this.penche, Math.atan(this.V * this.V * I.courbe(this.S + this.V * 0.15) / 9.81), dt, 4);
    const ou = I.lieu(this.S);
    if (this.lieu !== ou) { this.lieu = ou; this.ageLieu = 0; }
    this.ageLieu += dt;
  }
  /** Ce que la séance retient de cet instant. Une cadence devinée n'entre pas dans le fichier. */
  ici(pilote) {
    const p = this.ile.a(this.S);
    return { dist: this.roule, monte: this.monte, alt: p[2], x: p[0], y: p[1], v: this.V, watts: this.watts, cadence: pilote.main && pilote.cadenceMesuree ? this.cadence : -1, place: this.S };
  }
  /** À l'arrêt : il respire, regarde la vue, jette un œil au guidon. */
  patiente(dt) {
    if (this.corps.etat === arret.PIED_A_TERRE && this.corps.redresse >= 1) {
      this.geste += dt;
      if (this.geste > (this.lequel ? 3.8 : 6.8)) { this.geste = 0; this.lequel = this.lequel ? 0 : Math.random() < 0.5 ? 1 : 2; }
    } else this.geste = this.lequel = 0;
  }
  petitGeste() {
    const t = this.geste;
    if (this.lequel === 0) return 0.5 - 0.5 * Math.cos(t * TOUR / 3.4); // deux respirations
    return lisse(0, 0.9, t) * (1 - lisse(2.6, 3.6, t)) * (0.94 + 0.06 * Math.cos(t * 1.9));
  }
  /** Quelle silhouette, où en est-elle de son geste, et où est le vélo. Rend { pose, part, p, q } en mètres. */
  place() {
    const I = this.ile, c = this.corps, t = c.tour * TOURNE;
    let k = Math.floor(t) % TOURNE, part = reste(t), penche = 0.7 * Math.sin(c.tour * TOUR) * borne(c.allure * 1.5, 0, 1);
    const suit = (L, de, g) => { const x = borne(g, 0, 1) * (L.length - 1), j = Math.min(Math.floor(x), L.length - 2); k = de + j; part = x - j; penche = entre(L[j], L[j + 1], part); };
    if (c.etat === arret.POSE_LE_PIED) suit(this.penchePied, TOURNE, c.geste);
    else if (c.etat === arret.S_ELANCE) suit(this.pencheElan, TOURNE + POSE, c.geste);
    else if (c.immobile) {
      const r = TOURNE + POSE + ELAN, haut = c.redresse >= 1;
      k = haut ? r + 1 + this.lequel : r;
      part = haut ? this.petitGeste() : lisse(0, 1, c.redresse);
      penche = this.penchePied[this.penchePied.length - 1];
    }
    const [tangage, lacet] = cap(I.dir(this.S)), p = plus(I.a(this.S), I.droite(this.S), VOIE);
    p[2] += talus(VOIE) + 0.005;
    return { pose: k, part, p, q: quat(tangage, lacet, this.penche * DEG + penche), tangage, lacet };
  }
  /** Où est la caméra, ce qu'elle regarde et son champ, en degrés. */
  filme() {
    const I = this.ile, route = (ds, lat, h) => { const q = this.S + ds, p = plus(I.a(q), I.droite(q), lat); p[2] += h; return p; };
    let a, b, champ = 72;
    if (this.vue === 0) { a = route(-4.3, 2.35, 2.05); b = route(6, 1.1, 1); }
    else if (this.vue === 1) { a = route(3.1, 4.5, 1.15); b = route(0.1, VOIE, 0.92); champ = 58; }
    else if (this.vue === 2) { a = route(0.62, VOIE, 1.62); b = route(14, VOIE - 0.4, 1.1); champ = 84; }
    else { a = route(-19, 1.5, 15); b = route(11, 0.5, 0); champ = 66; }
    a[2] = Math.max(a[2], I.surface(a[0], a[1]) + 0.6);
    const [tangage, lacet] = cap(moins(b, a));
    return { a, b, q: quat(tangage, lacet, 0), champ };
  }
}
