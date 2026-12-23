// Arrêt, pied à terre et départ du cycliste : une machine à états. Portage de MsfArret.h.
export const POSE = 1.15, REDRESSE = 0.9, PENCHE = 0.28, ELAN = 1.05; // secondes : poser le pied, se redresser, se repencher, s'élancer
const LENT = 2.5, POSER = 1.1; // m/s : sous 9 km/h sans pédaler on freine ; sous 4 km/h on sort le pied
const ROUE_LIBRE = 0.75;       // manivelles à plat, pied gauche devant
const PRET = 2 / 3;
export const ROULE = 0, POSE_LE_PIED = 1, PIED_A_TERRE = 2, SE_PENCHE = 3, S_ELANCE = 4;

export class Cycliste {
  constructor() { this.enRoute(); }
  /** Lancé, en selle. */
  enRoute() {
    this.etat = ROULE;
    this.geste = 0;    // avancement du geste en cours, de 0 à 1 ; à l'arrêt : secondes passées pied à terre
    this.redresse = 0; // à l'arrêt : 0 encore penché, 1 redressé
    this.sans = 0;     // secondes sans pédaler
    this.tour = ROUE_LIBRE; this.allure = 0; // manivelles : position (tours) et tours par seconde
    this.v0 = 0; this.freine = 0; // vitesse au moment où le pied sort ; freinage en cours, en m/s²
    this.retour = false;          // il se ravise : le geste repart en arrière
  }
  /** Pied au sol, sur la ligne. */
  enPlace() { this.enRoute(); this.etat = PIED_A_TERRE; this.redresse = 1; this.geste = 10; this.sans = 99; }
  get immobile() { return this.etat === PIED_A_TERRE || this.etat === SE_PENCHE; }
  /** Le cycliste ne pèse sur la route que s'il roule : ailleurs le geste décide de la vitesse. */
  get roule() { return this.etat === ROULE || (this.etat === POSE_LE_PIED && this.retour); }

  /** Une image de jeu. v : vitesse sortie de la physique ; pousse : il pédale ; cadence en tours par minute ; pente : celle de la route. Rend la vitesse à appliquer. */
  pas(dt, v, pousse, cadence, pente) {
    this.sans = pousse ? 0 : this.sans + dt;
    const file = pente < -0.008; // la route l'entraîne toute seule : on se laisse rouler
    switch (this.etat) {
      case ROULE:
        if (pousse) { this.freine = 0; v = Math.max(v, 0.55); } // jamais de surplace : la plus petite poussée fait avancer
        else if (this.sans > 2 && v < LENT && !file) { this.freine = Math.min(this.freine + dt * 1.6, 1); v = Math.max(0, v - this.freine * dt); }
        else this.freine = Math.max(0, this.freine - dt * 2);
        this.jambes(dt, pousse, cadence);
        if (!pousse && this.sans > 1 && v < POSER && !file && (this.pret || v < 0.15)) { this.etat = POSE_LE_PIED; this.geste = 0; this.v0 = v; this.retour = false; }
        break;
      case POSE_LE_PIED: {
        this.tour = ROUE_LIBRE; this.allure = 0;
        if (pousse && this.geste < 0.6) this.retour = true;
        if (!pousse) this.retour = false;
        const duree = this.v0 > 0.5 ? POSE : POSE * 0.8;
        if (this.retour) {
          this.geste -= dt / duree * 1.4; v = Math.max(v, 0.55);
          if (this.geste <= 0) { this.geste = 0; this.etat = ROULE; this.retour = false; }
          break;
        }
        const avant = this.v0 * Math.max(0, 1 - this.geste / 0.84);
        this.geste += dt / duree;
        v = Math.min(avant, this.v0 * Math.max(0, 1 - this.geste / 0.84));
        if (this.geste >= 1) { this.etat = PIED_A_TERRE; this.geste = 0; this.redresse = 0; v = 0; }
        break;
      }
      case PIED_A_TERRE:
        v = 0; this.geste += dt;
        if (pousse) { this.etat = SE_PENCHE; this.geste = 0; break; }
        this.redresse = Math.min(1, this.redresse + dt / REDRESSE);
        break;
      case SE_PENCHE: // il se repenche sur le guidon avant de pousser
        v = 0;
        this.redresse = Math.max(0, this.redresse - dt / PENCHE);
        if (this.redresse <= 0) { this.etat = S_ELANCE; this.geste = 0; }
        break;
      case S_ELANCE:
        this.geste += dt / ELAN;
        v = 1.15 * ELAN * Math.min(1, this.geste); // la première poussée lance doucement le vélo
        this.tour = PRET + (1 - PRET) * Math.min(1, this.geste); this.allure = (1 - PRET) / ELAN;
        if (this.geste >= 1) { this.etat = ROULE; this.tour = 0; this.geste = 0; this.sans = pousse ? 0 : 0.6; }
        break;
    }
    return v;
  }
  get pret() { return this.allure === 0 && Math.abs(this.tour - ROUE_LIBRE) < 1e-6; }
  /** Les jambes suivent la cadence ; quand il arrête de pousser, elles finissent leur tour et se posent pédales à plat, sans à-coup. */
  jambes(dt, pousse, cadence) {
    if (pousse) { this.allure += (cadence / 60 - this.allure) * (1 - Math.exp(-dt * 5)); this.tour += this.allure * dt; this.tour -= Math.floor(this.tour); return; }
    if (this.pret) return;
    let reste = ROUE_LIBRE - this.tour; reste -= Math.floor(reste);
    const frein = this.allure * this.allure / (2 * Math.max(reste, 1e-4));
    if (frein > 3 && this.allure > 0.3) { /* trop lancé pour s'arrêter là : encore un tour */ }
    else if (this.allure * dt >= reste || reste < 1e-4) { this.tour = ROUE_LIBRE; this.allure = 0; return; }
    else if (frein >= 1.5) this.allure = Math.max(0.15, this.allure - frein * dt);
    else if (this.allure < 0.75) this.allure = Math.min(0.75, this.allure + 2 * dt);
    this.tour += this.allure * dt; this.tour -= Math.floor(this.tour);
  }
}
