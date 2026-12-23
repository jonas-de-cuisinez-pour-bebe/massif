// L'île et ses habitants : ce que l'export d'Unreal contient, remis en forme pour la carte graphique, et le choix de ce qui se dessine à chaque image.
import { BufferAttribute, BufferGeometry, Mesh, Sphere, Vector3 } from '../vendor/three.module.min.js';
import { Ile, talus } from './ile.js';
import { triangles } from './paquet.js';
import { Lot, Exemplaires, placeEtNormale } from './rendu/lot.js';
import { Matieres } from './rendu/matieres.js';
import { image, ombreDuRelief } from './rendu/rendu.js';
import { U } from './rendu/commun.js';
import { borne, entre, lisse, reste, versBut, plus, quat, quatFois, tourne, cap, DEG, TOUR } from './outils.js';
import { avance, allureVirage, cadencePour } from './physique.js';
import { RAYON_ROUE } from './cycliste.js';

const W = 291, ROUES = [[-0.41, 0, 0.338], [0.585, 0, 0.338]]; // moyeux arrière et avant, en mètres depuis le sol sous le pédalier
const a4 = (v, k, type = false) => new BufferAttribute(v, k, type);

/** Un grand morceau de terrain ou de mer, découpé en dalles : on ne dessine que celles qu'on voit. */
class Dalles {
  constructor(geometrie, matiere, dalles, ordre) {
    this.dalles = dalles; geometrie.boundingSphere = new Sphere(new Vector3(), 1e6);
    const m = this.maillage = new Mesh(geometrie, matiere), n = dalles.length;
    m.isBatchedMesh = true; m.frustumCulled = false; m.matrixAutoUpdate = m.matrixWorldAutoUpdate = false; m.renderOrder = ordre;
    m._multiDrawStarts = new Int32Array(n); m._multiDrawCounts = new Int32Array(n); m._multiDrawInstances = null; m._multiDrawCount = 0; m._matricesTexture = m._indirectTexture = m._colorsTexture = null; m.colorTexture = null;
  }
  choisit(oeil) {
    const m = this.maillage; let n = 0;
    for (const d of this.dalles) if (oeil.voit(d.x, d.y, d.z, d.r)) { m._multiDrawStarts[n] = d.i * 4; m._multiDrawCounts[n++] = d.n; }
    m._multiDrawCount = n; m.visible = n > 0;
  }
}
const boite = () => { const b = [1e9, 1e9, 1e9, -1e9, -1e9, -1e9]; return { b, met(x, y, z) { b[0] = Math.min(b[0], x); b[1] = Math.min(b[1], y); b[2] = Math.min(b[2], z); b[3] = Math.max(b[3], x); b[4] = Math.max(b[4], y); b[5] = Math.max(b[5], z); }, boule: () => ({ x: (b[0] + b[3]) / 2, y: (b[1] + b[4]) / 2, z: (b[2] + b[5]) / 2, r: Math.hypot(b[3] - b[0], b[4] - b[1], b[5] - b[2]) / 2 }) }; };

function solEtRoute(d) {
  const { meta: m, t } = d, nr = t.rubanP.length / 3, n = W * W + nr, P = new Float32Array(n * 3), N = new Float32Array(n * 3), C = new Uint8Array(n * 4), V = new Float32Array(n * 2), K = new Int8Array(n * 2), I = [], dalles = [];
  const H = (i, j) => t.hauteurs[borne(j, 0, W - 1) * W + borne(i, 0, W - 1)] / 1000;
  for (let j = 0; j < W; ++j) for (let i = 0; i < W; ++i) {
    const a = j * W + i, x = H(i - 1, j) - H(i + 1, j), y = H(i, j - 1) - H(i, j + 1), l = Math.hypot(x, y, 20);
    P.set([i * 10 - 1450, j * 10 - 1450, H(i, j)], a * 3); N.set([x / l, y / l, 20 / l], a * 3); V[a * 2] = 100;
  }
  C.set(t.solC);
  for (let J = 0; J < 290; J += 29) for (let L = 0; L < 290; L += 29) { // carrés de 290 m
    const b = boite(), i = I.length;
    for (let y = J; y < J + 29; ++y) for (let x = L; x < L + 29; ++x) {
      const a = y * W + x; if (Math.max(H(x, y), H(x + 1, y), H(x, y + 1), H(x + 1, y + 1)) < -13) continue; // au fond de l'eau
      I.push(a, a + W, a + 1, a + 1, a + W, a + W + 1);
      for (const q of [a, a + 1, a + W, a + W + 1]) b.met(P[q * 3], P[q * 3 + 1], P[q * 3 + 2]);
    }
    if (I.length > i) dalles.push({ i, n: I.length - i, ...b.boule() });
  }
  let a = W * W, r = 0, rang = 0;
  for (const c of m.troncons) {
    const b = boite(), i = I.length;
    for (let k = 0; k < c; ++k) for (let l = 0; l < 13; ++l, ++a, ++r) {
      P.set([t.rubanP[r * 3] / 1000, t.rubanP[r * 3 + 1] / 1000, t.rubanP[r * 3 + 2] / 1000], a * 3); b.met(P[a * 3], P[a * 3 + 1], P[a * 3 + 2]);
      N.set([t.rubanN[r * 3] / 32767, t.rubanN[r * 3 + 1] / 32767, t.rubanN[r * 3 + 2] / 32767], a * 3); C.set(t.rubanC.subarray(r * 4, r * 4 + 4), a * 4); K.set(t.rubanK.subarray(r * 2, r * 2 + 2), a * 2);
      V[a * 2] = m.lateraux[l]; V[a * 2 + 1] = (rang + k) * m.pasRoute;
      if (k < c - 1 && l < 12) I.push(a, a + 1, a + 13, a + 1, a + 14, a + 13);
    }
    rang += c - 1; dalles.push({ i, n: I.length - i, ...b.boule() });
  }
  const g = new BufferGeometry();
  g.setAttribute('position', a4(P, 3)); g.setAttribute('normal', a4(N, 3)); g.setAttribute('couleur', a4(C, 4, true)); g.setAttribute('uv', a4(V, 2)); g.setAttribute('bord', a4(K, 2, true)); g.setIndex(a4(Uint32Array.from(I), 1));
  return [g, dalles];
}
function mer(d) {
  const { meta: { mer: [parts, angles, ecarts] }, t } = d, n = t.merP.length / 2, P = new Float32Array(n * 2), V = new Float32Array(n * 2), I = [], dalles = [];
  for (let k = 0; k < n; ++k) { P[k * 2] = t.merP[k * 2] / 100; P[k * 2 + 1] = t.merP[k * 2 + 1] / 100; V[k * 2] = t.merU[k * 2] / 100; V[k * 2 + 1] = t.merU[k * 2 + 1] / 255; }
  for (let q = 0; q < parts; ++q) for (let e = 0; e < 4; ++e) { // chaque part en quatre bandes, du rivage au large
    const b = boite(), i = I.length;
    for (let a = 0; a < angles - 1; ++a) for (let k = e * 8; k < e * 8 + 8; ++k) { const o = q * angles * ecarts + a * ecarts + k; I.push(o, o + ecarts, o + 1, o + 1, o + ecarts, o + ecarts + 1); for (const j of [o, o + 1, o + ecarts, o + ecarts + 1]) b.met(P[j * 2], P[j * 2 + 1], 0); }
    dalles.push({ i, n: I.length - i, ...b.boule() });
  }
  const g = new BufferGeometry(); g.setAttribute('position', a4(P, 2)); g.setAttribute('uv', a4(V, 2)); g.setIndex(a4(Uint32Array.from(I), 1));
  return [g, dalles];
}

/** Les tableaux d'une banque de formes, prêts pour un lot. sorte : 'plein', 'feuille' ou 'corps'. */
function banque(t, meta, nom, sorte) {
  const formes = meta[nom + 'formes'], x = k => t[nom + k], n = x('p').length / 3, attributs = { position: placeEtNormale(x('p'), x('n')), couleur: a4(x('c'), 4, true) };
  if (sorte !== 'corps') attributs.divers = a4(x('d'), 4);
  if (sorte === 'feuille') { attributs.uv = a4(x('u'), 2); const s = new Int8Array(n * 4), u = x('x'); for (let i = 0; i < n; ++i) { s[i * 4] = u[i * 2]; s[i * 4 + 1] = u[i * 2 + 1]; } attributs.sens = a4(s, 4); }
  if (sorte === 'corps') { attributs.uv = a4(x('u'), 2); const c = new Int16Array(n * 4), m = x('m'), g = x('g'); for (let i = 0; i < n; ++i) { c[i * 4] = m[i * 3]; c[i * 4 + 1] = m[i * 3 + 1]; c[i * 4 + 2] = m[i * 3 + 2]; c[i * 4 + 3] = g[i]; } attributs.chemin = a4(c, 4); }
  return { attributs, index: triangles(x('t'), formes.map(([v, i, k]) => ({ v, i, n: k }))), formes };
}

// ---------------------------------------------------------------- Plantes
const CARRE = 64;
class Plantes {
  constructor({ meta, t }, m) {
    const n = t.exR.length / 2, E = new Exemplaires(n); this.x = new Float32Array(n); this.y = new Float32Array(n); this.z = new Float32Array(n); this.s = new Float32Array(n);
    for (let i = 0; i < n; ++i) {
      const p = [t.exP[i * 3] / 100, t.exP[i * 3 + 1] / 100, t.exP[i * 3 + 2] / 100], a = t.exR[i * 2] / 256 * Math.PI, s = t.exR[i * 2 + 1] / 100;
      this.x[i] = p[0]; this.y[i] = p[1]; this.z[i] = p[2]; this.s[i] = s; E.pose(i, p, [0, 0, Math.sin(a), Math.cos(a)], s);
    }
    this.plein = new Lot({ nom: 'plantes', ...banque(t, meta, 'plein_', 'plein'), pas: 0.001, exemplaires: E, ...m.vegetal(), capacite: 40000 });
    this.feuille = new Lot({ nom: 'feuilles', ...banque(t, meta, 'feuille_', 'feuille'), pas: 0.001, exemplaires: E, ...m.feuilles(), capacite: 40000 });
    let de = 0;
    this.sortes = meta.plantes.map(q => {
      const F = [[this.plein, q.proche[0]], [this.feuille, q.proche[1]]].filter(f => f[1] >= 0).map(([l, k]) => l.formes[k].slice(3).map(v => v * 0.001)); // centre et rayon, en mètres
      const b = boite(); for (const [x, y, z, r] of F) { b.met(x - r, y - r, z - r); b.met(x + r, y + r, z + r); }
      const c = b.boule(), rayon = Math.max(...F.map(([x, y, z, r]) => Math.hypot(x - c.x, y - c.y, z - c.z) + r)), large = Math.hypot(c.x, c.y) + rayon; // l'exemplaire tourne : on élargit la boule
      const cellules = []; let cle = null, k = null;
      for (let i = de; i < de + q.n; ++i) {
        const u = Math.floor(this.x[i] / CARRE) * 1000 + Math.floor(this.y[i] / CARRE);
        if (u !== cle) { cle = u; k = { de: i, a: i, b: boite() }; cellules.push(k); }
        k.a = i + 1; const s = this.s[i], z = this.z[i] + c.z * s, g = large * s; k.b.met(this.x[i] - g, this.y[i] - g, z - g); k.b.met(this.x[i] + g, this.y[i] + g, z + g);
      }
      de += q.n;
      return { ...q, z: c.z, rayon, large, cellules: cellules.map(({ de, a, b }) => ({ de, a, ...b.boule() })) };
    });
    this.pres = new Int32Array(8192); this.loins = new Int32Array(16384); this.fondu = new Float32Array(16384); this.fonduP = new Float32Array(8192);
  }
  /** vue : 0 l'image, 1 à 3 les cartes d'ombre ; qui : l'œil ou la carte, qui sait dire ce qu'elle voit. */
  choisit(vue, qui, oeil, detail) {
    const [ex, ey, ez] = oeil.p, { x, y, z, s, pres, loins, fondu, fonduP } = this, image = vue === 0;
    for (const q of this.sortes) {
      if (!image && !q.ombre) continue;
      const loin = image ? q.loin : Math.min(q.loin, 260), loin2 = loin * loin, bord = loin * 0.88, e = q.lointain && q.ecran > 0 ? oeil.grand * q.rayon / q.ecran * detail : 1e9; let np = 0, nl = 0;
      for (const c of q.cellules) {
        const dx = c.x - ex, dy = c.y - ey, dz = c.z - ez, d = Math.sqrt(dx * dx + dy * dy + dz * dz);
        if (d - c.r > loin || !qui.voit(c.x, c.y, c.z, c.r)) continue;
        for (let i = c.de; i < c.a; ++i) {
          const a = x[i] - ex, b = y[i] - ey, h = z[i] + q.z * s[i], g = h - ez, d2 = a * a + b * b + g * g;
          if (d2 > loin2 || !qui.voit(x[i], y[i], h, q.large * s[i])) continue;
          const D = Math.sqrt(d2), f = D < bord ? 1 : (loin - D) / (loin - bord);
          if (D < e * s[i]) { if (np < 8192) { pres[np] = i; fonduP[np++] = f; } } else if (nl < 16384) { loins[nl] = i; fondu[nl++] = f; }
        }
      }
      if (np) this.tire(vue, q.proche, pres, fonduP, np);
      if (nl) this.tire(vue, q.lointain, loins, fondu, nl);
    }
  }
  tire(vue, [p, f], L, F, n) {
    for (const [lot, k] of [[this.plein, p], [this.feuille, f]]) if (k >= 0) { lot.tir(vue, k); for (let i = 0; i < n; ++i) lot.ajoute(L[i], F[i]); lot.ferme(); }
  }
}

// ---------------------------------------------------------------- Corps
/** Une troupe : des corps qui partagent leurs silhouettes (habitants, ou un seul cycliste). */
export class Troupe {
  constructor(nom, { meta, t }, m, nombre) {
    this.poses = meta.poses; this.ecran = meta.ecran; this.n = nombre;
    this.ex = new Exemplaires(nombre); this.lot = new Lot({ nom, ...banque(t, meta, '', 'corps'), pas: 0.0001, exemplaires: this.ex, ...m, capacite: Math.max(1024, nombre * 4) });
    this.p = Array.from({ length: nombre }, () => [0, 0, 0]); this.q = Array.from({ length: nombre }, () => [0, 0, 0, 1]); this.t = new Float32Array(nombre).fill(1);
    this.pose = new Int32Array(nombre).fill(-1); this.part = new Float32Array(nombre); this.file = new Int32Array(nombre); this.tete = new Int32Array(this.lot.formes.length);
    this.boules = this.lot.formes.map(f => f.slice(3).map(v => v * 0.0001));
  }
  met(i, p, q) { this.p[i] = p; this.q[i] = q; this.ex.pose(i, p, q, this.t[i]); this.ex.change(); }
  choisit(vue, qui, oeil, loin, detail) {
    const { tete, file } = this, [ex, ey, ez] = oeil.p; tete.fill(-1);
    for (let i = 0; i < this.n; ++i) {
      if (this.pose[i] < 0) continue;
      const p = this.p[i], [proche, l] = this.poses[this.pose[i]], b = this.boules[proche], z = p[2] + b[2], r = b[3] + Math.hypot(b[0], b[1]), d = Math.hypot(p[0] - ex, p[1] - ey, z - ez);
      if (d > loin || !qui.voit(p[0], p[1], z, r)) continue;
      const f = d < oeil.grand * b[3] / this.ecran * detail || l < 0 ? proche : l; file[i] = tete[f]; tete[f] = i;
    }
    for (let f = 0; f < tete.length; ++f) { if (tete[f] < 0) continue; this.lot.tir(vue, f); for (let i = tete[f]; i >= 0; i = file[i]) this.lot.ajoute(i, this.part[i]); this.lot.ferme(); }
  }
}
/** Un geste d'habitant : quelle silhouette à l'instant T, et où en est-elle du chemin vers la suivante. */
function geste(g, T) {
  if (g.souffle || g.nombre === 1 && !g.notes.length) return [0, 0.5 + 0.32 * Math.sin(1.15 * T) + 0.18 * Math.sin(0.47 * T + 1)];
  const u = ((T % g.duree) + g.duree) % g.duree; let k = 0;
  while (k + 1 < g.notes.length && g.notes[k + 1][0] <= u) ++k;
  const [a, id, retour, long] = g.notes[k], fin = k + 1 < g.notes.length ? g.notes[k + 1][0] : g.duree, p = long > 0 ? borne((u - fin + long) / long, 0, 1) : 0;
  return [id, retour ? 1 - p : p];
}

// ---------------------------------------------------------------- Le monde
export class Monde {
  constructor(d) { this.ile = new Ile({ tour: d.ile.meta.tour, minZ: d.ile.meta.minZ, maxZ: d.ile.meta.maxZ, lieux: d.ile.meta.lieux, route: d.ile.t.route, T: d.ile.t.T, rivage: d.ile.t.rivage, plage: d.ile.t.plage, hauteurs: Float64Array.from(d.ile.t.hauteurs, h => h / 1000) }); this.d = d; this.T = 0; this.cyclistes = {}; }
  /** Fabrique tout, étape par étape : pas(nom de l'étape) rend la main à l'affiche entre deux. */
  async fabrique(rendu, pas) {
    const d = this.d, aniso = Math.min(8, rendu.r.capabilities.getMaxAnisotropy()); this.rendu = rendu;
    await pas(0);
    const I = Object.fromEntries(await Promise.all(Object.entries(d.images).map(async ([n, b]) => [n, await image(b, n, aniso)])));
    const m = this.m = new Matieres(I);
    U.relief.value = ombreDuRelief(this.ile);
    await pas(0);
    const [gs, ds] = solEtRoute(d.ile), [gm, dm] = mer(d.ile);
    this.sol = new Dalles(gs, m.sol(), ds, 3); this.mer = new Dalles(gm, m.mer(), dm, 4);
    const ciel = this.ciel = new Mesh(rendu.ecran.geometry, m.ciel()); ciel.frustumCulled = false; ciel.matrixAutoUpdate = ciel.matrixWorldAutoUpdate = false; ciel.renderOrder = 6;
    rendu.scene.add(this.sol.maillage, this.mer.maillage, ciel);
    for (const t of Object.values(I)) rendu.r.initTexture(t);
    rendu.capteCiel(m.ciel(true));
    await pas(1);
    this.objets(d.objets, m);
    await pas(2);
    this.plantes = new Plantes(d.plantes, m); this.pose([[this.plantes.plein, 2], [this.plantes.feuille, 5]]);
    await pas(3);
    const H = d.habitants, mc = this.mc = m.objets(true); this.gestes = H.meta.gestes; this.gens = H.meta.gens.map(g => ({ ...g, phase: g.vie[0], v: g.vie[1], S: g.vie[2], S0: g.vie[3], S1: g.vie[4], lat: g.vie[5], role: g.vie[6] }));
    const croises = d.objets.meta.cyclistesCroises, T = this.habitants = new Troupe('habitants', H, mc, this.gens.length + croises.length); this.pose([[T.lot, 1]]);
    this.gens.forEach((g, i) => { T.t[i] = g.t; T.met(i, g.p, g.q); const [k, part] = geste(this.gestes[g.g], g.phase); T.pose[i] = this.gestes[g.g].premier + k; T.part[i] = part; });
    this.croises = croises.map(([S, V, watts, tour, lat, g], k) => ({ S, V, watts, tour, lat, g: this.gestes[g], roues: 0, penche: 0, i: this.gens.length + k }));
    for (const n of ['lui', 'elle']) if (d[n]) this.cycliste(n, d[n]);
    this.d = null; // les fichiers ne servent plus
    this.vit(0, true);
  }
  /** Ajoute des lots à la scène et aux cartes d'ombre. */
  pose(L) { for (const [l, ordre] of L) l.maillages.forEach((m, v) => { m.renderOrder = ordre; (v ? this.rendu.ombres[v - 1].scene : this.rendu.scene).add(m); }); }
  cycliste(nom, d) { const T = this.cyclistes[nom] = new Troupe(nom, d, this.mc, 1); this.pose([[T.lot, 0]]); }

  objets({ meta, t }, m) {
    const n = meta.places.length, X = this.exO = new Exemplaires(n + 16), mo = m.objets(); this.places = meta.places; this.modeles = meta.modeles; this.velo0 = n; // les vélos des cyclistes suivent les objets
    const b = banque(t, meta, '', 'plein'), g = banque(t, meta, 'gros_', 'plein'), v = banque(t, meta, 'velo_', 'plein');
    this.lotO = new Lot({ nom: 'objets', ...b, pas: 0.001, exemplaires: X, ...mo, capacite: 2048 });
    this.lotV = new Lot({ nom: 'velos', ...v, pas: 0.0001, exemplaires: X, ...mo, capacite: 512 });
    const gros = { ...g, pas: 0.01, exemplaires: X, capacite: 512, vues: 1 };
    this.lotL = new Lot({ nom: 'lave', ...gros, matiere: m.lave() }); this.lotF = new Lot({ nom: 'fumee', ...gros, matiere: m.fumee() });
    this.pose([[this.lotO, 1], [this.lotV, 0], [this.lotL, 3], [this.lotF, 7]]);
    this.velos = meta.velos; this.roue = meta.roue; this.fixes = new Map(); this.pieces = [[], []]; this.op = []; this.or = new Float32Array(n + 16);
    const bouge = new Set([...meta.bateaux, ...meta.oiseaux, ...meta.fumee].map(b => b[0])); bouge.add(meta.ballon);
    this.places.forEach((p, i) => {
      const [k, x, y, z, a, b2, c, d, s, , , sur] = p, M = this.modeles[k]; this.op[i] = [x, y, z]; X.pose(i, [x, y, z], [a, b2, c, d], s);
      if (sur >= 0) this.pieces[sur].push({ i, o: [x, y, z], roue: Math.hypot(x, y, z) > 0.1 }); // vélo d'un cycliste croisé
      const f = (M.m === 'objet' ? this.lotO : this.lotL).formes[M.f], pas = M.m === 'objet' ? 0.001 : 0.01; this.or[i] = (Math.hypot(f[3], f[4], f[5]) + f[6]) * pas * s;
      if (!this.fixes.has(k)) this.fixes.set(k, []); this.fixes.get(k).push(i);
    });
    const M = L => L.map(([i, x, y, z, lacet, phase, vitesse]) => ({ i, p: [x / 100, y / 100, z / 100], lacet, phase, vitesse }));
    this.bateaux = M(meta.bateaux); this.oiseaux = M(meta.oiseaux); this.fumees = M(meta.fumee); this.ballon = meta.ballon; this.echange = meta.echange;
    const c = meta.terrain; this.terrain = { p: [c[0] / 100, c[1] / 100, c[2] / 100], q: c.slice(3, 7) };
  }
  bouge(i, p, q, s = 1) { this.op[i] = p; this.exO.pose(i, p, q, s); }

  /** Le vélo du joueur et ses deux roues. */
  velo(modele, p, q, angle) {
    const i = this.velo0, r = quatFois(q, [0, Math.sin(angle / 2), 0, Math.cos(angle / 2)]);
    this.bouge(i, p, q); ROUES.forEach((m, j) => this.bouge(i + 1 + j, plus(p, tourne(q, m)), r)); this.monte = { i, modele };
  }

  /** Le temps passe : fumée, bateaux, oiseaux, habitants, cyclistes croisés. oeil : [x, y, z] ; fige : rien n'avance, on remet seulement en place. */
  vit(dt, fige = false, oeil = this.rendu.oeil.p) {
    const I = this.ile, T = this.T += fige ? 0 : dt, H = this.habitants; U.T.value = T;
    for (const f of this.fumees) { const a = reste(f.phase + T * 0.006), k = (0.4 + 1.7 * a) * Math.min(1, a * 9); this.bouge(f.i, plus(f.p, [520 * a * a, 200 * a * a, 340 * a]), quat(0, f.lacet + T * 3, 0), Math.max(1e-3, k * Math.min(1, (1 - a) * 3.5))); this.or[f.i] = 40 * k; }
    for (const b of this.bateaux) {
      const a = T * b.vitesse / 9000 + b.phase, u = Math.sin(a), l = b.lacet / DEG;
      this.bouge(b.i, plus(b.p, [Math.cos(l) * u * 90, Math.sin(l) * u * 90, 0.12 * Math.sin(T * 1.1 + b.phase)]), quat(2.2 * Math.sin(T * 0.9 + b.phase), b.lacet + (Math.cos(a) > 0 ? 0 : 180), 7 + 3 * Math.sin(T * 0.7 + b.phase)));
    }
    for (const b of this.oiseaux) { const a = T * 0.22 * b.vitesse + b.phase, r = 19 + 9 * Math.sin(b.phase * 3); this.bouge(b.i, plus(b.p, [Math.cos(a) * r, Math.sin(a) * r * 1.5, 2.6 * Math.sin(a * 1.7 + b.phase)]), quat(0, Math.atan2(Math.cos(a) * 1.5, -Math.sin(a)) * DEG, -24)); }
    this.gens.forEach((g, i) => {
      if (g.v && !fige) { g.S += g.v * dt; if (g.S1 > g.S0 && (g.v > 0 && g.S > g.S1 || g.v < 0 && g.S < g.S0)) g.v = -g.v; const c = I.coin(g.S, g.lat, g.v > 0 ? 0 : 180); H.met(i, c.p, quat(0, c.lacet, 0)); }
      const t = T + g.phase;
      if (g.role >= 0) { // volley : l'attaquant recule pour la réception puis monte au filet
        const u = t % this.echange; let p;
        if (g.role % 2 === 0) { const k = lisse(0.35, 1.62, u) * (1 - lisse(2.5, 4.7, u)); p = [entre(-5.6, -1.75, k), entre(-1.2, -0.5, k), 0]; }
        else { const k = u < 0.7 ? 0.6 * (1 - lisse(0, 0.7, u)) : lisse(2.5, 3.9, u) * (1 - 0.4 * lisse(4.9, 5.2, u)); p = [entre(-1.7, -0.62, k), entre(1.35, 0.4, k), 0]; }
        let q = [0, 0, 0, 1]; if (g.role >= 2) { p = [-p[0], -p[1], 0]; q = [0, 0, 1, 0]; }
        H.met(i, plus(this.terrain.p, tourne(this.terrain.q, p)), quatFois(this.terrain.q, q));
      }
      const p = H.p[i], d = Math.hypot(p[0] - oeil[0], p[1] - oeil[1], p[2] - oeil[2]);
      if (d > 240) return;
      const G = this.gestes[g.g], [k, part] = geste(G, t); H.pose[i] = G.premier + k; if (d < 120) H.part[i] = part;
    });
    { // le ballon, d'une main à l'autre
      const u = T % this.echange; let k = 0; while (k < 5 && u > BALLON[k + 1][0]) ++k;
      const [t0, ...a] = BALLON[k], [t1, ...b] = BALLON[k + 1], tt = t1 - t0, s = u - t0, p = a.map((x, j) => entre(x, b[j], s / tt)); p[2] += 0.5 * 9.81 * s * (tt - s);
      this.bouge(this.ballon, plus(this.terrain.p, tourne(this.terrain.q, p)), quatFois(this.terrain.q, quat(T * 400, T * 170, 0)));
    }
    this.croises.forEach((c, k) => {
      const g = I.pente(c.S);
      if (!fige) {
        c.V = Math.min(avance(c.V, c.watts, g, dt), allureVirage(I.courbe(c.S + c.V * 0.8)) + 0.5); c.S += c.V * dt; c.tour = reste(c.tour + cadencePour(c.watts, g) / 60 * dt);
        c.roues = (c.roues + c.V / RAYON_ROUE * dt) % TOUR; c.penche = versBut(c.penche, Math.atan(c.V * c.V * I.courbe(c.S) / 9.81), dt, 3);
      }
      const [tangage, lacet] = cap(I.dir(c.S)), p = plus(I.a(c.S), I.droite(c.S), c.lat), q = quat(tangage, lacet, c.penche * DEG); p[2] += talus(c.lat) + 0.005;
      const x = c.tour * c.g.nombre, n = Math.floor(x) % c.g.nombre; H.met(c.i, p, q); H.pose[c.i] = c.g.premier + n; H.part[c.i] = reste(x);
      const r = quatFois(q, [0, Math.sin(c.roues / 2), 0, Math.cos(c.roues / 2)]); for (const e of this.pieces[k]) this.bouge(e.i, plus(p, tourne(q, e.o)), e.roue ? r : q);
    });
    this.exO.change();
  }

  /** Le joueur : place() de cycliste.js. */
  joueur({ pose, part, p, q }, roues, elle) {
    this.elle = elle; const T = this.cyclistes[elle ? 'elle' : 'lui'] ?? this.cyclistes[elle ? 'lui' : 'elle']; this.moi = T;
    for (const c of Object.values(this.cyclistes)) if (c !== T) c.pose[0] = -1;
    T.met(0, p, q); T.pose[0] = pose; T.part[0] = part; this.velo(T === this.cyclistes.elle ? 1 : 0, p, q, roues); this.exO.change();
  }

  /** Choisit ce qui se voit. centre : le point que les ombres fines suivent ; refait(i) : cette carte d'ombre sera-t-elle redessinée ? */
  choisit(centre, refait, detail = 1) {
    const { oeil, ombres } = this.rendu, { plantes: P, habitants: H } = this, lots = [this.lotO, this.lotV, this.lotL, this.lotF, P.plein, P.feuille, H.lot, ...Object.values(this.cyclistes).map(c => c.lot)];
    for (const l of lots) l.debut();
    this.sol.choisit(oeil); this.mer.choisit(oeil);
    for (let v = 0; v < 4; ++v) {
      const qui = v ? ombres[v - 1] : oeil; if (v) { if (!refait(v - 1)) continue; }
      for (const [k, L] of this.fixes) {
        const M = this.modeles[k], lot = M.m === 'objet' ? this.lotO : M.m === 'lave' ? this.lotL : this.lotF; if (v && lot !== this.lotO) continue;
        lot.tir(v, M.f); for (const i of L) { const p = this.op[i], q = this.places[i], d = Math.hypot(p[0] - oeil.p[0], p[1] - oeil.p[1], p[2] - oeil.p[2]); if (v && !q[10] || q[9] && d > q[9] || !qui.voit(p[0], p[1], p[2], this.or[i])) continue; lot.ajoute(i); } lot.ferme();
      }
      if (this.monte) {
        const { i, modele } = this.monte, p = this.op[i];
        if (qui.voit(p[0], p[1], p[2] + 0.6, 1.2)) { this.lotV.tir(v, this.velos[modele]); this.lotV.ajoute(i); this.lotV.ferme(); this.lotV.tir(v, this.roue); this.lotV.ajoute(i + 1); this.lotV.ajoute(i + 2); this.lotV.ferme(); }
      }
      P.choisit(v, qui, oeil, v > 1 ? detail * 0.5 : detail);
      H.choisit(v, qui, oeil, v ? 200 : 380, detail);
      if (this.moi) this.moi.choisit(v, qui, oeil, 600, detail);
    }
    for (const l of lots) l.fin();
  }
}
const BALLON = [[0, -4.98, -1.2, 0.78], [1.05, -1.4, 1.3, 2.12], [2.05, -1.28, -0.36, 2.68], [2.6, 4.98, 1.2, 0.78], [3.65, 1.4, -1.3, 2.12], [4.65, 1.28, 0.36, 2.68], [5.2, -4.98, -1.2, 0.78]];
