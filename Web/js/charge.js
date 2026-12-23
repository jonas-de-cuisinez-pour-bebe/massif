// Va chercher l'île (une vingtaine de Mo) et dit où l'on en est.
import { deballe } from './paquet.js';

const MATIERES = ['bitume', 'herbe', 'sable', 'terre', 'roche', 'lave', 'canopee', 'traces', 'ecorce', 'bois', 'mer', 'bruits', 'peau', 'jersey', 'cheveux', 'toile', 'feuilles', 'feuillesn', 'nuages'];
const TAILLES = { 'couleurs.bin.gz': 0.1, 'ile.bin.gz': 0.36, 'objets.bin.gz': 0.42, 'plantes.bin.gz': 1.9, 'habitants.bin.gz': 8.4, 'lui.bin.gz': 1.5, 'elle.bin.gz': 1.4 }; // en Mo, pour la barre ; le vrai compte vient du serveur
const DOSSIER = new URL('../monde/', import.meta.url);

/** Un fichier, morceau par morceau. dit(octets reçus, octets en tout). */
async function prend(nom, dit) {
  const r = await fetch(new URL(nom, DOSSIER));
  if (!r.ok) throw Error(`${nom} : ${r.status}`);
  const total = +r.headers.get('content-length') || (TAILLES[nom] ?? 0.4) * 1e6;
  if (!r.body) { const b = await r.arrayBuffer(); dit(b.byteLength, b.byteLength); return b; }
  const L = [], lecteur = r.body.getReader(); let n = 0;
  for (;;) { const { done, value } = await lecteur.read(); if (done) break; L.push(value); n += value.length; dit(n, Math.max(total, n)); }
  const o = new Uint8Array(n); let ou = 0; for (const x of L) { o.set(x, ou); ou += x.length; }
  dit(n, n); return o.buffer;
}
/** Certains hébergeurs décompressent en route : on regarde les deux premiers octets. */
async function degonfle(b) {
  const o = new Uint8Array(b, 0, 2);
  return o[0] === 0x1f && o[1] === 0x8b ? new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer() : b;
}
export const paquet = async (nom, dit = () => {}) => deballe(await degonfle(await prend(nom + '.bin.gz', dit)));

/** Tout ce qu'il faut pour partir. premier : 'lui' ou 'elle', le cycliste choisi ; l'autre viendra pendant la sortie. dit(part de 0 à 1, octets reçus, octets en tout). */
export async function charge(premier, dit) {
  const recu = {}, attendu = {}, suivi = n => (a, b) => { recu[n] = a; attendu[n] = b; let r = 0, t = 0; for (const k in attendu) { r += recu[k]; t += attendu[k]; } dit(Math.min(1, r / t), r, t); };
  const P = ['couleurs', 'ile', 'objets', 'plantes', 'habitants', premier];
  for (const p of P) { attendu[p] = TAILLES[p + '.bin.gz'] * 1e6; recu[p] = 0; }
  for (const m of MATIERES) { attendu[m] = 0.45e6; recu[m] = 0; }
  const [paquets, images] = await Promise.all([Promise.all(P.map(p => paquet(p, suivi(p)))), Promise.all(MATIERES.map(m => prend(m + '.avif', suivi(m))))]);
  return { ...Object.fromEntries(P.map((p, i) => [p, paquets[i]])), images: Object.fromEntries(MATIERES.map((m, i) => [m, images[i]])) };
}
