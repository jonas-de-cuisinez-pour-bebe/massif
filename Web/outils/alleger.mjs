// Range l'export brut du jeu Unreal (221 Mo) en fichiers compacts pour le navigateur.
//   node Web/outils/alleger.mjs <dossier de l'export brut> [dossier de sortie]
import { mkdirSync, statSync, readdirSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { brut } from './brut.mjs';
import { Paquet } from './paquet.mjs';
import { Banque, SORTES, SOMMET, colle } from './forme.mjs';

const [source, sortie = fileURLToPath(new URL('../monde', import.meta.url))] = process.argv.slice(2);
if (!source) { console.log("node Web/outils/alleger.mjs <dossier de l'export brut> [dossier de sortie]     (l'export : Massif.app -exporte=<dossier>)"); process.exit(1); }
const { j, lit } = brut(source), F = Float64Array;
mkdirSync(sortie, { recursive: true });
const forme = s => ({ v: lit(Float32Array, s.v, SOMMET), t: lit(Int32Array, s.t), f: lit(Int32Array, s.f), bouge: s.bouge });
let total = 0;
const ecrit = (p, nom, dit = '') => { const [a, b] = p.ecrit(`${sortie}/${nom}.gz`); total += b; console.log(`${nom.padEnd(18)} ${(a / 1e6).toFixed(2).padStart(7)} Mo, comprimé ${(b / 1e6).toFixed(2).padStart(6)} Mo  ${dit}`); };
const court = (x, d = 5) => +x.toFixed(d);
const debut = Date.now();

// --- L'île : route, relief, rivage, couleurs du sol, ruban de la route, mer
{
  const i = j.ile, S = 291, p = new Paquet({ tour: i.tour, minZ: i.minZ, maxZ: i.maxZ, lieux: j.lieux, penchePied: j.penchePied, pencheElan: j.pencheElan });
  p.ajoute('route', lit(F, i.route, 3), 3).ajoute('T', lit(F, i.T)).ajoute('rivage', lit(F, i.rivage)).ajoute('plage', lit(F, i.plage));
  p.ajoute('hauteurs', Int32Array.from(lit(F, i.hauteurs), h => Math.round(h * 1000))); // au millimètre
  // Les dalles du relief se recouvrent d'une rangée : on en refait une seule grille.
  const c = new Uint8Array(S * S * 4), vu = new Uint8Array(S * S), octet = x => Math.max(0, Math.min(255, Math.round(x * 255)));
  for (const d of j.sol) {
    const P = lit(F, d.p, 3), C = lit(Float32Array, d.c, 4);
    for (let k = 0; k < d.p[1]; ++k) { const a = Math.round(P[k * 3 + 1] / 1000 + 145) * S + Math.round(P[k * 3] / 1000 + 145); vu[a] = 1; for (let x = 0; x < 4; ++x) c[a * 4 + x] = octet(C[k * 4 + x]); }
  }
  p.ajoute('solC', c, 4).ajoute('solVu', vu);
  // Ruban de la route : 13 points par rangée, tronçons bout à bout ; la dernière rangée de chacun est la première du suivant.
  const R = j.route.map(d => ({ n: d.p[1], p: lit(F, d.p, 3), nn: lit(F, d.n, 3), u: lit(F, d.u0, 2), k: lit(F, d.u1, 2), c: lit(Float32Array, d.c, 4) }));
  p.meta.troncons = R.map(r => r.n / 13);
  p.meta.lateraux = Array.from({ length: 13 }, (_, k) => R[0].u[k * 2]); p.meta.pasRoute = R[0].u[13 * 2 + 1];
  p.ajoute('rubanP', Int32Array.from(colle(F, R.map(r => r.p)), x => Math.round(x * 10)), 3) // au millimètre
    .ajoute('rubanN', Int16Array.from(colle(F, R.map(r => r.nn)), x => Math.round(x * 32767)), 3)
    .ajoute('rubanK', Int8Array.from(colle(F, R.map(r => r.k)), x => Math.round(x * 127)), 2)
    .ajoute('rubanC', Uint8Array.from(colle(Float32Array, R.map(r => r.c)), octet), 4);
  const M = j.mer.map(d => ({ p: lit(F, d.p, 3), u: lit(F, d.u0, 2) }));
  p.meta.mer = [j.mer.length, 73, 33];
  const pl = colle(F, M.map(m => m.p)), xy = new Int32Array(pl.length / 3 * 2);
  for (let k = 0; k < pl.length / 3; ++k) { xy[k * 2] = Math.round(pl[k * 3]); xy[k * 2 + 1] = Math.round(pl[k * 3 + 1]); } // au centimètre
  p.ajoute('merP', xy, 2).ajoute('merU', Int32Array.from(colle(F, M.map(m => m.u)), (x, k) => Math.round(k % 2 ? x * 255 : x * 100)), 2);
  ecrit(p, 'ile.bin');
}

// --- Objets posés, et leurs places
{
  // Pas de l'arrondi, en cm : le millimètre pour les objets, le centimètre pour le cratère et les fumées, le dixième de millimètre pour les vélos (sinon les rayons ondulent).
  const b = new Banque(SORTES.plein(0.1)), g = new Banque(SORTES.plein(1)), f = new Banque(SORTES.plein(0.01)), p = new Paquet();
  p.meta.modeles = j.modeles.map(m => { const s = forme(m.proche); return m.matiere === 'M_Objets' ? { m: 'objet', f: b.ajoute(s.v, s.t) } : { m: m.matiere === 'M_Lave' ? 'lave' : 'fumee', f: g.ajoute(s.v, s.t) }; });
  p.meta.places = j.places.map(q => [q.modele, ...q.ou.slice(0, 3).map(x => court(x / 100, 4)), ...q.ou.slice(3, 7).map(x => court(x, 6)), court(q.ou[7]), q.loin, q.ombre, q.sur]);
  for (const k of ['bateaux', 'oiseaux', 'fumee', 'terrain', 'ballon', 'echange', 'cyclistesCroises']) p.meta[k] = j[k];
  b.dans(p, ''); g.dans(p, 'gros_');
  p.meta.velos = j.velos.map(v => { const s = forme(v); return f.ajoute(s.v, s.t); });
  { const s = forme(j.roue); p.meta.roue = f.ajoute(s.v, s.t); }
  f.dans(p, 'velo_');
  ecrit(p, 'objets.bin', `${b.formes.length} formes, ${b.n} sommets, ${b.i / 3} triangles ; vélos ${f.n} sommets, ${f.i / 3} triangles`);
}

// --- Plantes : parties pleines, feuilles, exemplaires
{
  const b = new Banque(SORTES.plein(0.1)), f = new Banque(SORTES.feuille(0.1)), p = new Paquet(), X = [];
  p.meta.plantes = j.plantes.map((q, k) => {
    const a = forme(q.proche), l = q.lointain && forme(q.lointain), e = lit(F, j.exemplaires[k], 1), n = e.length / 5;
    X.push(e);
    return { e: q.espece, v: q.variante, loin: q.loin, ecran: court(q.ecran, 3), ombre: q.ombre, n, proche: [b.ajoute(a.v, a.t), f.ajoute(a.v, a.f)], lointain: l ? [b.ajoute(l.v, l.t), f.ajoute(l.v, l.f)] : null };
  });
  b.dans(p, 'plein_'); f.dans(p, 'feuille_');
  // Les exemplaires, voisins ensemble : ils se comprimeront mieux et le navigateur les trie par carrés de terrain.
  const P = [], R = [];
  X.forEach(e => {
    const L = []; for (let k = 0; k < e.length; k += 5) L.push(e.subarray(k, k + 5));
    const cle = v => { const x = Math.floor(v[0] / 6400) + 64, y = Math.floor(v[1] / 6400) + 64; return y * 128 + (y & 1 ? 127 - x : x); };
    L.sort((a, c) => cle(a) - cle(c) || a[0] - c[0]);
    for (const v of L) { P.push(Math.round(v[0]), Math.round(v[1]), Math.round(v[2])); R.push(Math.round((((v[3] % 360) + 360) % 360) / 360 * 256) & 255, Math.min(255, Math.round(v[4] * 100))); }
  });
  p.ajoute('exP', Int32Array.from(P), 3).ajoute('exR', Uint8Array.from(R), 2, 'plans');
  ecrit(p, 'plantes.bin', `${b.n} + ${f.n} sommets, ${b.i / 3} + ${f.i / 3} triangles, ${R.length / 2} exemplaires`);
}

// --- Corps : habitants, puis chaque cycliste à part
const corps = (nom, L, meta) => {
  const b = new Banque(SORTES.corps(0.01)), p = new Paquet(meta);
  p.meta.poses = L.map(q => { const a = forme(q.proche), l = forme(q.loin); return [b.ajoute(a.v, a.t), b.ajoute(l.v, l.t)]; });
  b.dans(p, '');
  ecrit(p, nom, `${L.length} poses, ${b.n} sommets, ${b.i / 3} triangles`);
};
corps('habitants.bin', j.habitants, { gestes: j.gestes, gens: j.gens.map(g => ({ g: g.geste, p: g.ou.slice(0, 3).map(x => court(x / 100, 4)), q: g.ou.slice(3, 7).map(x => court(x, 6)), t: court(g.ou[7]), vie: g.vie })), ecran: court(j.loinHabitants, 4) });
const moitie = j.cyclistes.length / 2;
corps('lui.bin', j.cyclistes.slice(0, moitie), { ecran: court(j.loinCyclistes, 4) });
corps('elle.bin', j.cyclistes.slice(moitie), { ecran: court(j.loinCyclistes, 4) });
console.log(`total ${(total / 1e6).toFixed(2)} Mo, en ${((Date.now() - debut) / 1000).toFixed(0)} s`);
