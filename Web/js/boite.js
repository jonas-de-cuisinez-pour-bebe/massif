// Boîte de vitesses virtuelle : le vélo n'a qu'un pignon sur le home trainer, le jeu imite toute une gamme en réglant le frein. Portage de MsfGearbox.h.
import { borne } from './outils.js';
export const VITESSES = 24, ROUE = 2.1, MASSE = 83, CRR = 0.004, AIR = 1.2 * 0.32;

/** Tours de roue pour un tour de pédale : 11 % d'écart entre deux vitesses. */
export const rapport = n => 0.42 * Math.pow(1.11, n);
/** Vitesse que cette puissance permet de tenir sur cette pente, en m/s. */
export function allure(watts, pente) {
  let a = 0, b = 25;
  for (let k = 0; k < 24; ++k) { const v = (a + b) / 2; if (v * (MASSE * 9.81 * (pente + CRR) + 0.5 * AIR * v * v) < watts) a = v; else b = v; }
  return a;
}
/** Pente ressentie dans les pédales : entière en montée, adoucie en descente pour qu'il reste quelque chose à pousser. */
export const ressentie = pente => pente > 0 ? pente : pente * 0.3;
/** Ce qu'une pente demande de plus qu'un plat. */
export const relief = pente => 1 + 4 * borne(pente, -0.06, 0.1);

/** Loi du frein. Valeurs de départ mesurées sur un Van Rysel D100 ; les autres s'apprennent en roulant. */
export class Loi {
  masse = 67.3; frottement = 2.6; obei = 0.15; raide = 0.06; // raide : pente la plus forte qu'il sait imiter
  flou = [[90, 0, 0], [0, 6, 0], [0, 0, 0.12]]; // ce qu'on ignore encore de ces trois valeurs (variances)
  force(f, v) { return this.masse * 9.81 * (f.pente + f.roulement) + 0.5 * (AIR + this.obei * (f.air - AIR)) * v * v + this.frottement; }
  apprend(dt, f, v, reel) {
    const F = this.flou, h = [9.81 * (f.pente + f.roulement), 1, 0.5 * (f.air - AIR) * v * v], Ph = [0, 0, 0];
    let d = 3.2 / borne(dt, 0.005, 1); // bruit de la mesure, en N², compté une fois par seconde
    for (let i = 0; i < 3; ++i) Ph[i] = F[i][0] * h[0] + F[i][1] * h[1] + F[i][2] * h[2];
    for (let i = 0; i < 3; ++i) d += h[i] * Ph[i];
    const e = borne(reel - this.force(f, v), -15, 15) / d;
    this.masse = borne(this.masse + Ph[0] * e, 35, 130);
    this.frottement = borne(this.frottement + Ph[1] * e, 0, 12);
    this.obei = borne(this.obei + Ph[2] * e, 0, 1);
    for (let i = 0; i < 3; ++i) for (let j = 0; j < 3; ++j) F[i][j] -= Ph[i] * Ph[j] / d;
    F[0][0] += 0.02 * dt; F[1][1] += 0.002 * dt; F[2][2] += 0.00004 * dt; // il chauffe, il s'use : on reste à l'écoute
  }
  /** Valeurs retenues d'une sortie précédente : on y croit davantage qu'aux valeurs de départ. */
  connue() { this.flou[0][0] = 16; this.flou[1][1] = 1; this.flou[2][2] = 0.02; }
}
/** Traduit la force voulue à la vitesse v en ce que ce frein sait faire. */
export function traduit(force, v, L) {
  const poids = L.masse * 9.81, u = Math.max(v, 3), s = (force - L.frottement - 0.5 * AIR * v * v) / poids - CRR, f = { pente: borne(s, 0, L.raide), roulement: CRR, air: AIR };
  if (L.obei > 0.3) f.air = borne(AIR + 2 * (s - f.pente) * poids / (u * u * L.obei), 0, 2.55);
  return f;
}

/** Les jambes, devinées d'après la roue quand le home trainer ne donne pas la cadence. */
export class Jambes {
  developpement = 5; // mètres par tour de pédale, sur le vrai pignon
  inertie = 15.5;    // kg, mesurée en laissant le volant s'arrêter
  poussent = false; tournent = false; cadence = 0;
  vus = [{ t: 0, v: 0, w: 0 }, { t: 0, v: 0, w: 0 }, { t: 0, v: 0, w: 0 }]; n = 0; pousse = -99;
  mesure(t, kmh, watts) {
    const v = kmh / 3.6;
    this.vus[this.n++ % 3] = { t, v, w: watts };
    if (this.n < 3) return;
    const a = this.vus[this.n % 3], dt = t - a.t, moyen = (this.vus[0].w + this.vus[1].w + this.vus[2].w) / 3;
    if (dt > 0.2 && dt < 4) {
      const p = moyen + this.inertie * (v + a.v) / 2 * (v - a.v) / dt;
      if (this.poussent ? p < 0.25 * moyen : p > 0.6 * moyen) this.poussent = !this.poussent;
    }
    if (v < 0.6) this.poussent = false;
    if (this.poussent) this.pousse = t;
    this.tournent = this.poussent || (v >= 0.6 && t - this.pousse < 0.95); // un creux aussi court n'est pas un arrêt
    this.cadence = this.tournent ? v / this.developpement * 60 : 0;
  }
}

export class Boite {
  automatique = true; vitesse = 13;
  effort = 90; // puissance récente du cycliste, ramenée au plat
  base = 84;   // cadence de croisière sur le plat ; les boutons la déplacent
  gout = 84;   // la même, tirée vers celle que le cycliste garde vraiment
  loi = new Loi();
  calme = 0; repos = 9; elan = 0; stable = 0;
  tenue = { pente: 0, roulement: CRR, air: AIR };
  static retenue(pente) { return 1 - 1.7 * borne(pente, 0, 0.1); }
  visee(pente) { return this.gout * Boite.retenue(pente); }
  /** Bouton + ou -. En automatique, la boîte garde le décalage. */
  change(d) {
    this.vitesse = borne(this.vitesse + d, 0, VITESSES - 1); this.calme = 0;
    if (!this.automatique) return;
    const k = Math.pow(1.11, -d);
    this.base = borne(this.base * k, 60, 108); this.gout = borne(this.gout * k, 60, 108);
  }
  /** Une image de jeu. watts et cadence : le cycliste ; v : sa roue sur le home trainer, en m/s ; pente : celle de la route. */
  pas(dt, watts, cadence, v, developpement, pente) {
    const roule = cadence > 15 && watts > 6;
    this.calme += dt; this.stable += dt;
    this.repos = roule ? 0 : this.repos + dt;
    this.elan = this.repos > 1 ? 0 : this.elan + dt;
    const peine = roule && this.elan > 4 && cadence < 50;
    if (roule) this.effort += (borne(watts / relief(pente), 40, 600) - this.effort) * (1 - Math.exp(-dt / (peine ? 1.5 : 5)));
    else if (this.repos > 8) this.effort += (80 - this.effort) * (1 - Math.exp(-dt / 2)); // de quoi repartir en douceur
    if (roule && this.calme > 3 && Math.abs(pente) < 0.02 && cadence > 60 && cadence < 110) this.gout += ((borne(cadence / Boite.retenue(pente), 60, 108) - this.gout) / 15 + (this.base - this.gout) / 30) * dt;
    if (roule && this.stable > 2.5 && v > 3 && watts > 25) this.loi.apprend(dt, this.tenue, v, watts / v);
    if (this.automatique) {
      const tours = allure(this.effort * relief(pente), ressentie(pente)) * 60 / ROUE / this.visee(pente);
      const ecart = peine ? -3 : borne(Math.log(Math.max(tours, 0.01) / 0.42) / Math.log(1.11), 0, VITESSES - 1) - this.vitesse;
      if ((ecart > 0.9 || ecart < -0.9) && this.calme > borne(1.4 / Math.abs(ecart), 0.3, 1.2)) { this.vitesse = borne(this.vitesse + (ecart > 0 ? 1 : -1), 0, VITESSES - 1); this.calme = 0; }
    }
    // Le vrai pignon tourne k fois moins vite que la roue imitée : la même puissance demande une autre pente et un autre air.
    const k = rapport(this.vitesse) * ROUE / developpement;
    const f = traduit(k * MASSE * 9.81 * (ressentie(pente) + CRR) + 0.5 * k * k * k * AIR * v * v, v, this.loi);
    if (Math.abs(f.pente - this.tenue.pente) > 0.0025 || Math.abs(f.air - this.tenue.air) > 0.06) { this.tenue = f; this.stable = 0; }
    return this.tenue;
  }
}
