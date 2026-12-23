// La géographie de Massif : route, relief, rivage, lieux. Portage de Source/Massif/MsfIsland.cpp ; les tableaux viennent de l'export, le bruit qui les a faits reste dans Unreal.
// En mètres ; x vers l'est, y vers le sud, z vers le haut.
import { borne, entre, plus, moins, unite } from './outils.js';

export const COTE = 291, MAILLE = 10, DEMI = (COTE - 1) * MAILLE / 2, VOLCAN = [0, -616, 0];
const NA = 1440, TOUR = Math.PI * 2;

export class Ile {
  /** d : { tour, minZ, maxZ, route: [x, y, z…], T, rivage, plage, hauteurs, lieux: [{T, nom}] } */
  constructor(d) {
    this.tour = d.tour; this.minZ = d.minZ; this.maxZ = d.maxZ;
    this.pts = d.route; this.T = d.T; this.n = d.T.length; this.pas = this.tour / this.n;
    this.rivage = d.rivage; this.plageF = d.plage; this.hauteurs = d.hauteurs; this.lieux = d.lieux;
    this.rivageK = new Float64Array(NA);
    for (let i = 0; i < NA; ++i) {
      const e = (d.rivage[(i + 3) % NA] - d.rivage[(i + NA - 3) % NA]) / (6 * TOUR / NA);
      this.rivageK[i] = d.rivage[i] / Math.sqrt(d.rivage[i] * d.rivage[i] + e * e);
    }
    // Distance de chaque maille à la route, et le point de route le plus proche
    this.RD = new Float32Array(COTE * COTE).fill(1e6); this.RI = new Int32Array(COTE * COTE);
    const portee = 21, f = Math.fround;
    for (let q = 0; q < this.n; ++q) {
      const x = this.pts[q * 3], y = this.pts[q * 3 + 1], ci = Math.floor((x + DEMI) / MAILLE + 0.5), cj = Math.floor((y + DEMI) / MAILLE + 0.5);
      for (let j = Math.max(0, cj - portee); j <= Math.min(COTE - 1, cj + portee); ++j)
        for (let i = Math.max(0, ci - portee); i <= Math.min(COTE - 1, ci + portee); ++i) {
          const dx = i * MAILLE - DEMI - x, dy = j * MAILLE - DEMI - y, e = f(Math.sqrt(dx * dx + dy * dy)), k = j * COTE + i;
          if (e < this.RD[k]) { this.RD[k] = e; this.RI[k] = q; }
        }
    }
  }
  boucle(i) { return ((i % this.n) + this.n) % this.n; }
  pt(i) { i = this.boucle(i) * 3; return [this.pts[i], this.pts[i + 1], this.pts[i + 2]]; }

  /** Point de la route à l'abscisse s, par une courbe souple entre les points. */
  a(s) {
    const t = this.tour, u = ((s % t + t) % t) / this.pas, i = Math.floor(u), f = u - i, n = this.n, p = this.pts;
    const A = this.boucle(i - 1) * 3, B = this.boucle(i) * 3, C = this.boucle(i + 1) * 3, D = this.boucle(i + 2) * 3, r = [0, 0, 0];
    for (let k = 0; k < 3; ++k) {
      const a = p[A + k], b = p[B + k], c = p[C + k], d = p[D + k];
      r[k] = (b * 2 + (c - a) * f + (a * 2 - b * 5 + c * 4 - d) * f * f + (b * 3 - a - c * 3 + d) * f * f * f) * 0.5;
    }
    return r;
  }
  dir(s) { return unite(moins(this.a(s + 3), this.a(s - 3))); }
  droite(s) { const d = this.dir(s); return unite([-d[1], d[0], 0]); }
  pente(s) { const d = moins(this.a(s + 8), this.a(s - 8)); return d[2] / Math.max(1, Math.sqrt(d[0] * d[0] + d[1] * d[1])); }
  /** Courbure signée en 1/m, positive si la route tourne à droite. */
  courbe(s) {
    const a = this.dir(s - 6), b = this.dir(s + 6), u = unite([a[0], a[1], 0]), v = unite([b[0], b[1], 0]);
    return (u[0] * v[1] - u[1] * v[0]) / 12;
  }
  /** Le parcours est découpé en 15 tronçons, T de 0 à 15. */
  tA(s) { return this.T[this.boucle(Math.floor(s / this.pas + 0.5))]; }
  sA(t) {
    t = (t + 15) % 15;
    let a = 0, b = this.n; // T croît le long de la route
    while (a < b) { const m = (a + b) >> 1; if (this.T[m] >= t) b = m; else a = m + 1; }
    return a < this.n ? a * this.pas : 0;
  }
  lieu(s) { const t = this.tA(s); let nom = this.lieux[this.lieux.length - 1].nom; for (const l of this.lieux) if (t >= l.T) nom = l.nom; return nom; }

  angle(x, y) { return (Math.floor(Math.atan2(y, x) / TOUR * NA) + NA) % NA; }
  rayon(a) { const u = ((a / TOUR + 2) % 1) * NA, i = Math.floor(u) % NA; return entre(this.rivage[i], this.rivage[(i + 1) % NA], u - Math.floor(u)); }
  /** Distance à la côte : positive à terre, négative en mer. */
  cote(x, y) { return (this.rayon(Math.atan2(y, x)) - Math.sqrt(x * x + y * y)) * this.rivageK[this.angle(x, y)]; }
  /** 0 : côte rocheuse, 1 : plage. */
  plage(x, y) { return this.plageF[this.angle(x, y)]; }
  h(i, j) { return this.hauteurs[borne(j, 0, COTE - 1) * COTE + borne(i, 0, COTE - 1)]; }
  sol(x, y) {
    const u = borne((x + DEMI) / MAILLE, 0, COTE - 1.001), w = borne((y + DEMI) / MAILLE, 0, COTE - 1.001), i = Math.trunc(u), j = Math.trunc(w), f = u - i, g = w - j;
    // Même découpe en triangles que le modèle affiché.
    return f + g < 1 ? this.h(i, j) + (this.h(i + 1, j) - this.h(i, j)) * f + (this.h(i, j + 1) - this.h(i, j)) * g
      : this.h(i + 1, j + 1) + (this.h(i, j + 1) - this.h(i + 1, j + 1)) * (1 - f) + (this.h(i + 1, j) - this.h(i + 1, j + 1)) * (1 - g);
  }
  /** Rend [distance à la route, point de route le plus proche]. */
  distance(x, y) {
    const i = borne(Math.floor((x + DEMI) / MAILLE + 0.5), 0, COTE - 1), j = borne(Math.floor((y + DEMI) / MAILLE + 0.5), 0, COTE - 1), k = j * COTE + i;
    let c = this.RI[k];
    if (this.RD[k] > 190) return [this.RD[k], c];
    let mieux = 1e9, ou = c;
    for (let q = c - 6; q <= c + 6; ++q) {
      const w = this.boucle(q), dx = this.pts[w * 3] - x, dy = this.pts[w * 3 + 1] - y, d = Math.sqrt(dx * dx + dy * dy);
      if (d < mieux) { mieux = d; ou = w; }
    }
    return [mieux, ou];
  }
  /** Sol visible : talus de la route compris. */
  surface(x, y) { const [d, i] = this.distance(x, y); return d < 14 ? this.pts[i * 3 + 2] + talus(d) : this.sol(x, y); }
  /** Un point du décor : abscisse, écart à droite de l'axe, orientation par rapport à la route. Rend { p, lacet }. */
  coin(s, lat, lacet, dz = 0) {
    const p = plus(this.a(s), this.droite(s), lat), d = this.dir(s);
    p[2] = (Math.abs(lat) < 13 ? p[2] + talus(lat) : this.surface(p[0], p[1])) + dz;
    return { p, lacet: Math.atan2(d[1], d[0]) * 180 / Math.PI + lacet };
  }
}
export function talus(l) { l = Math.abs(l); return l < 3.6 ? 0 : l < 5 ? -0.05 * (l - 3.6) / 1.4 : -0.05 - 0.9 * Math.min(l - 5, 9) / 9; }
