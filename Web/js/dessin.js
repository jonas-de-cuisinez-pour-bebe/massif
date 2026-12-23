// Les couleurs du jeu, et les petits dessins communs à l'affiche d'accueil, à l'affichage et à l'affiche à partager.
import { borne } from './outils.js';

export const C = { creme: '#F4E9D5', cacao: '#2B1A12', orange: '#C8450F', moutarde: '#E3A72F', avocat: '#6B7A2A', petrole: '#1F6F78', terra: '#D98A6A', turquoise: '#2EC4B6', sable: '#F4E3BE', rouille: '#A93A12', mer: '#15505A' };
export const BANDES = [C.orange, C.moutarde, C.avocat, C.petrole];
export const SOLEIL = ['#EBC9A0', C.terra, C.orange, '#E07A1F', C.moutarde, '#F6D98B'];
export const teinte = pente => pente > 0.08 ? C.terra : pente > 0.05 ? C.orange : pente > 0.02 ? C.moutarde : pente > -0.02 ? C.avocat : C.petrole;

/** Caprasimo : la ligne de base tombe là où la pose la version Unreal, 0,991 fois la taille sous le y donné. */
const BASE = 0.991, regle = document.createElement('canvas').getContext('2d');
export const police = document.fonts.load('100px Caprasimo');
/** Largeur d'un texte. */
export function large(texte, taille) { regle.font = '100px Caprasimo'; return regle.measureText(texte).width * taille / 100; }
/** Écrit, et rend la largeur. a : 0 le texte part de x, 0.5 il y est centré, 1 il y finit. */
export function ecrit(g, texte, x, y, taille, couleur, a = 0) {
  const l = large(texte, taille); g.font = `${taille}px Caprasimo`; g.textBaseline = 'alphabetic'; g.textAlign = 'left'; g.fillStyle = couleur; g.fillText(texte, x - l * a, y + BASE * taille); return l;
}
export function disque(g, x, y, r, couleur) { g.fillStyle = couleur; g.beginPath(); g.arc(x, y, r, 0, 7); g.fill(); }
export function bandes(g, x, y, l, h, voile = 1) { const avant = g.globalAlpha; g.globalAlpha = avant * voile; BANDES.forEach((c, k) => { g.fillStyle = c; g.fillRect(x, y + h * k / 4, l, h / 4 + (k < 3 ? 0.5 : 0)); }); g.globalAlpha = avant; }

/** Le profil de ce qui a été roulé, coloré selon la pente. points : ceux du journal. */
export function relief(g, points, x, y, l, h, bord) {
  const N = 180, long = points.length ? points[points.length - 1].dist : 0; if (points.length < 2 || long < 5) return;
  const Z = []; let j = 0, bas = 1e9, haut = -1e9;
  for (let k = 0; k <= N; ++k) {
    const d = long * k / N; while (j + 2 < points.length && points[j + 1].dist < d) ++j;
    const a = points[j], b = points[j + 1], e = b.dist - a.dist, z = e > 1e-6 ? a.alt + (b.alt - a.alt) * borne((d - a.dist) / e, 0, 1) : a.alt; Z.push(z); bas = Math.min(bas, z); haut = Math.max(haut, z);
  }
  const grand = Math.max(haut - bas, 40), sol = y + h, py = k => sol - (0.12 + 0.88 * (Z[k] - bas) / grand) * h;
  for (let k = 0; k < N; ++k) {
    const a = Math.max(0, k - 1), b = Math.min(N, k + 2), x0 = x + l * k / N, x1 = x + l * (k + 1) / N + (k < N - 1 ? 0.6 : 0);
    g.fillStyle = teinte((Z[b] - Z[a]) / Math.max(1, long * (b - a) / N)); g.beginPath(); g.moveTo(x0, sol); g.lineTo(x0, py(k)); g.lineTo(x1, py(k + 1)); g.lineTo(x1, sol); g.fill();
  }
  g.strokeStyle = bord; g.lineWidth = 3; g.lineJoin = 'round'; g.beginPath(); for (let k = 0; k <= N; ++k) g.lineTo(x + l * k / N, py(k)); g.stroke();
}
