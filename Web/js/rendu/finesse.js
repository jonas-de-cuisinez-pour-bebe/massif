// La netteté s'adapte : on calcule plus ou moins de points, et l'image reste fluide. Avant de changer, on mesure ce qu'une image coûte vraiment : un retard peut venir d'ailleurs.
const PALIERS = [0.7, 0.85, 1, 1.15, 1.3, 1.5, 1.75, 2], ESSAIS = 5;

export class Finesse {
  constructor(rendu, depart = 1.5) {
    this.rendu = rendu; this.k = Math.max(0, PALIERS.findLastIndex(p => p <= depart + 0.01)); this.t = 0; this.n = this.tard = this.mal = 0;
    this.lourd = PALIERS.map(() => 0); this.peine = PALIERS.map(() => 60); // jusqu'à quand un palier trop lourd est écarté, et pour combien de temps la prochaine fois
    this.suivant = 8; this.repos = 1; this.couts = []; this.mesure = 0; this.sens = 0; this.fige = false; // mesure : images encore à chronométrer
  }
  get valeur() { return PALIERS[this.k]; }
  passe(k) { this.k = k; this.rendu.regle(PALIERS[k]); this.repos = 1; this.suivant = this.t + 12; this.n = this.tard = this.mal = 0; }
  chronometre(sens) { this.sens = sens; this.mesure = ESSAIS; this.couts = []; }
  /** Une image vient de sortir. ecart : secondes depuis la précédente ; cadence : durée normale d'une image. */
  image(ecart, cadence = 1 / 60) {
    this.t += ecart; if (this.fige || this.mesure || ecart > 0.3) return; // onglet qui revient, page qui s'ouvre
    if (this.repos > 0) { this.repos -= ecart; return; }                  // un changement de taille coûte une image ou deux : on ne le compte pas
    ++this.n; if (ecart > cadence * 1.6) ++this.tard;
    if (this.n * cadence >= 1) { this.mal = this.tard > this.n * 0.08 ? this.mal + 1 : 0; this.n = this.tard = 0; if (this.mal) this.suivant = this.t + 12; }
    if (this.mal >= 2 && this.k > 0) { this.mal = 0; this.chronometre(-1); return; }
    const haut = PALIERS[this.k + 1]; if (this.t > this.suivant) { this.suivant = this.t + 12; if (haut <= this.rendu.ratio + 0.01 && this.lourd[this.k + 1] < this.t) this.chronometre(1); }
  }
  /** Ce qu'une image a coûté, carte graphique comprise, en secondes. */
  cout(s, cadence = 1 / 60) {
    this.couts.push(s); if (--this.mesure) return;
    const c = this.couts.sort((a, b) => a - b)[ESSAIS >> 1], { k } = this; this.dernier = c;
    if (this.sens > 0) { if (c * (PALIERS[k + 1] / PALIERS[k]) ** 1.7 < cadence * 0.8) this.passe(k + 1); }
    else if (c > cadence * 0.75) { this.lourd[k] = this.t + this.peine[k]; this.peine[k] = Math.min(this.peine[k] * 3, 3600); this.passe(k - 1); }
    else this.repos = 20; // les images sont en retard, mais pas à cause du dessin
  }
}
