// La netteté s'adapte : on calcule plus ou moins de points, et l'image reste fluide.
// Au départ, elle vient d'une vraie mesure, faite derrière l'affiche, la carte graphique lancée à fond. En route on ne chronomètre plus : une carte peu occupée ralentit pour s'économiser,
// et chaque image paraîtrait deux fois trop lente. Seuls comptent les retards constatés ; et si calculer moins de points n'y change rien, c'est qu'ils viennent d'ailleurs.
const PALIERS = [0.7, 0.85, 1, 1.15, 1.3, 1.5, 1.75], NATIF = 2;
const POIDS = 0.6;           // quatre fois plus de points ne coûtent que 2,3 fois plus : les ombres et les formes ont leur prix à elles
const RESERVE = 0.72 / 60;   // secondes par image à ne pas dépasser au départ : le reste sert aux endroits chargés
const AISE = 0.55 / 60;      // le tout dernier cran se voit à peine : seulement si la carte graphique ne risque pas d'en chauffer

export class Finesse {
  /** rendu : l, h, ratio et regle(). */
  constructor(rendu) { this.rendu = rendu; this.t = 0; this.prix = 0; this.fige = false; this.accorde(); }
  get valeur() { return this.P[this.k]; }
  /** Ce que coûterait une image à la netteté p, en secondes. */
  cout(p) { return this.prix * (this.rendu.l * this.rendu.h * p * p) ** POIDS; }
  /** Une autre fenêtre ou un autre écran : les paliers possibles, et le plus haut que cette carte graphique tient à l'aise. */
  accorde() {
    const max = Math.min(NATIF, this.rendu.ratio), autre = max !== this.max;
    if (autre) { // lourd : jusqu'à quand un palier est écarté ; peine : pour combien de temps la prochaine fois
      this.max = max; this.P = [...PALIERS.filter(p => p < max), max]; this.k = Math.max(0, this.P.findLastIndex(p => p <= 1.5)); this.lourd = this.P.map(() => 0); this.peine = this.P.map(() => 60); this.patience = 20; this.chute = null;
    }
    this.plafond = this.prix ? Math.max(0, this.P.findLastIndex(p => this.cout(p) < (p > 1.75 ? AISE : RESERVE))) : this.k;
    this.passe(autre ? this.plafond : Math.min(this.k, this.plafond));
  }
  /** Ce que des images ont coûté à la netteté du moment, un peu partout sur l'île, en secondes. On se règle sur les endroits chargés. */
  etalonne(couts) { const c = [...couts].sort((a, b) => a - b)[Math.floor(couts.length * 0.8)]; if (!(c > 0)) return; this.prix = 1; this.prix = c / this.cout(this.valeur); this.accorde(); this.passe(this.plafond); }
  passe(k) { this.k = k; this.rendu.regle(this.valeur); this.n = this.tard = this.mal = this.duree = 0; this.repos = 1; this.depuis = this.t; }
  /** Une image vient de sortir. ecart : secondes depuis la précédente ; cadence : durée normale d'une image. */
  image(ecart, cadence = 1 / 60) {
    this.t += ecart; if (this.fige || ecart > 0.3) return; // onglet qui revient, page qui s'ouvre
    if (this.repos > 0) { this.repos -= ecart; return; }   // un changement de taille coûte une image ou deux : on ne le compte pas
    ++this.n; this.duree += ecart; if (ecart > cadence * 1.6) ++this.tard;
    if (this.n * cadence < 1) return;
    const part = this.tard / this.n, moyen = this.duree / this.n; this.n = this.tard = this.duree = 0; // on juge soixante images à la fois
    if (part > 0.08) { this.depuis = this.t; if (++this.mal >= 2) this.descend(part, moyen); return; }
    this.mal = 0; this.chute = null;
    if (this.k < this.plafond && this.t - this.depuis > 12 && this.lourd[this.k + 1] < this.t) this.passe(this.k + 1);
  }
  /** Trop de retards : un palier de moins, deux quand presque toutes les images traînent. */
  descend(part, moyen) {
    const c = this.chute ??= { k: this.k, moyen };
    if (!this.k) { // tout en bas, et toujours en retard
      if (!c.k || moyen < c.moyen * 0.85) { this.mal = 0; return; } // c'était bien le dessin : on reste là
      for (let i = 1; i <= c.k; ++i) { this.lourd[i] = 0; this.peine[i] = 60; } // rien n'a changé : le retard vient d'ailleurs, autant garder une belle image
      this.chute = null; this.passe(c.k); this.repos = this.patience; this.patience = Math.min(this.patience * 2, 600); return;
    }
    const bas = Math.max(0, this.k - (part > 0.5 ? 2 : 1));
    for (let i = this.k; i > bas; --i) { this.lourd[i] = this.t + this.peine[i]; this.peine[i] = Math.min(this.peine[i] * 2, 900); }
    this.passe(bas);
  }
}
