// Temps de calcul d'une image, vue par vue : node Web/essais/vitesse.mjs [finesse…]   (l'image attend la carte graphique : processeur et carte comptés ensemble)
import { ouvre } from './chrome.mjs';
import { VUES } from './vues.mjs';
const F = process.argv.slice(2).map(Number), c = await ouvre('http://localhost:8791/essai.html?finesse=1', { ratio: 2 });
try {
  await c.attend('window.pret===true', 20000);
  // un premier passage pour rien : la carte graphique prépare ses programmes à la première image de chaque sorte
  await c.dit(`(()=>{const p=new Uint8Array(4); for(let i=0;i<4;++i) for(const v of Object.values(${JSON.stringify(VUES)})){essai.vue(v); essai.dessine(); essai.rendu.gl.readPixels(0,0,1,1,6408,5121,p)} return 1})()`);
  for (const f of F.length ? F : [1, 1.5, 2]) {
    const r = await c.dit(`(()=>{const R=essai.rendu,g=R.gl,p=new Uint8Array(4),o={}; R.regle(${f}); for(const [n,v] of Object.entries(${JSON.stringify(VUES)})){let t=0,k=0,c=0; for(let i=0;i<14;++i){const a=performance.now(); essai.vue(v); const b=performance.now(); essai.dessine(); g.readPixels(0,0,1,1,6408,5121,p); const e=performance.now(); if(i>3){t+=e-a;c+=b-a;++k}} o[n]=(t/k).toFixed(1)+' ('+(c/k).toFixed(1)+')'} return [R.cible.width+'x'+R.cible.height,o]})()`);
    console.log(f, r[0], JSON.stringify(r[1]));
  }
} catch (e) { console.log(String(e)); }
const E = await c.dit('window.erreurs').catch(() => []); if (E?.length) console.log(E.slice(0, 3).join('\n'));
c.ferme(); setTimeout(() => process.exit(0), 600);
