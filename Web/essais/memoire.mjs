// La mémoire des sorties, avec un faux navigateur : rien ne se perd quand un onglet se ferme, ni quand la place manque. node Web/essais/memoire.mjs
const M = new Map(); let place = Infinity;
globalThis.localStorage = { getItem: k => M.get(k) ?? null, setItem(k, v) { let n = v.length; for (const [a, b] of M) if (a !== k) n += b.length; if (n > place) throw Error('plein'); M.set(k, v); }, removeItem: k => M.delete(k) };
const { garde, Memoire } = await import('../js/garde.js'), { Journal } = await import('../js/seance.js');
let faux = 0; const dit = (quoi, juste) => { if (!juste) { ++faux; console.log('FAUX : ' + quoi); } };
/** n secondes de route. */
function roule(j, n, V = 7) { for (let k = 0; k < n * 20; ++k) { const d = (j.avant ?? 0) + V / 20; j.pas(1 / 20, true, true, { dist: d, monte: d * .02, alt: 12.3456 + d * .02, x: d, y: -d, v: V, watts: 160.123, cadence: -1, place: d % 6719.81 }); } }
const tete = (parti, j, plus = {}) => ({ parti, S: j.avant, metres: j.avant, monte: 3, chrono: j.roule, ...plus });

let m = new Memoire(); dit('rien au départ', m.lit() === null);
const a = new Journal(); for (let k = 0; k < 9; ++k) { roule(a, 61.3); m.range(a, tete(1000, a)); }
let o = new Memoire().lit();
dit('points', o.journal.points.length === a.points.length && a.points.length > 500); dit('chaque point au millimètre', a.points.every((p, i) => Object.keys(p).every(c => Math.abs(p[c] - o.journal.points[i][c]) < 0.00051)));
dit('totaux', o.journal.roule === a.roule && o.journal.travail === a.travail && o.journal.vrai === a.vrai && o.metres === a.avant); dit('même bilan', Math.abs(o.journal.bilan().watts - a.bilan().watts) < 1e-9 && Math.abs(o.journal.bilan().km - a.bilan().km) < 1e-6);
// Une autre sortie n'efface pas la première, même si personne n'y a répondu
m = new Memoire(); const b = new Journal(); roule(b, 120); m.range(b, tete(2000, b)); dit('la plus récente d\'abord', new Memoire().lit().parti === 2000); m.prend(2000); dit('puis l\'ancienne', new Memoire().lit().parti === 1000); m.prend(1000); dit('tout est pris', new Memoire().lit() === null);
// Trois au plus
for (const p of [3000, 4000]) { const j = new Journal(); roule(j, 90); m.range(j, tete(p, j)); } dit('trois sorties', garde.lit('sorties').join() === '2000,3000,4000' && ![...M.keys()].some(k => k.includes('1000')));
// La place manque : le carnet part d'abord, puis la plus vieille ; jamais celle en cours
garde.ecrit('carnet', 'x'.repeat(20000)); const occupe = () => [...M.values()].reduce((s, v) => s + v.length, 0); place = occupe() + 500; const c = new Journal(); roule(c, 200); m = new Memoire(); dit('elle tient', m.range(c, tete(5000, c)) === true); o = new Memoire().lit();
dit('en cours entière', o?.parti === 5000 && o.journal.points.length === c.points.length); dit('carnet parti', garde.lit('carnet') === null);
place = 3000; const d = new Journal(); roule(d, 400); dit('vraiment plein : on le sait', new Memoire().range(d, tete(6000, d)) === false);
console.log(faux ? `${faux} erreur(s)` : 'La mémoire des sorties est juste.'); process.exit(faux ? 1 : 0);
