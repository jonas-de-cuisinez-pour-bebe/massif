// Joue une séance entière dans un Chrome invisible, d'après la même liste d'actions que la version Unreal (-joue=…) : une par ligne, « secondes verbe reste ».
//   node Web/essais/seance.mjs <liste.txt> <dossier de sortie> ['?trainer=160&pauses=20:29:35']      (serveur : Web/outils/sert.mjs)
// Verbes : touche, photo, accelere (secondes), note, souris (parts de la fenêtre), clic, va (T), js (code), recharge, fin. Rien ne sort de l'ordinateur : les pages web ne s'ouvrent pas, les fichiers vont dans le dossier.
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { ouvre } from './chrome.mjs';
const [liste, sortie, adresse = ''] = process.argv.slice(2), base = process.env.MASSIF ?? 'http://localhost:8791', [l, h] = (process.env.FENETRE ?? '1470x860').split('x').map(Number);
const TOUCHES = { Up: 'ArrowUp', Down: 'ArrowDown', Left: 'ArrowLeft', Right: 'ArrowRight', Space: ' ' }, attend = s => new Promise(r => setTimeout(r, s * 1000));
mkdirSync(sortie, { recursive: true });
const ACTES = readFileSync(liste, 'utf8').split('\n').map(x => x.replace(/#.*/, '').trim()).filter(Boolean).map(x => { const [t, verbe, ...r] = x.split(/\s+/); return { t: +t, verbe, reste: r.join(' ') }; });
const PRISE = `massif.discret=true; window.fichiers={}; massif.fin.donneFichier=(b,n)=>{massif.note('fichier '+n+', '+b.size+' octets'); const f=new FileReader(); f.onload=()=>{window.fichiers[n]=f.result.split(',')[1]}; f.readAsDataURL(b)}`;
const ETAT = `(()=>{const m=massif,f=m.fin,o=m.moi; return 'page '+['route','question','bilan','strava','retrouvée'][f.page]+', bouton '+(f.boutons[f.choix]?f.mot(f.boutons[f.choix]):'aucun')+', '+['en selle','pose le pied','pied à terre','se penche',"s'élance"][o.corps.etat]+', '+(o.V*3.6).toFixed(1)+' km/h, '+Math.round(o.watts)+' W, '+Math.round(o.roule)+' m, '+Math.floor(o.chrono/60)+':'+String(Math.floor(o.chrono%60)).padStart(2,'0')+', rideau '+f.rideau.toFixed(1)+', photos '+f.tirage.toFixed(2)+', strava '+f.facteur.etape+' '+f.facteur.pourquoi+(f.dit?' | '+f.dit:'')+(m.pause?' | pause':'')+' | '+m.is.toFixed(0)+' i/s'})()`;
const c = await ouvre(`${base}/${adresse}`, { l, h, options: process.env.OPTIONS?.split(' ') ?? [] });
let faute = 0;
try {
  const pret = async () => { await c.attend('window.massif?.etat===2', 90000); await c.dit(PRISE); return Date.now(); };
  let debut = await pret(); console.log(await c.dit('massif.notes.join("\\n")'));
  for (const { t, verbe, reste } of ACTES) {
    const d = t - (Date.now() - debut) / 1000; if (d > 0) await attend(d);
    if (verbe === 'touche') { const k = TOUCHES[reste] ?? reste; await c.touche(k); }
    else if (verbe === 'photo') { await c.dit('massif.gele(true)'); await c.image(`${sortie}/${reste}.jpg`, 'jpeg'); await c.dit('massif.gele(false)'); }
    else if (verbe === 'accelere') await c.dit(`massif.accelere(${+reste})`, 60000);
    else if (verbe === 'souris') { const [x, y] = reste.split(' ').map(Number); await c.envoie('Input.dispatchMouseEvent', { type: 'mouseMoved', x: x * l - 3, y: y * h }); await c.envoie('Input.dispatchMouseEvent', { type: 'mouseMoved', x: c.x = x * l, y: c.y = y * h }); }
    else if (verbe === 'clic') await c.clic(c.x, c.y);
    else if (verbe === 'va') await c.dit(`massif.moi.vaA(${+reste}); massif.saut=true`);
    else if (verbe === 'js') { const r = await c.dit(reste, 60000); if (r !== undefined && r !== null) console.log('   ', typeof r === 'string' ? r : JSON.stringify(r)); }
    else if (verbe === 'recharge') { await c.envoie('Page.reload'); await attend(0.5); debut = await pret() - t * 1000; console.log('   rechargé'); }
    else if (verbe === 'fin') break; else if (verbe !== 'note') throw Error('verbe inconnu : ' + verbe);
    if (verbe !== 'js') console.log(`${t.toFixed(1).padStart(5)} s ${verbe} ${reste} : ${await c.dit(ETAT)}`);
  }
  console.log('--- notes\n' + await c.dit('massif.notes.join("\\n")'));
  for (const [n, b] of Object.entries(await c.dit('window.fichiers', 60000))) { writeFileSync(`${sortie}/${n}`, Buffer.from(b, 'base64')); console.log(`fichier : ${sortie}/${n}`); }
} catch (e) { faute = 1; console.log(String(e.stack ?? e)); await c.dit('massif.gele(true)').catch(() => {}); await c.image(`${sortie}/panne.jpg`, 'jpeg').catch(() => {}); }
const F = await c.dit('window.fausse ? JSON.stringify(window.fausse) : null').catch(() => null);
if (F) { const { fautes, ...reste } = JSON.parse(F); console.log('--- fausse carte\n' + JSON.stringify(reste)); if (fautes.length) { faute = 1; console.log(fautes.join('\n')); } }
if (process.env.CARTE?.endsWith('seule')) c.journal = c.journal.filter(x => !/WEBGL_multi_draw extension not supported/.test(x)); // Three.js le signale, et c'est justement ce qu'on essaie
if (c.journal.length) { faute = 1; console.log('--- console\n' + [...new Set(c.journal)].slice(0, 20).join('\n')); }
c.ferme(); setTimeout(() => process.exit(faute), 700);
