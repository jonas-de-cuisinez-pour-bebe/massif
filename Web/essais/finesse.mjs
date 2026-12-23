// La netteté adaptative face à des cartes graphiques inventées : une heure de route en un instant.   node Web/essais/finesse.mjs
import { Finesse } from '../js/rendu/finesse.js';
let faute = 0;
const dit = (nom, juste, detail) => { if (!juste) faute = 1; console.log(`${juste ? 'ok   ' : 'FAUX '} ${nom} : ${detail}`); };

/** base : ce que coûte une image à la netteté 1,5, en ms ; pente : comment ce prix suit le nombre de points. */
function carte(base, pente = 0.6, ratio = 2) {
  const r = { l: 1470, h: 860, ratio, valeur: 1.5, regle(v) { this.valeur = v; } }, f = new Finesse(r), cout = (v = r.valeur) => base * (v * v * r.l * r.h / (2.25 * 1470 * 860)) ** pente;
  f.etalonne(Array(10).fill(cout() / 1000));
  /** Roule : l'écran montre une image toutes les 16,7 ms, ou attend le tour suivant. lent(t) : ce qui ralentit la carte ; autre(t) : ce qui retarde l'image sans elle, en ms. */
  const roule = (secondes, lent = () => 1, autre = () => 0) => {
    const V = []; let tard = 0, n = 0;
    for (let t = 0; t < secondes;) { const e = Math.max(1, Math.ceil(Math.max(cout() * lent(t), autre(t)) / 16.67 - 1e-6)) * 16.67 / 1000; f.image(e); t += e; ++n; if (e > 0.025) ++tard; V.push([t, r.valeur]); }
    return { fin: r.valeur, tard: tard / n, part: x => V.filter(v => v[1] >= x - 0.01).length / V.length, change: V.filter((v, i) => i && v[1] !== V[i - 1][1]).length, V };
  };
  return { r, f, roule, cout };
}

{ const c = carte(8.9), a = c.r.valeur, q = c.roule(3600); dit('une carte à l\'aise', a === 1.75 && q.change === 0 && !q.tard, `départ ${a}, ${q.change} changement en une heure`); }
{ const c = carte(5), a = c.r.valeur; dit('une carte puissante', a === 2, `départ ${a}`); }
{ const c = carte(40, 0.9), a = c.r.valeur, q = c.roule(600); dit('une carte modeste', a < 1 && q.tard < 0.01, `départ ${a}, ${(q.tard * 100).toFixed(1)} % de retards`); }
{ const c = carte(8.9), q = c.roule(300, () => 2.2), d = q.V.find(v => c.cout(v[1]) * 2.2 < 16.6), s = c.roule(480); dit('la carte ralentit cinq minutes', d && d[0] < 15 && q.tard < 0.12 && s.fin === 1.75, `fluide après ${d?.[0].toFixed(0)} s, ${(q.tard * 100).toFixed(1)} % de retards, puis retour à ${s.fin}`); }
{ const c = carte(8.9), q = c.roule(1800, () => 1, () => 33); dit('images limitées à trente par seconde par le navigateur', q.part(1.75) > 0.85 && c.roule(700).fin === 1.75, `belle image ${(q.part(1.75) * 100).toFixed(0)} % du temps`); }
{ let g = 7; const hasard = () => (g = g * 16807 % 2147483647) / 2147483647, c = carte(8.9), q = c.roule(600, () => 1, () => hasard() < 0.2 ? 30 : 0), s = c.roule(700); dit('une autre application gêne', q.part(1.75) > 0.7 && s.fin === 1.75, `belle image ${(q.part(1.75) * 100).toFixed(0)} % du temps, ${s.fin} ensuite`); }
{ const c = carte(400, 0.9), q = c.roule(120); dit('une carte dépassée', c.r.valeur === 0.7 && q.change === 0, `reste à ${q.fin}, sans hésiter`); }
{ const c = carte(8.9); c.r.ratio = 1; c.f.accorde(); const a = c.r.valeur; c.r.ratio = 2; c.f.accorde(); const b = c.r.valeur; Object.assign(c.r, { l: 2560, h: 1440 }); c.f.accorde(); const d = c.r.valeur, q = c.roule(60); dit('d\'un écran à l\'autre', a === 1 && b === 1.75 && d < 1.5 && !q.tard, `${a}, puis ${b}, puis ${d} sur un très grand écran`); }
{ const c = carte(8.9), q = c.roule(3600, t => t > 600 ? 1.9 : 1); dit('la carte chauffe et ralentit pour de bon', q.tard < 0.02 && q.change < 40, `${(q.tard * 100).toFixed(2)} % de retards en une heure, ${q.change} changements`); }
if (faute) process.exit(1);
