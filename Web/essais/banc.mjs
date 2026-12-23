// Le JavaScript et le C++ du jeu, sur les mêmes suites au hasard. Voir banc.cpp.
//   node Web/essais/banc.mjs <sortie de banc.cpp>
import { readFileSync } from 'node:fs';
import * as ftms from '../js/ftms.js';
import * as boite from '../js/boite.js';
import * as arret from '../js/arret.js';
import * as seance from '../js/seance.js';
import { borne } from '../js/outils.js';
const V = JSON.parse(readFileSync(process.argv[2], 'utf8'));
let H = 12345, L, fautes = 0;
const al = () => { H = (Math.imul(H, 1664525) + 1013904223) >>> 0; return (H >>> 8) / 16777216; }, dit = x => L.push(+x);
function compare(nom, marge) {
  let pire = 0, faux = 0; const v = V[nom];
  if (v.length !== L.length) { console.log(`FAUX ${nom} : ${L.length} valeurs au lieu de ${v.length}`); fautes++; return; }
  v.forEach((x, i) => { const e = Math.abs(x - L[i]) / Math.max(1, Math.abs(x)); if (!(e <= marge)) { if (!faux) console.log(`  premier écart de ${nom}, rang ${i} : ${L[i]} au lieu de ${x}`); faux++; } if (!(e <= pire)) pire = e; });
  console.log(`${faux ? 'FAUX' : 'ok  '} ${nom.padEnd(8)} ${String(v.length).padStart(6)} valeurs, écart le plus grand ${pire.toExponential(1)}`); if (faux) fautes++;
}

L = [];
const c = ftms.manivelle();
for (let k = 0; k < 4000; ++k) {
  const n = 2 + Math.trunc(al() * 14), b = new Uint8Array(16); for (let i = 0; i < 16; ++i) b[i] = Math.trunc(al() * 256);
  const d = new DataView(b.buffer, 0, n);
  b[1] = 0; const m = ftms.velo(d); dit(m.watts); dit(m.cadence); dit(m.kmh);
  const p = ftms.puissance(d, c, k * 0.3); dit(p.watts); dit(p.cadence);
  b[0] = 0x23; b[1] = 0x08; dit(ftms.boutons(d));
  const g = al() * 1.2 - 0.6, r = al() * 0.03, a = al() * 3; ftms.pente(g, r, a).forEach(dit);
}
compare('ftms', 0);

L = [];
{
  const B = new boite.Boite(), J = new boite.Jambes(), vrai = new boite.Loi(); let v = 0, tire = 5, dite = 0, t = 0, pente = 0, cible = 0, watts = 160, f = { pente: 0, roulement: boite.CRR, air: boite.AIR };
  for (let k = 0; k < 60 * 900; ++k) {
    t = k / 60;
    if (k % 600 === 0) { cible = al() * 0.13 - 0.05; watts = 60 + al() * 260; if (al() < 0.15) watts = 0; }
    if (k % 1500 === 700) B.change(al() < 0.5 ? 1 : -1);
    if (k % 9000 === 8000) B.automatique = !B.automatique;
    pente += (cible - pente) * 0.01;
    for (let i = 0; i < 2; ++i) {
      const tr = v / 5 * 60, w = tr * Math.PI / 30, couple = t < 5 || watts <= 0 ? 0 : tr < 40 ? 32 : Math.min(watts / w, 62) * borne((125 - tr) / 18, 0, 1);
      tire += (vrai.force(f, v) - tire) * 0.01; v = Math.max(0, v + (couple * 6.283185307179586 / 5 - tire) / 15.5 / 120);
    }
    if (t - dite > 0.27) { dite = t; J.mesure(t, v * 3.6, tire * v); }
    f = B.pas(1 / 60, J.tournent ? tire * v : 0, J.cadence, v, J.developpement, pente);
    if (k % 97 === 0) [v, J.cadence, J.tournent, B.vitesse, B.effort, B.gout, B.loi.masse, B.loi.frottement, B.loi.obei, f.pente, f.air].forEach(dit);
  }
}
compare('boite', 1e-6);

L = [];
{
  const C = new arret.Cycliste(); C.enPlace(); let v = 0, pousse = false, g = 0;
  for (let k = 0; k < 60 * 600; ++k) {
    if (k % 240 === 0) { pousse = al() < 0.6; g = al() * 0.1 - 0.04; }
    if (C.roule) v = Math.max(0, v + (pousse ? 0.9 - v * 0.09 : -0.7) / 60);
    v = C.pas(1 / 60, v, pousse, 70 + 20 * g, g);
    if (k % 13 === 0) [v, C.etat, C.geste, C.redresse, C.tour, C.allure].forEach(dit);
  }
}
compare('arret', 1e-9);

L = [];
let texte;
{
  const J = new seance.Journal(), e = { dist: 0, monte: 0, alt: 0, x: 0, y: 0, v: 0, watts: 0, cadence: -1, place: 0 }; let roule = false, v = 0, x = 0, y = 0;
  for (let k = 0; k < 60 * 700; ++k) {
    if (k % 1800 === 0) roule = al() < 0.75;
    const dt = 1 / 60; v = roule ? 4 + al() * 6 : 0; e.dist += v * dt; e.monte += v * dt * 0.02; e.alt = 20 + e.monte; x += v * dt * 0.8; y -= v * dt * 0.6; e.x = x; e.y = y; e.v = v; e.watts = roule ? 100 + al() * 200 : 0; e.cadence = k % 3000 < 1500 ? 60 + al() * 40 : -1; e.place = e.dist;
    if (!J.vide || roule) J.pas(dt, roule, k > 6000, e);
  }
  J.ferme(e);
  const b = J.bilan();
  [b.km, b.roule, b.monte, b.watts, b.pointe, b.kmh, b.kmhMax, b.kcal, b.haut, J.points.length, J.vrai, J.t].forEach(dit);
  texte = seance.tcx(J, 1766518331.25);
  // Gardée puis relue : la sortie survit à un onglet fermé.
  const K = seance.Journal.relit(JSON.parse(JSON.stringify({ ...J, points: J.tranche(0) }))), q = K.bilan();
  if (Math.abs(q.km - b.km) > 1e-3 || Math.abs(q.pointe - b.pointe) > 1e-2 || K.points.length !== J.points.length) { console.log('FAUX sortie relue'); fautes++; }
}
compare('seance', 1e-9);
const T = [''];
for (const s of [0.4, 59.9, 61, 3599, 3600, 3661.5, 36000]) T.push(seance.duree(s));
for (const q of [0, 1.25, 12.349, 190.49]) T.push(seance.nombre(q, 1), seance.nombre(q, 0));
for (const q of [1, 6.6, 6.75, 13.6, 21]) T.push(seance.titre({ km: q, haut: q < 3 ? 100 : 40 }, 6719.8));
T.push(seance.titre({ km: 2, haut: 50 }, 6719.8));
T.forEach((x, i) => { if (x !== V.textes[i]) { console.log(`FAUX texte ${i} : « ${x} » au lieu de « ${V.textes[i]} »`); fautes++; } });
if (T.length !== V.textes.length) { console.log('FAUX nombre de textes'); fautes++; }
const A = texte.split('\n'), B = V.tcx.split('\n'); let dif = 0;
A.forEach((l, i) => { if (l !== B[i] && dif++ < 3) console.log(`  tcx ligne ${i}\n   js  ${l}\n   c++ ${B[i]}`); });
if (dif || A.length !== B.length) { console.log(`FAUX tcx : ${dif} lignes différentes sur ${B.length}`); fautes++; } else console.log(`ok   tcx      ${B.length} lignes identiques`);
console.log(fautes ? `${fautes} écarts` : 'Tout est pareil.');
process.exit(fautes ? 1 : 0);
