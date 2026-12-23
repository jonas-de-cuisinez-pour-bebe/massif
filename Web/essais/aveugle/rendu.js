// Une fausse fabrique d'images : elle répond à tout et ne dessine rien.
import { tourne } from '/js/outils.js';
const rien = () => {};
export class Rendu {
  constructor() { this.ombres = []; this.finesse = 1; this.oeil = { p: [0, 0, 0], d: [1, 0, 0], vise(p, q) { this.p = p; this.d = tourne(q, [1, 0, 0]); } }; this.taille = (l, h, ratio) => Object.assign(this, { l, h, ratio }); this.regle = this.dessine = this.attend = this.debutPhoto = this.posePhoto = this.finPhoto = rien; }
  developpe() { const t = document.createElement('canvas'), n = this.n = (this.n ?? 0) + 1; t.width = 1440; t.height = 1800; const g = t.getContext('2d'), f = g.createLinearGradient(0, 0, 0, 1800); [['#4E9A9A', 0], ['#EBC9A0', .45], ['#6B7A2A', .55], ['#55463C', 1]].forEach(([c, k]) => f.addColorStop(k, c)); g.fillStyle = f; g.fillRect(0, 0, 1440, 1800); g.fillStyle = '#C8450F'; g.beginPath(); g.arc(720, 900, 260, 0, 7); g.fill(); g.fillStyle = '#F4E9D5'; g.font = '300px Caprasimo'; g.fillText(n, 630, 1000); return t; }
}
