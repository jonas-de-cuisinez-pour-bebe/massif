// Onglet caché : la sortie continue sans image, au même rythme, et reprend sans saut.  node Web/essais/cache.mjs     (serveur : Web/outils/sert.mjs)
import { ouvre } from './chrome.mjs';
const c = await ouvre(`${process.env.MASSIF ?? 'http://localhost:8791'}/essais/aveugle/?trainer=160&discret`, { options: ['--disable-gpu'] }), attend = s => new Promise(r => setTimeout(r, s * 1000));
let rate = 0; const dit = (quoi, juste, vu = '') => { if (!juste) ++rate; console.log(`  ${juste ? 'ok  ' : 'FAUX'} ${quoi} ${vu}`); };
try {
  await c.attend('window.massif?.etat===2', 40000); await c.dit('massif.accelere(60)');
  const lit = async () => JSON.parse(await c.dit('JSON.stringify([massif.moi.chrono, massif.moi.roule, performance.now()/1000, massif.tours])'));
  // Un vrai onglet caché ne reçoit plus d'images : on le met en scène, car ce Chrome-ci n'a qu'un onglet
  await c.dit(`massif.gele(true); Object.defineProperty(document,'hidden',{configurable:true,get:()=>true}); document.dispatchEvent(new Event('visibilitychange'))`);
  const a = await lit(); await attend(3); const b = await lit(); const d = b[0] - a[0], r = b[2] - a[2];
  dit('le temps passe au même rythme', Math.abs(d - r) < 0.25, `${d.toFixed(2)} s de sortie en ${r.toFixed(2)} s`); dit('il avance', b[1] - a[1] > 3, `${(b[1] - a[1]).toFixed(1)} m`); dit('aucune image', b[3] === a[3]);
  dit('la sortie est gardée en se cachant', await c.dit('massif.memoire.lit()===null || massif.memoire.lit().metres>0'));
  await c.dit(`Object.defineProperty(document,'hidden',{configurable:true,get:()=>false}); document.dispatchEvent(new Event('visibilitychange')); massif.gele(false)`); await attend(1);
  const e = await lit(), d2 = e[0] - b[0], r2 = e[2] - b[2]; dit('au retour, ni saut ni trou', Math.abs(d2 - r2) < 0.25, `${d2.toFixed(2)} s en ${r2.toFixed(2)} s`); dit("les images reviennent", e[3] > b[3]);
  const V = JSON.parse(await c.dit(`(()=>{const P=massif.journal.points; return JSON.stringify(P.slice(1).map((p,i)=>p.t-P[i].t))})()`)); dit('un point par seconde, sans trou', Math.max(...V) < 1.4, `au plus ${Math.max(...V).toFixed(2)} s entre deux`);
  // Au bilan, puis « Quitter » et retour
  await c.dit('massif.accelere(200)'); await c.dit(`massif.fin.finit()`); await c.attend('massif.fin.tirage===1', 15000); await c.dit(`massif.fin.fait('quitter')`); await c.attend('massif.etat===4', 5000); dit("quitter : l'affiche redescend, le vélo est rendu", (await c.dit('massif.affiche.texte')).startsWith('À bientôt'));
  await c.touche('Escape'); await attend(0.3); dit('Échap ne relance rien', await c.dit('massif.etat') === 4); await c.touche('Enter'); await c.attend('massif.etat===2', 5000); await attend(0.3); dit('une touche : nouvelle séance', await c.dit('massif.fin.page===0 && massif.fin.rideau===0'));
} catch (e) { ++rate; console.log(String(e.stack ?? e)); }
if (c.journal.length) { ++rate; console.log('--- console\n' + c.journal.slice(0, 8).join('\n')); }
console.log(rate ? `${rate} erreur(s)` : "L'onglet caché est juste."); c.ferme(); setTimeout(() => process.exit(rate ? 1 : 0), 700);
