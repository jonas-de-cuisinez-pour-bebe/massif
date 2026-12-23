// Un tour complet de l'île, mesuré dans un Chrome invisible à la taille de l'écran d'un MacBook Air (1470 x 860, deux points par point).   (serveur : Web/outils/sert.mjs)
//   node Web/essais/tour.mjs couts [netteté]          ce que coûte une image tous les 60 m, carte graphique comprise : une vingtaine de secondes
//   node Web/essais/tour.mjs reel [watts] [secondes]  la vraie cadence, en roulant pour de bon, netteté adaptative : un tour dure huit minutes à 400 W
import { writeFileSync } from 'node:fs';
import { ouvre } from './chrome.mjs';
const [mode = 'couts', a = mode === 'reel' ? '400' : '1.5', b = '900'] = process.argv.slice(2), base = process.env.MASSIF ?? 'http://localhost:8791';
const c = await ouvre(`${base}/?discret&trainer=${mode === 'reel' ? a : 160}`, { ratio: 2, options: process.env.OPTIONS?.split(' ') ?? [] }), attend = s => new Promise(r => setTimeout(r, s * 1000));
const tri = (v, p) => v.length ? [...v].sort((x, y) => x - y)[Math.min(v.length - 1, Math.floor(v.length * p))] : 0, barre = (x, max) => '#'.repeat(Math.round(Math.min(1, x / max) * 40));
let faute = 0;
try {
  await c.attend('window.massif?.etat===2', 90000); console.log(await c.dit('massif.notes.join(" | ")'));
  if (mode === 'couts') {
    await c.dit(`massif.gele(true); massif.accelere(12); massif.finesse.fige=true; massif.rendu.regle(${+a})`);
    const R = [], tour = await c.dit('massif.moi.ile.tour'), PAS = 60;
    for (let s = 0; s < tour; s += PAS * 8) R.push(...JSON.parse(await c.dit(`(()=>{const m=massif,o=[],T=t=>performance.now(); for(let s=${s}; s<Math.min(${tour},${s + PAS * 8}); s+=${PAS}){ m.moi.S=s; m.moi.V=8; m.saut=true; const v=[]; let q=0;
      for(let k=0;k<11;++k){ m.rendu.attend(); const t=T(); m.avance(1/60); ++m.tours; m.peint(1/60,false); m.ecran.rafraichit(t/1000); q=T()-t; m.rendu.attend(); if(k>2) v.push(T()-t); }
      v.sort((a,b)=>a-b); const i=m.rendu.r.info.render; o.push([Math.round(s), v[4], v[7], q, i.calls, i.triangles]); } return JSON.stringify(o)})()`, 60000)));
    for (const [s, m, p, q, appels, tr] of R) console.log(`${String(s).padStart(5)} m  ${m.toFixed(1).padStart(5)} ms  (pire ${p.toFixed(1).padStart(5)}, processeur ${q.toFixed(1)})  ${appels} appels  ${(tr / 1e6).toFixed(2)} M  ${barre(m, 16.7)}`);
    const M = R.map(r => r[1]), P = R.map(r => r[2]); console.log(`netteté ${a} : ${R.length} endroits ; médiane ${tri(M, .5).toFixed(1)} ms, 95 % sous ${tri(M, .95).toFixed(1)} ms, pire endroit ${Math.max(...M).toFixed(1)} ms ; pire image ${Math.max(...P).toFixed(1)} ms ; il faut moins de 16,7 ms pour 60 images par seconde`);
    if (process.env.SORTIE) writeFileSync(process.env.SORTIE, JSON.stringify(R)); faute = Math.max(...M) > 16.7 ? 1 : 0;
  } else {
    // On note chaque image vraiment montrée : l'écart avec la précédente, l'endroit, la netteté.
    await c.dit(`(()=>{const N=window.N=[]; let av=0; const f=ms=>{ requestAnimationFrame(f); if(av) N.push(ms-av, massif.moi.roule, massif.finesse.valeur); av=ms; }; requestAnimationFrame(f)})()`);
    const debut = Date.now(), tour = await c.dit('massif.moi.ile.tour'); let dernier = 0;
    for (;;) { await attend(5); const [r, t] = JSON.parse(await c.dit('JSON.stringify([massif.moi.roule, massif.finesse.valeur])')); if (r - dernier > 670) { dernier = r; console.log(`${Math.round((Date.now() - debut) / 1000)} s : ${(r / 1000).toFixed(1)} km, netteté ${t}`); } if (r >= tour || (Date.now() - debut) / 1000 > +b) break; }
    const N = await c.dit('N', 60000), E = [], par = new Map(); for (let i = 0; i < N.length; i += 3) { const [e, r, k] = [N[i], N[i + 1], N[i + 2]]; if (!r) continue; E.push(e); const z = Math.floor(r / 100); if (!par.has(z)) par.set(z, [0, 0, 0, k]); const p = par.get(z); ++p[0]; p[1] += e; if (e > 25) ++p[2]; p[3] = k; }
    for (const [z, [n, t, tard, k]] of par) console.log(`${String(z * 100).padStart(5)} m  ${(n / t * 1000).toFixed(1).padStart(5)} i/s  ${tard} image(s) en retard  netteté ${k}`);
    const T = E.reduce((s, x) => s + x, 0), tard = E.filter(x => x > 25).length; console.log(`${E.length} images en ${(T / 1000).toFixed(0)} s : ${(E.length / T * 1000).toFixed(2)} par seconde ; ${tard} en retard (${(tard / E.length * 100).toFixed(2)} %) ; écart le plus long ${Math.max(...E).toFixed(0)} ms ; 99 % sous ${tri(E, .99).toFixed(1)} ms`);
    if (process.env.SORTIE) writeFileSync(process.env.SORTIE, JSON.stringify([...par])); faute = E.length / T * 1000 < 59 ? 1 : 0;
  }
} catch (e) { faute = 1; console.log(String(e.stack ?? e)); }
if (c.journal.length) { faute = 1; console.log('--- console\n' + [...new Set(c.journal)].slice(0, 12).join('\n')); }
c.ferme(); setTimeout(() => process.exit(faute), 700);
