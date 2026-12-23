// Le pilote en JavaScript et celui du jeu, sur la même partie avec le cycliste imaginaire. Voir pilote.cpp.
//   node Web/essais/pilote.mjs route <export brut> <route.f64>     écrit la route pour pilote.cpp
//   node Web/essais/pilote.mjs <export brut> <sortie de pilote.cpp>
import { readFileSync, writeFileSync } from 'node:fs';
import { brut, ile } from '../outils/brut.mjs';
import { Ile } from '../js/ile.js';
import { HomeTrainer, PRET, PERDU } from '../js/bluetooth.js';
import { Pilote } from '../js/pilote.js';
const A = process.argv.slice(2);
if (A[0] === 'route') { const d = ile(brut(A[1])); writeFileSync(A[2], Buffer.from(Float64Array.of(d.tour, d.T.length, ...d.route).buffer)); process.exit(); }
const V = JSON.parse(readFileSync(A[1], 'utf8')), I = new Ile(ile(brut(A[0])));
let T = 1000; const dt = 1 / 60, h = new HomeTrainer({ t: () => T, ble: undefined, fantome: { watts: 160, pauses: [40, 55, 120, 140] } }), p = new Pilote(I, h);
const NOMS = ['watts', 'cadence', 'pousse', 'main', 'attend', 'âge', 'choix au Click', 'validations', 'caméra', 'vitesse', 'automatique', 'effort', 'goût', 'base', 'masse', 'frottement', 'air obéi', 'pente envoyée', 'roulement envoyé', 'air envoyé', 'roue, km/h', 'roue, W', 'mesures', 'développement', 'roue imaginaire', 'frein imaginaire', 'humeur de la ligne'];
const pires = NOMS.map(() => 0); let pause = false, i = 0, faux = 0, autres = 0;
for (let k = 0; k < 60 * 340; ++k) {
  const t = k * dt; T += dt; const a = s => k === s * 60;
  if (a(70)) { p.change(1); p.change(1); } if (a(90)) p.change(-1);
  if (a(100) || a(110)) p.auto();
  if (a(150)) h.vitesses += 2;
  if (a(160)) { p.menu = true; h.vitesses -= 1; ++h.regards; } if (a(165)) p.menu = false;
  if (a(170)) ++h.regards; if (a(172)) ++h.autos; if (a(176)) ++h.autos;
  if (a(180)) pause = true; if (a(190)) pause = false;
  if (a(200)) { h.etat = PERDU; h.frein = false; h.watts = 0; h.fantome.watts = 0; } if (a(205)) p.change(1);
  if (a(215)) { h.etat = PRET; h.frein = true; h.fantome.watts = 160; h.fantome.a = 0; }
  if (a(270)) h.cadence = 88; if (a(300)) h.raide = 0.2;
  p.pas(dt, 880 + 7.1 * t + 40 * Math.sin(t / 23), 7.1 + 40 / 23 * Math.cos(t / 23), pause);
  if (k % 6) continue;
  const b = p.boite, f = h.voulu, L = [p.watts, p.cadence, p.pousse, p.main, p.attend, p.age, p.gestes, p.oks, p.vues, b.vitesse, b.automatique, b.effort, b.gout, b.base, b.loi.masse, b.loi.frottement, b.loi.obei, f.pente, f.roulement, f.air, p.sens.kmh, p.sens.watts, p.sens.recues, p.jambes.developpement, h.fantome.V, h.fantome.tire, p.ligne().humeur];
  L.forEach((x, n) => { const v = V[i++], e = Math.abs(+x - v) / Math.max(1, Math.abs(v)); pires[n] = Math.max(pires[n], e); if (!(e <= 1e-9)) { if (!faux++) console.log(`  premier écart à ${t.toFixed(1)} s, ${NOMS[n]} : ${+x} au lieu de ${v}`); } if (e) ++autres; });
}
if (i !== V.length) { console.log(`FAUX : ${i} valeurs au lieu de ${V.length}`); ++faux; }
console.log(`${faux ? 'FAUX' : 'ok  '} pilote   ${i} valeurs, écart le plus grand ${Math.max(...pires).toExponential(1)} (${NOMS[pires.indexOf(Math.max(...pires))]}), ${autres} différentes au dernier chiffre`);
process.exit(faux ? 1 : 0);
