// Prend les mêmes vues que Scripts/vues.txt dans le navigateur. node Web/essais/vues.mjs <dossier de sortie> [noms…]   (serveur : Web/outils/sert.mjs)
import { mkdirSync } from 'node:fs';
import { ouvre } from './chrome.mjs';
export const VUES = {
  plage: { T: 1.95, cam: 0 }, verger: { T: 1.95, velo: [[2.2, 1.9, 1.35], [0, 0, 1.05]], champ: 46, elle: 1, tour: .13 }, velo: { T: 1.95, velo: [[2.6, -2.2, 1.25], [0, 0, .95]], champ: 46, tour: .13 },
  volley: { T: 2.05, route: [[2.06, 13, 1.8], [2.043, 36, 1.5]], champ: 52 }, marche: { T: 3.45, route: [[3.452, 4.5, 1.7], [3.44, 10, 1.5]], champ: 58 }, box: { T: 4.62, route: [[4.611, 12.4, 1.6], [4.615, 20.5, 1.15]], champ: 54 },
  flamboyants: { T: 13.55, route: [[13.54, -2, 1.7], [13.58, 9, 5]], champ: 60 }, col: { T: 8.988, cam: 0 }, // Unreal roule encore 2,4 s avant la photo
};
if (import.meta.main ?? process.argv[1].endsWith('vues.mjs')) {
  const [sortie = '.', ...noms] = process.argv.slice(2), base = process.env.MASSIF ?? 'http://localhost:8791'; mkdirSync(sortie, { recursive: true });
  const c = await ouvre(`${base}/essai.html?finesse=${process.env.FINESSE ?? 2}`, { ratio: 2 });
  try {
    await c.attend('window.pret===true||window.erreurs?.length>0', 60000);
    console.log('temps', JSON.stringify(await c.dit('window.temps')));
    for (const n of noms.length ? noms : Object.keys(VUES)) {
      const r = await c.dit(`(()=>{const t=performance.now(); essai.vue(${JSON.stringify(VUES[n])}); const a=performance.now()-t; essai.dessine(); essai.rendu.gl.finish(); const i=essai.rendu.r.info.render; return {choix:+a.toFixed(1),appels:i.calls,triangles:i.triangles,err:window.erreurs.slice(0,3)}})()`);
      console.log(n, JSON.stringify(r)); if (r.err.length) break;
      await c.toile(`${sortie}/${n}.jpg`, 'essai.dessine()');
    }
  } catch (e) { console.log(String(e.stack ?? e)); }
  const E = await c.dit('window.erreurs').catch(() => []); if (E?.length) console.log('ERREURS\n' + E.slice(0, 4).join('\n----\n'));
  if (c.journal.length) console.log('JOURNAL\n' + c.journal.slice(0, 12).join('\n'));
  c.ferme(); setTimeout(() => process.exit(0), 700);
}
