// Compare la logique du navigateur à celle du jeu Unreal, nombre à nombre.
//   node Web/essais/logique.mjs <dossier de l'export brut>
import { brut, ile as litIle } from '../outils/brut.mjs';
import { Ile, talus } from '../js/ile.js';
import { Coureur } from '../js/cycliste.js';
import { Journal } from '../js/seance.js';

const B = brut(process.argv[2]), { j, lit } = B, I = new Ile(litIle(B));
let faux = 0;
const pires = new Map();
function pareil(nom, a, b, marge) {
  const e = Math.abs(a - b), p = pires.get(nom) || { pire: 0, n: 0, faux: 0, marge };
  p.n++; if (!(e <= marge)) { p.faux++; faux++; } if (!(e <= p.pire)) p.pire = e;
  pires.set(nom, p);
}
const dit = titre => { console.log(titre); for (const [k, p] of pires) console.log(`  ${p.faux ? 'FAUX' : 'ok  '} ${k.padEnd(26)} ${String(p.n).padStart(7)} valeurs, écart le plus grand ${p.pire.toExponential(1)} (permis ${p.marge.toExponential(0)})${p.faux ? `, ${p.faux} hors marge` : ''}`); pires.clear(); };

// --- L'île
const K = lit(Float64Array, j.ile.rivageK), RD = lit(Float32Array, j.ile.distances), RI = lit(Int32Array, j.ile.proches);
K.forEach((v, i) => pareil('pente du rivage', I.rivageK[i], v, 1e-12));
RD.forEach((v, i) => { pareil('distances à la route', I.RD[i], v, 0); pareil('points les plus proches', I.RI[i], RI[i], 0); });
for (const l of j.reponses) {
  const [S, T, X, Y, Lat, ax, ay, az, dx, dy, dz, rx, ry, pente, courbe, tA, sA, sol, surf, rd, q, surfN, rdN, qN, cote, plage, tal] = l;
  const a = I.a(S), d = I.dir(S), r = I.droite(S), n = [a[0] + r[0] * Lat, a[1] + r[1] * Lat];
  a.forEach((v, k) => pareil('point de la route', v, [ax, ay, az][k], 1e-9));
  d.forEach((v, k) => pareil('direction', v, [dx, dy, dz][k], 1e-12));
  pareil('droite', r[0], rx, 1e-12); pareil('droite', r[1], ry, 1e-12);
  pareil('pente', I.pente(S), pente, 1e-12); pareil('courbure', I.courbe(S), courbe, 1e-12);
  pareil('T en S', I.tA(((S % I.tour) + I.tour) % I.tour), tA, 0); pareil('S en T', I.sA(T), sA, 1e-9);
  pareil('sol', I.sol(X, Y), sol, 1e-9); pareil('surface', I.surface(X, Y), surf, 1e-9); pareil('surface près de la route', I.surface(...n), surfN, 1e-9);
  const D = I.distance(X, Y), E = I.distance(...n);
  pareil('distance', D[0], rd, 1e-9); pareil('distance', E[0], rdN, 1e-9); pareil('point proche', D[1], q, 0); pareil('point proche', E[1], qN, 0);
  pareil('distance à la côte', I.cote(X, Y), cote, 1e-9); pareil('plage', I.plage(X, Y), plage, 0); pareil('talus', talus(Lat), tal, 1e-12);
}
dit('Île');

// --- La sortie témoin : 30 minutes au clavier, arrêts et redémarrages compris
const C = new Coureur(I, j.penchePied, j.pencheElan), L = new Journal(), R = lit(Float64Array, j.sortie), N = 32;
const clavier = { main: false, attend: false, watts: 0, cadence: 0, pousse: false };
C.enPlace();
const etats = new Set();
for (let k = 0, i = 0, ligne = 0; k < 60 * 1840; ++k) {
  if (i < j.sortiePlan.length && k >= j.sortiePlan[i][0] * 60) C.but = j.sortiePlan[i++][1];
  C.avance(1 / 60, clavier, L, false);
  if (k % 20) continue;
  const v = R.subarray(ligne * N, ++ligne * N);
  C.vue = k / 20 % 4;
  const p = C.place(), f = C.filme(), c = C.corps;
  etats.add(c.etat);
  const T = [['abscisse (m)', C.S, 1, 1e-6], ['vitesse (m/s)', C.V, 2, 1e-7], ['watts', C.watts, 3, 1e-7], ['cadence', C.cadence, 4, 1e-7], ['distance (m)', C.roule, 5, 1e-6], ['dénivelé (m)', C.monte, 6, 1e-6], ['chrono (s)', C.chrono, 7, 1e-6],
    ['roues (rad)', C.roues, 8, 1e-5], ['inclinaison (rad)', C.penche, 9, 1e-8], ['état', c.etat, 10, 0], ['geste', c.geste, 11, 1e-7], ['redressé', c.redresse, 12, 1e-7], ['manivelles (tours)', c.tour, 13, 1e-6], ['allure des jambes', c.allure, 14, 1e-7],
    ['silhouette', p.pose, 15, 0], ['chemin vers la suivante', p.part, 16, 1e-4], ['champ', f.champ, 31, 0]];
  for (const [nom, a, w, m] of T) pareil(nom, a, v[w], m);
  for (let x = 0; x < 3; ++x) { pareil('place du vélo (m)', p.p[x], v[17 + x] / 100, 1e-6); pareil('place de la caméra (m)', f.a[x], v[24 + x] / 100, 1e-6); }
  const tour = (nom, a, w) => { const s = a[0] * v[w] + a[1] * v[w + 1] + a[2] * v[w + 2] + a[3] * v[w + 3] < 0 ? -1 : 1; for (let x = 0; x < 4; ++x) pareil(nom, a[x] * s, v[w + x], 1e-6); };
  tour('orientation du vélo', p.q, 20); tour('orientation de la caméra', f.q, 27);
}
L.ferme(C.ici(clavier));
const b = L.bilan();
[b.km, b.roule, b.monte, b.watts, b.pointe, b.kmh, b.kmhMax, b.kcal, b.haut, L.points.length].forEach((v, k) => pareil('bilan de la sortie', v, j.sortieBilan[k], 1e-6));
dit(`Sortie témoin (${(b.km).toFixed(1)} km, états vus : ${[...etats].sort().join(' ')})`);
console.log(faux ? `${faux} écarts hors marge` : 'Tout est pareil.');
process.exit(faux ? 1 : 0);
