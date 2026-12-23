// Page d'essai (essai.html) : montre l'île depuis les mêmes endroits que Scripts/vues.txt, sans le jeu autour. Pilotée par essais/vues.mjs.
import { charge } from '../js/charge.js';
import { Monde } from '../js/monde.js';
import { Rendu } from '../js/rendu/rendu.js';
import { U } from '../js/rendu/commun.js';
import { Coureur, VOIE } from '../js/cycliste.js';
import { plus, moins, cap, quat, tourne } from '../js/outils.js';

const q = new URLSearchParams(location.search), toile = document.getElementById('toile');
const erreurs = window.erreurs = []; addEventListener('error', e => erreurs.push(e.message)); addEventListener('unhandledrejection', e => erreurs.push(String(e.reason?.stack ?? e.reason)));
const err = console.error; console.error = (...a) => { erreurs.push(a.map(String).join(' ').slice(0, 3000)); err(...a); };
const temps = window.temps = {}, t0 = performance.now(); let av = t0; const note = n => { const t = performance.now(); temps[n] = Math.round(t - av); av = t; };
const rendu = new Rendu(toile), d = await charge('lui', () => {}); note('fichiers');
const { paquet } = await import('../js/charge.js'); d.elle = await paquet('elle'); note('elle');
const monde = new Monde(d); let n = 0; await monde.fabrique(rendu, async e => { note('etape ' + n++); }); note('fin');
const I = monde.ile, moi = new Coureur(I, d.ile.meta.penchePied, d.ile.meta.pencheElan);
const place = () => rendu.taille(innerWidth, innerHeight, devicePixelRatio); rendu.finesse = +(q.get('finesse') ?? 2); place(); addEventListener('resize', place);

/** Une vue : { T, elle, tour, temps, cam } ou { velo: [de, vers], champ } (mètres, dans le repère du vélo) ou { route: [[T, écart, hauteur], [...]], champ }. */
function vue(v) {
  moi.vaA(v.T); moi.V = 0; moi.penche = 0; moi.elle = !!v.elle; moi.corps.enRoute(); moi.corps.tour = v.tour ?? 0.13; moi.corps.allure = 0; if (v.S) moi.S = v.S;
  monde.T = v.temps ?? 3; const ici = moi.place(); let a, b, champ = v.champ ?? 72;
  const route = ([T, lat, h]) => { const s = I.sA(T), p = plus(I.a(s), I.droite(s), lat); p[2] = Math.max(0, I.surface(p[0], p[1])) + h; return p; };
  if (v.velo) { [a, b] = v.velo.map(x => plus(ici.p, tourne(ici.q, x))); }
  else if (v.route) [a, b] = v.route.map(route);
  else if (v.libre) [a, b] = v.libre;
  else { moi.vue = v.cam ?? 0; const f = moi.filme(); a = f.a; b = f.b; champ = f.champ; }
  const [tangage, lacet] = cap(moins(b, a)); rendu.oeil.vise(a, quat(tangage, lacet, 0), champ, rendu.l / rendu.h);
  monde.vit(0, true, a); monde.joueur(ici, moi.roues, moi.elle);
  const avant = plus(a, rendu.oeil.d, 9); rendu.ombres.forEach((o, i) => o.place(plus(a, rendu.oeil.d, [9, 30, 100][i])));
  monde.choisit(avant, () => true, v.detail ?? 1); return { a, b };
}
window.essai = { rendu, monde, moi, U, vue, dessine: o => rendu.dessine(o), I };
/** La lumière avant les couleurs finales, moyennée par carrés de k points : nombres à virgule, en base64. */
window.essai.lumiere = async (k, mode = 2) => {
  const { WebGLRenderTarget, FloatType, NearestFilter } = await import('../vendor/three.module.min.js'), { width: w, height: h } = rendu.cible, c = new WebGLRenderTarget(w, h, { type: FloatType, minFilter: NearestFilter, magFilter: NearestFilter, depthBuffer: false }), v = new Float32Array(w * h * 4);
  rendu.dessine({ brut: mode, vers: c }); rendu.r.readRenderTargetPixels(c, 0, 0, w, h, v); c.dispose(); const W = Math.floor(w / k), H = Math.floor(h / k), o = new Float32Array(W * H * 3);
  for (let y = 0; y < H * k; ++y) for (let x = 0; x < W * k; ++x) { const a = ((H - 1 - Math.floor(y / k)) * W + Math.floor(x / k)) * 3, b = (y * w + x) * 4; for (let e = 0; e < 3; ++e) o[a + e] += v[b + e] / (k * k); }
  let s = ''; const b = new Uint8Array(o.buffer); for (let i = 0; i < b.length; i += 32768) s += String.fromCharCode(...b.subarray(i, i + 32768)); return { W, H, d: btoa(s) };
};
window.pret = true;
if (q.get('T')) { vue({ T: +q.get('T'), cam: +(q.get('cam') ?? 0) }); rendu.dessine(); }
