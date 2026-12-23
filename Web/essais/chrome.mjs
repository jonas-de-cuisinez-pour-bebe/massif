// Ouvre un Chrome invisible, à part de celui de tous les jours, et le pilote. Rien à installer : Node 22 ou plus récent.
import { spawn } from 'node:child_process';
import { mkdtempSync, readFileSync, writeFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
const CHROME = process.env.CHROME ?? '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';

/** CARTE=fausse : la vraie page sans carte graphique (fausse-carte.js) ; CARTE=fausse-seule : la même, sans dessins groupés, comme Firefox ; CARTE=seule : la vraie carte, sans dessins groupés. */
const CARTES = { fausse: ['', 1], 'fausse-seule': ['window.sansGroupe=true;', 1], seule: ["{const g=WebGL2RenderingContext.prototype.getExtension; WebGL2RenderingContext.prototype.getExtension=function(n){return n==='WEBGL_multi_draw'?null:g.call(this,n)}}", 0] };
function carte(nom = process.env.CARTE) { if (!nom) return ''; const [avant, faux] = CARTES[nom]; return avant + (faux ? readFileSync(new URL('./fausse-carte.js', import.meta.url), 'utf8') : ''); }

export async function ouvre(url, { l = 1470, h = 860, ratio = 1, options = [], avant = carte() } = {}) {
  const profil = mkdtempSync(join(tmpdir(), 'massif-chrome-'));
  if (!process.env.ECONOMIE) writeFileSync(join(profil, 'Local State'), JSON.stringify({ performance_tuning: { battery_saver_mode: { state: 0 } } })); // sous 20 % de batterie, Chrome limite sinon toutes les pages à 30 images par seconde
  const p = spawn(CHROME, ['--headless=new', '--remote-debugging-port=0', `--user-data-dir=${profil}`, '--no-first-run', '--no-default-browser-check', '--disable-extensions', '--use-angle=metal', '--enable-gpu', '--ignore-gpu-blocklist',
    '--hide-scrollbars', '--mute-audio', `--window-size=${l},${h}`, `--force-device-scale-factor=${ratio}`, ...options, 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
  const port = await new Promise((ok, non) => { let s = ''; p.stderr.on('data', d => { s += d; const m = s.match(/DevTools listening on ws:\/\/[^:]+:(\d+)/); if (m) ok(m[1]); }); p.on('exit', () => non(Error('Chrome est sorti : ' + s.slice(-400)))); });
  const cible = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(t => t.type === 'page'), ws = new WebSocket(cible.webSocketDebuggerUrl);
  await new Promise(ok => ws.addEventListener('open', ok));
  let n = 0; const attente = new Map(), journal = [];
  ws.addEventListener('message', e => { const m = JSON.parse(e.data); if (m.id) { const a = attente.get(m.id); attente.delete(m.id); m.error ? a[1](Error(m.error.message)) : a[0](m.result); }
    else if (m.method === 'Runtime.consoleAPICalled') journal.push(m.params.type + ' : ' + m.params.args.map(a => a.value ?? a.description ?? '').join(' ').slice(0, 2500));
    else if (m.method === 'Runtime.exceptionThrown') journal.push('exception : ' + (m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text)); });
  const envoie = (method, params = {}, delai = 15000) => new Promise((ok, non) => { const id = ++n, h = setTimeout(() => { attente.delete(id); non(Error(`Chrome ne répond pas : ${method}`)); }, delai), fini = f => x => { clearTimeout(h); f(x); }; attente.set(id, [fini(ok), fini(non)]); ws.send(JSON.stringify({ id, method, params })); });
  await envoie('Runtime.enable'); await envoie('Page.enable');
  await envoie('Emulation.setDeviceMetricsOverride', { width: l, height: h, deviceScaleFactor: ratio, mobile: false });
  if (avant) await envoie('Page.addScriptToEvaluateOnNewDocument', { source: avant });
  await envoie('Page.navigate', { url });
  const mort = () => { try { p.kill('SIGKILL'); } catch {} }; process.on('exit', mort); for (const x of ['SIGINT', 'SIGTERM', 'SIGALRM']) process.on(x, () => { mort(); process.exit(1); });
  const page = {
    journal, envoie,
    async dit(code, delai = 30000) { const r = await envoie('Runtime.evaluate', { expression: code, awaitPromise: true, returnByValue: true }, delai); if (r.exceptionDetails) throw Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text); return r.result.value; },
    async attend(code, ms = 60000) { const t = Date.now(); for (;;) { try { if (await page.dit(code)) return; } catch {} if (Date.now() - t > ms) throw Error('trop long : ' + code + '\n' + journal.slice(-8).join('\n')); await new Promise(r => setTimeout(r, 100)); } },
    async image(fichier, format = 'png') { const r = await envoie('Page.captureScreenshot', { format, ...(format === 'jpeg' ? { quality: 88 } : {}) }); writeFileSync(fichier, Buffer.from(r.data, 'base64')); },
    /** La toile seule, juste après l'avoir dessinée : dessine est du code à lancer dans la page. (La capture d'écran se bloque quand l'échelle vaut 2 : bogue de Chrome sans fenêtre.) */
    async toile(fichier, dessine, type = 'image/jpeg', qualite = 0.92) { const r = await page.dit(`new Promise(ok=>{${dessine};document.getElementById('toile').toBlob(b=>{const f=new FileReader();f.onload=()=>ok(f.result.split(',')[1]);f.readAsDataURL(b)},'${type}',${qualite})})`); writeFileSync(fichier, Buffer.from(r, 'base64')); },
    async touche(key, code = key, extra = {}) { for (const type of ['keyDown', 'keyUp']) await envoie('Input.dispatchKeyEvent', { type, key, code, windowsVirtualKeyCode: { ArrowUp: 38, ArrowDown: 40, ArrowLeft: 37, ArrowRight: 39, Enter: 13, Escape: 27, ' ': 32, Tab: 9 }[key] ?? key.toUpperCase().charCodeAt(0), ...extra }); },
    async clic(x, y) { for (const type of ['mousePressed', 'mouseReleased']) await envoie('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 }); },
    ferme() { try { ws.close(); } catch {} p.kill(); setTimeout(() => { try { rmSync(profil, { recursive: true, force: true }); } catch {} }, 600); },
  };
  return page;
}
