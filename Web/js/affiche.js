// L'affiche d'accueil, années soixante-dix : la route arc-en-ciel sert de barre de chargement. Portage de AMsfHud::Poster et AMsfHud::Palm.
import { entre, TOUR } from './outils.js';
import { C, SOLEIL, bandes, disque, ecrit } from './dessin.js';

const BAS = 1.09; // l'affiche dépasse un peu en bas : ses vagues finissent de monter quand elle se lève
/** Cocotier en ombre chinoise, d'un seul tenant. */
function cocotier(pied, tete, taille) {
  const o = new Path2D(), G = [], D = [], milieu = [entre(pied[0], tete[0], 0.25), entre(pied[1], tete[1], 0.6)];
  const forme = P => { let s = 0; P.forEach((p, i) => { const q = P[(i + 1) % P.length]; s += p[0] * q[1] - q[0] * p[1]; }); if (s < 0) P = [...P].reverse(); P.forEach((p, i) => i ? o.lineTo(...p) : o.moveTo(...p)); o.closePath(); };
  for (let i = 0; i <= 14; ++i) {
    const t = i / 14, l = taille * entre(0.050, 0.024, t) * (i % 2 ? 1 : 0.88), p = [0, 1].map(k => pied[k] * (1 - t) * (1 - t) + milieu[k] * 2 * t * (1 - t) + tete[k] * t * t);
    G.push([p[0] - l, p[1]]); D.push([p[0] + l, p[1]]);
  }
  for (let i = 0; i < 14; ++i) forme([G[i], D[i], D[i + 1], G[i + 1]]);
  [-12, 14, 40, 66, 98, 122, 148, 172, 196].forEach((angle, k) => {
    const a = angle * Math.PI / 180, long = taille * (0.86 + 0.14 * Math.sin(k * 2.3)), en = t => [tete[0] + Math.cos(a) * t * long, tete[1] + (-Math.sin(a) * t * 0.80 + 0.62 * t * t) * long];
    // Palme : une nervure, et des folioles qui pendent en dents de peigne
    for (let i = 0; i < 15; ++i) {
      const t = i / 15, l = long * 0.20 * Math.sin(Math.PI * Math.min(1, 0.12 + t * 0.92)), p = en(t), q = en((i + 0.86) / 15), e = en(t + 0.13), n = Math.hypot(q[1] - p[1], q[0] - p[0]);
      for (const c of [-1, 1]) forme([p, q, [e[0] + (q[1] - p[1]) / n * l * c, e[1] + (p[0] - q[0]) / n * l * c + l * 0.55]]);
    }
  });
  for (let k = 0; k < 4; ++k) { const x = tete[0] + (k - 1.5) * 0.055 * taille, y = tete[1] + (0.05 + 0.02 * (k % 2)) * taille, r = taille * 0.042; o.moveTo(x + r, y); o.arc(x, y, r, 0, TOUR); }
  return o;
}

export class Affiche {
  constructor(toile) { this.toile = toile; this.g = toile.getContext('2d', { alpha: false }); this.fond = document.createElement('canvas'); this.montre = 0; this.texte = "L'île sort de la mer"; this.voile = 1; }
  taille(l, h, ratio) {
    const { toile, fond } = this; ratio = Math.min(ratio, 2); this.l = l; this.h = h; this.k = ratio;
    toile.width = fond.width = Math.round(l * ratio); toile.height = fond.height = Math.round(h * BAS * ratio); toile.style.width = l + 'px'; toile.style.height = h * BAS + 'px';
    this.palmes = [cocotier([l / 2 - h * 0.72, h * BAS], [l / 2 - h * 0.60, h * 0.36], h * 0.30), cocotier([l / 2 + h * 0.78, h * BAS], [l / 2 + h * 0.63, h * 0.45], h * 0.25)];
    // Ce qui ne bouge pas : le sable, le soleil, la fumée et le volcan en strates
    const g = fond.getContext('2d', { alpha: false }), cx = l / 2, mer = h * 0.70; g.setTransform(ratio, 0, 0, ratio, 0, 0);
    g.fillStyle = C.sable; g.fillRect(0, 0, l, h * BAS);
    SOLEIL.forEach((c, k) => disque(g, cx, mer - h * 0.13, h * (0.50 - k * 0.075), c));
    for (let k = 0; k < 8; ++k) disque(g, cx + h * (0.012 + 0.030 * k + 0.004 * k * k), mer - h * (0.325 + 0.036 * k), h * (0.020 + 0.0065 * k), C.creme);
    const pic = x => { const d = Math.abs(x - cx) / h, z = 0.47 * Math.exp(-((d / 0.27) ** 1.25)), rebord = 0.335 + 0.006 * Math.sin(x / h * 60); return (z > rebord ? rebord - 0.030 * (1 - (d / 0.092) ** 2) : z) * h; };
    [C.avocat, C.moutarde, C.terra, C.rouille, C.cacao].forEach((c, k) => {
      const bas = x => mer - h * (k ? 0.022 + 0.062 * k + 0.007 * Math.sin(x / h * 34 + k) : 0); g.fillStyle = c; g.beginPath();
      for (let i = 0; i < 300; ++i) { const a = cx + h * 0.85 * (i / 150 - 1), b = cx + h * 0.85 * ((i + 1) / 150 - 1); if (mer - pic(a) >= bas(a) && mer - pic(b) >= bas(b)) continue; g.moveTo(a, bas(a)); g.lineTo(a, mer - pic(a)); g.lineTo(b + 0.4, mer - pic(b)); g.lineTo(b + 0.4, bas(b)); }
      g.fill();
    });
  }
  /** t : l'heure, en secondes ; voile : 1 devant, 0 levée. */
  dessine(t, voile = this.voile) {
    const { g, l, h, k } = this, cx = l / 2, mer = h * 0.70; this.voile = voile;
    this.toile.style.transform = `translateY(${-h * BAS * (1 - voile) ** 2}px)`;
    g.setTransform(1, 0, 0, 1, 0, 0); g.drawImage(this.fond, 0, 0); g.setTransform(k, 0, 0, k, 0, 0);
    [C.turquoise, C.petrole, '#1A5F68', C.mer].forEach((c, n) => {
      g.fillStyle = c; g.beginPath(); g.moveTo(0, h * BAS); for (let i = 0; i <= 120; ++i) { const x = l * i / 120; g.lineTo(x, mer + h * (0.034 * n + (n ? 0.0075 * Math.sin(x / h * 26 + n * 1.7 + t * 0.6) : 0))); } g.lineTo(l, h * BAS); g.fill();
    });
    // Route arc-en-ciel : ce qui est fait, ce qui reste
    const route = h * 0.895, epais = h * 0.040, x = entre(l * 0.14, l * 0.86, this.montre);
    bandes(g, 0, route, l, epais, 0.28); bandes(g, 0, route, x, epais);
    cycliste(g, x, route, h * 0.115, t * 7);
    g.fillStyle = C.cacao; for (const p of this.palmes) g.fill(p);
    ecrit(g, 'MASSIF', cx, 0, 150 * h / 800, C.cacao, 0.5);
    ecrit(g, this.texte, cx, h * 0.945, 23 * h / 800, C.creme, 0.5);
  }
}

/** Le cycliste avance avec le chargement. Unités : mètres, au-dessus de la route. */
function cycliste(g, x, route, m, tour) {
  g.save(); g.translate(x, route); g.scale(m, -m); g.lineJoin = 'round'; g.lineCap = 'butt';
  const trait = (P, e, c) => { g.strokeStyle = c; g.lineWidth = e; g.beginPath(); for (const p of P) g.lineTo(...p); g.stroke(); };
  const vers = (a, b, t) => [entre(a[0], b[0], t), entre(a[1], b[1], t)];
  const jambe = (a, peau, tissu) => {
    const H = [-0.15, 1.00], P = [0.02 + Math.cos(a) * 0.17, 0.32 - Math.sin(a) * 0.17], d = [P[0] - H[0], P[1] - H[1]], l = Math.hypot(...d), k = (0.46 * 0.46 - 0.45 * 0.45 + l * l) / (2 * l), q = Math.sqrt(Math.max(0, 0.46 * 0.46 - k * k)), G = [H[0] + d[0] / l * k - d[1] / l * q, H[1] + d[1] / l * k + d[0] / l * q];
    trait([G, P], 0.095, peau); trait([H, vers(H, G, 0.8)], 0.155, tissu); trait([vers(H, G, 0.78), G], 0.125, peau); trait([[P[0] - 0.07, P[1] - 0.02], [P[0] + 0.15, P[1] - 0.03]], 0.075, C.creme); disque(g, G[0], G[1], 0.060, peau);
  };
  jambe(tour * 0.5 + Math.PI, '#9A5A3E', '#1A100B');
  for (const a of [-0.41, 0.585]) {
    g.strokeStyle = C.cacao; g.lineWidth = 0.045; g.beginPath(); g.arc(a, 0.338, 0.325, 0, 7); g.stroke();
    for (let i = 0; i < 6; ++i) { const b = tour + i * Math.PI / 6, c = 0.30 * Math.cos(b), s = 0.30 * Math.sin(b); trait([[a + c, 0.338 - s], [a - c, 0.338 + s]], 0.009, C.creme); }
  }
  trait([[-0.41, 0.338], [0.02, 0.32], [-0.13, 0.84], [-0.41, 0.338]], 0.030, C.creme); trait([[0.02, 0.32], [0.44, 0.74], [0.42, 0.86], [-0.12, 0.82]], 0.036, C.creme);
  trait([[0.44, 0.74], [0.585, 0.338]], 0.032, C.creme); trait([[0.42, 0.86], [0.42, 0.93], [0.57, 0.94], [0.62, 0.84], [0.54, 0.76]], 0.028, C.creme); trait([[-0.13, 0.84], [-0.16, 0.94]], 0.026, C.creme); trait([[-0.29, 0.955], [-0.02, 0.94]], 0.045, C.cacao);
  // Buste, bras, tête
  trait([[-0.17, 1.03], [0.03, 1.27], [0.27, 1.40]], 0.235, C.orange); trait([[-0.02, 1.33], [0.14, 1.20]], 0.055, C.moutarde); trait([[-0.08, 1.27], [0.09, 1.13]], 0.045, C.creme);
  disque(g, 0.27, 1.39, 0.105, C.orange); disque(g, -0.17, 1.02, 0.12, C.cacao);
  trait([[0.27, 1.38], [0.36, 1.14], [0.58, 0.97]], 0.085, C.terra); trait([[0.27, 1.38], [0.33, 1.22]], 0.11, C.orange);
  trait([[0.32, 1.45], [0.40, 1.54]], 0.10, C.terra); disque(g, 0.43, 1.585, 0.100, C.terra);
  g.fillStyle = C.creme; g.beginPath(); for (let i = 0; i <= 14; ++i) { const a = Math.PI * (-0.02 + 1.06 * i / 14); g.lineTo(0.42 + 0.145 * Math.cos(a), 1.61 + 0.125 * Math.sin(a)); } g.fill();
  jambe(tour * 0.5, C.terra, C.cacao);
  g.restore();
}
