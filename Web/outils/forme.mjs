// Range une forme (sommets et triangles) en petits entiers : arrondi, sommets communs réunis, triangles dans l'ordre que la carte graphique préfère.
export const SOMMET = 20; // nombres par sommet dans l'export : place 0-2, normale 3-5, couleur 6-9, UV 10-11, UW 12-13, X 14-16, main 17, UX 18-19

const e8 = x => Math.max(-127, Math.min(127, Math.round(x * 127)));
/** Une direction en deux petits nombres (octaèdre), choisis parmi les voisins pour l'erreur la plus petite. */
export function octa(x, y, z) {
  const s = Math.abs(x) + Math.abs(y) + Math.abs(z) || 1; let u = x / s, v = y / s;
  if (z < 0) { const a = (1 - Math.abs(v)) * (u < 0 ? -1 : 1), b = (1 - Math.abs(u)) * (v < 0 ? -1 : 1); u = a; v = b; }
  const l = Math.hypot(x, y, z) || 1; let mieux = -2, r = [0, 0];
  for (const a of [Math.floor(u * 127), Math.ceil(u * 127)]) for (const b of [Math.floor(v * 127), Math.ceil(v * 127)]) {
    if (Math.abs(a) > 127 || Math.abs(b) > 127) continue;
    let p = a / 127, q = b / 127; const w = 1 - Math.abs(p) - Math.abs(q); if (w < 0) { const c = (1 - Math.abs(q)) * (p < 0 ? -1 : 1), d = (1 - Math.abs(p)) * (q < 0 ? -1 : 1); p = c; q = d; }
    const d = (p * x + q * y + w * z) / (Math.hypot(p, q, w) * l);
    if (d > mieux) { mieux = d; r = [a, b]; }
  }
  return r;
}
const srgb = c => { c = Math.max(0, Math.min(1, c)); return Math.round(255 * (c <= 0.0031308 ? c * 12.92 : 1.055 * Math.pow(c, 1 / 2.4) - 0.055)); };
const u8 = x => Math.max(0, Math.min(255, Math.round(x)));

/** Ce que chaque sorte de sommet garde. Chaque champ : type, nombre de valeurs, et comment les calculer depuis v (20 nombres). */
export const SORTES = {
  // Objets et parties pleines des plantes. d : vent (1/8 cm), lumière (centièmes), genre de matière, 0
  plein: pas => ({
    p: [Int16Array, 3, v => [v[0] / pas, v[1] / pas, v[2] / pas].map(Math.round)], n: [Int8Array, 2, v => octa(v[3], v[4], v[5])],
    c: [Uint8Array, 4, v => [srgb(v[6]), srgb(v[7]), srgb(v[8]), u8(v[9] * 255)]], d: [Uint8Array, 4, v => [u8(v[10] * 8), u8(v[11] * 100), u8(v[12]), 0]] }),
  // Feuilles découpées. u : place dans la planche (1/8192) ; d : vent (1/8 cm), transparence (centièmes) ; x : sens de la feuille ; h : sa main
  feuille: pas => ({
    p: [Int16Array, 3, v => [v[0] / pas, v[1] / pas, v[2] / pas].map(Math.round)], n: [Int8Array, 2, v => octa(v[3], v[4], v[5])],
    c: [Uint8Array, 4, v => [srgb(v[6]), srgb(v[7]), srgb(v[8]), u8(v[9] * 255)]], u: [Uint16Array, 2, v => [v[12] * 8192, v[13] * 8192].map(Math.round)],
    d: [Uint8Array, 4, v => [u8(v[10] * 8), u8(v[11] * 100), v[17] < 0 ? 0 : 1, 0]], x: [Int8Array, 2, v => octa(v[14], v[15], v[16])] }),
  // Corps. u : place sur la peau ou le tissu (1/512 de carreau) ; g : genre ; m : chemin vers la pose suivante (mm)
  corps: pas => ({
    p: [Int16Array, 3, v => [v[0] / pas, v[1] / pas, v[2] / pas].map(Math.round)], n: [Int8Array, 2, v => octa(v[3], v[4], v[5])],
    c: [Uint8Array, 4, v => [srgb(v[6]), srgb(v[7]), srgb(v[8]), u8(v[9] * 255)]], u: [Int16Array, 2, v => [v[10] * 512, v[11] * 512].map(Math.round)],
    g: [Uint8Array, 1, v => [u8(v[12])]], m: [Int16Array, 3, v => [v[13] * 10, v[18] * 10, v[19] * 10].map(Math.round)] }),
};

/** v : sommets de l'export ; t : triangles. Rend { n, champs: {nom: tableau}, t }. */
export function range(v, t, sorte) {
  const noms = Object.keys(sorte), vus = new Map(), ou = new Int32Array(v.length / SOMMET).fill(-1), sorties = noms.map(() => []);
  let n = 0;
  const T = [];
  for (let k = 0; k + 2 < t.length; k += 3) {
    const q = [0, 0, 0];
    for (let j = 0; j < 3; ++j) {
      const i = t[k + j];
      if (ou[i] < 0) {
        const s = v.subarray(i * SOMMET, (i + 1) * SOMMET), L = noms.map(x => sorte[x][2](s)), cle = L.join();
        let a = vus.get(cle);
        if (a === undefined) { a = n++; vus.set(cle, a); L.forEach((l, x) => sorties[x].push(...l)); }
        ou[i] = a;
      }
      q[j] = ou[i];
    }
    if (q[0] !== q[1] && q[1] !== q[2] && q[2] !== q[0]) T.push(...q);
  }
  const ordre = cache(Uint32Array.from(T), n), neuf = new Int32Array(n).fill(-1);
  let m = 0;
  for (const i of ordre) if (neuf[i] < 0) neuf[i] = m++;
  const champs = {};
  noms.forEach((x, k) => {
    const [Type, c] = sorte[x], a = new Type(m * c), s = sorties[k];
    for (let i = 0; i < n; ++i) if (neuf[i] >= 0) for (let j = 0; j < c; ++j) { const w = s[i * c + j]; a[neuf[i] * c + j] = w; if (a[neuf[i] * c + j] !== w) throw Error(`débordement de ${x} : ${w}`); }
    champs[x] = a;
  });
  return { n: m, champs, t: ordre.map(i => neuf[i]) };
}

/** Ordre des triangles : on repart toujours d'un sommet récent, pour que la carte recalcule le moins de sommets (méthode « tipsify »). */
function cache(t, n, taille = 20) {
  const nt = t.length / 3, deg = new Int32Array(n + 1);
  for (const i of t) deg[i + 1]++;
  for (let i = 0; i < n; ++i) deg[i + 1] += deg[i];
  const lien = new Int32Array(t.length), rempli = deg.slice(), vifs = new Int32Array(n), heure = new Int32Array(n), fait = new Uint8Array(nt), pile = [], sortie = new Uint32Array(t.length);
  for (let k = 0; k < t.length; ++k) { lien[rempli[t[k]]++] = (k / 3) | 0; vifs[t[k]]++; }
  let h = taille + 1, o = 0, curseur = 0, f = nt ? t[0] : -1;
  while (f >= 0) {
    const anneau = [];
    for (let e = deg[f]; e < deg[f + 1]; ++e) {
      const T = lien[e]; if (fait[T]) continue;
      fait[T] = 1;
      for (let j = 0; j < 3; ++j) { const i = t[T * 3 + j]; sortie[o++] = i; pile.push(i); anneau.push(i); vifs[i]--; if (h - heure[i] > taille) heure[i] = h++; }
    }
    let mieux = -1, note = -1;
    for (const i of anneau) if (vifs[i] > 0) { let p = 0; if (h - heure[i] + 2 * vifs[i] <= taille) p = h - heure[i]; if (p > note) { note = p; mieux = i; } }
    if (mieux < 0) {
      while (pile.length) { const i = pile.pop(); if (vifs[i] > 0) { mieux = i; break; } }
      if (mieux < 0) { while (curseur < n && vifs[curseur] <= 0) ++curseur; mieux = curseur < n ? curseur : -1; }
    }
    f = mieux;
  }
  return sortie;
}

/** Plusieurs formes de la même sorte, mises bout à bout dans un paquet. */
export class Banque {
  constructor(sorte) { this.sorte = sorte; this.formes = []; this.morceaux = Object.fromEntries(Object.keys(sorte).map(k => [k, []])); this.codes = []; this.n = 0; this.i = 0; this.garde = new Map(); }
  /** Rend le numéro de la forme ; -1 si elle est vide. */
  ajoute(v, t) {
    if (!t.length) return -1;
    const f = range(v, t, this.sorte);
    if (!f.t.length) return -1;
    const codes = new Uint16Array(f.t.length); let neuf = 0;
    f.t.forEach((i, k) => { const c = neuf - i; if (c > 65535) throw Error('forme trop grande'); codes[k] = c; if (!c) ++neuf; });
    for (const k in f.champs) this.morceaux[k].push(f.champs[k]);
    this.codes.push(codes);
    let r2 = 0; const p = f.champs.p, bas = [1e9, 1e9, 1e9], haut = [-1e9, -1e9, -1e9];
    for (let i = 0; i < p.length; ++i) { bas[i % 3] = Math.min(bas[i % 3], p[i]); haut[i % 3] = Math.max(haut[i % 3], p[i]); }
    const m = bas.map((a, k) => (a + haut[k]) / 2);
    for (let i = 0; i < p.length; i += 3) r2 = Math.max(r2, (p[i] - m[0]) ** 2 + (p[i + 1] - m[1]) ** 2 + (p[i + 2] - m[2]) ** 2);
    this.formes.push({ v: this.n, i: this.i, n: f.t.length, b: [...m, Math.ceil(Math.sqrt(r2))] }); // b : sphère qui la contient, en pas
    this.n += f.n; this.i += f.t.length;
    return this.formes.length - 1;
  }
  /** Range la banque dans un paquet, ses tableaux précédés de nom. */
  dans(paquet, nom) {
    for (const k in this.sorte) paquet.ajoute(nom + k, colle(this.sorte[k][0], this.morceaux[k]), this.sorte[k][1]);
    paquet.ajoute(nom + 't', colle(Uint16Array, this.codes), 1, 'plans');
    paquet.meta[nom + 'formes'] = this.formes.map(f => [f.v, f.i, f.n, ...f.b.map(Math.round)]);
  }
}
export function colle(Type, L) { const r = new Type(L.reduce((s, a) => s + a.length, 0)); let o = 0; for (const a of L) { r.set(a, o); o += a.length; } return r; }
