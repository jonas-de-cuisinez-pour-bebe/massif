// Essaie l'envoi direct contre un faux Strava, sur cette machine : réponses inventées, aucun compte, rien ne sort.  node Web/essais/strava.mjs [dossier d'images]     (serveur : Web/outils/sert.mjs)
import { createServer } from 'node:http';
import { mkdirSync } from 'node:fs';
import { ouvre } from './chrome.mjs';
const sortie = process.argv[2], base = process.env.MASSIF ?? 'http://localhost:8791', attend = s => new Promise(r => setTimeout(r, s * 1000)); if (sortie) mkdirSync(sortie, { recursive: true });
const SECRET = '0123456789abcdef0123456789abcdef01234567', recu = [], etat = { uploads: 201, jetons: 200, faute: null, tours: 0, trous: 0, accord: 'read,activity:write', refuse: false };
const S = createServer(async (q, r) => {
  let corps = ''; for await (const d of q) corps += d.toString('latin1');
  const u = new URL(q.url, 'http://a'), json = (code, o) => { r.writeHead(code, { 'content-type': 'application/json', 'access-control-allow-origin': '*' }); r.end(JSON.stringify(o)); };
  recu.push({ methode: q.method, chemin: u.pathname, entetes: q.headers, corps });
  if (q.method === 'OPTIONS') { r.writeHead(200, { 'access-control-allow-origin': '*', 'access-control-allow-methods': 'GET, POST, PUT, DELETE, OPTIONS', 'access-control-allow-headers': q.headers['access-control-request-headers'] ?? '' }); return r.end(); }
  if (u.pathname === '/oauth/authorize') { const v = new URL(u.searchParams.get('redirect_uri')); v.searchParams.set('state', u.searchParams.get('state')); if (etat.refuse) v.searchParams.set('error', 'access_denied'); else { v.searchParams.set('code', 'invente'); v.searchParams.set('scope', etat.accord); } r.writeHead(302, { location: v.href }); return r.end(); }
  if (u.pathname === '/oauth/token') return json(etat.jetons, etat.jetons === 200 ? { access_token: 'jeton-invente', refresh_token: 'reprise-inventee', expires_at: Math.floor(Date.now() / 1000) + 21600 } : { message: 'Bad Request' });
  if (u.pathname === '/oauth/revoke') { r.writeHead(200, { 'access-control-allow-origin': '*' }); return r.end(); }
  if (u.pathname === '/api/v3/uploads') { etat.tours = 0; return json(etat.uploads, etat.uploads === 201 ? { id: 77, id_str: '77', error: null, status: 'Your activity is still being processed.', activity_id: null } : { message: 'non' }); }
  if (u.pathname === '/api/v3/uploads/77') { if (etat.trous-- > 0) return json(503, {}); ++etat.tours; return json(200, { id: 77, id_str: '77', error: etat.tours > 1 ? etat.faute : null, activity_id: etat.tours > 1 && !etat.faute ? 4242 : null }); }
  json(404, {});
});
await new Promise(ok => S.listen(0, '127.0.0.1', ok));
const faux = `http://localhost:${S.address().port}`; let rate = 0; const dit = (quoi, juste, vu = '') => { if (!juste) ++rate; console.log(`  ${juste ? 'ok  ' : 'FAUX'} ${quoi}${juste ? '' : ' : ' + vu}`); };
// Même en cas de faute dans le banc, aucune adresse extérieure n'est joignable.
const c = await ouvre(`${base}/essais/aveugle/?trainer=160&discret`, { options: ['--host-resolver-rules=MAP * ~NOTFOUND , EXCLUDE localhost', '--disable-gpu'] });
const F = 'massif.fin.facteur', etape = async (n, ms = 9000) => c.attend(`${F}.etape===${n}`, ms).then(() => true, async () => { console.log('     étape', await c.dit(`${F}.etape+' '+${F}.pourquoi`)); return false; }), photo = async n => { if (sortie) { await c.dit('massif.gele(true)'); await c.image(`${sortie}/${n}.jpg`, 'jpeg'); await c.dit('massif.gele(false)'); } };
const vas = async b => { await c.attend(`massif.fin.boutons.includes('${b}')`, 3000).catch(() => {}); await c.dit(`(()=>{const f=massif.fin; f.choix=f.boutons.indexOf('${b}'); f.age=1; if(f.choix<0) throw Error('pas de bouton ${b} : '+f.boutons)})()`); await c.touche('Enter'); await attend(0.25); };
try {
  await c.attend('window.massif?.etat===2', 40000);
  await c.dit(`(()=>{const f=${F}; f.base='${faux}'; const d=f.commence.bind(f); f.commence=()=>d(false)})()`); // le cycliste imaginaire n'envoie jamais rien : ici, si, mais au faux Strava
  await c.dit('massif.accelere(320)', 60000); await c.touche('Escape'); await attend(0.4); await vas('finir'); await c.attend('massif.fin.tirage===1', 15000);
  await vas('publier'); await vas('direct'); dit('sans clés, on les demande', await etape(1)); await photo('s1_cles');
  await c.dit(`massif.fin.colle('bonjour')`); dit('un texte quelconque est refusé', (await c.dit('massif.fin.dit')).includes('ni un Client ID'));
  await c.dit(`massif.fin.colle(' 12345 ')`); await c.dit(`massif.fin.colle('${SECRET}\\n')`); dit('numéro et secret reçus', await etape(2)); await photo('s2_compte');
  etat.refuse = true; await vas('relier'); dit('accord refusé', await etape(8) && (await c.dit(F + '.pourquoi')).includes("pas donné ton accord")); etat.refuse = false;
  etat.accord = 'read'; await vas('reessayer'); await attend(0.8); dit("droit d'envoyer décoché", (await c.dit(F + '.pourquoi')).includes('Laisse coché')); etat.accord = 'read,activity:write';
  await vas('reessayer'); dit('compte relié', await etape(4)); await photo('s3_pret');
  const j = recu.filter(x => x.chemin === '/oauth/token').at(-1); dit("échange du code", new URLSearchParams(j.corps).get('grant_type') === 'authorization_code' && new URLSearchParams(j.corps).get('client_id') === '12345', j.corps);
  dit('rien dans les adresses', !recu.some(x => (x.entetes.referer ?? '').includes('state') || x.chemin.includes(SECRET)) && !(await c.dit('location.href')).includes('state'));
  await vas('phrase'); dit('la phrase se coupe', !(await c.dit('massif.fin.texte()')).includes('Zwift')); await vas('phrase');
  await vas('envoyer'); await photo('s4_envoi'); dit('en ligne', await etape(7) && (await c.dit(F + '.adresse')) === faux + '/activities/4242'); await attend(0.3); await photo('s5_en_ligne');
  const e = recu.find(x => x.chemin === '/api/v3/uploads' && x.methode === 'POST'), champ = n => e.corps.match(new RegExp(`name="${n}"\\r\\n\\r\\n([^]*?)\\r\\n--`))?.[1]; const utf = t => Buffer.from(t ?? '', 'latin1').toString();
  dit('sortie virtuelle au format TCX', champ('data_type') === 'tcx' && champ('sport_type') === 'VirtualRide'); dit("pas d'étiquette « en salle »", !e.corps.includes('name="trainer"')); dit('titre et description', utf(champ('name')).startsWith('Massif : ') && utf(champ('description')).includes("km sur l'île de Massif"), utf(champ('description')));
  dit('jeton dans son en-tête', e.entetes.authorization === 'Bearer jeton-invente'); dit('fichier et marque', /filename="massif-\d+\.tcx"/.test(e.corps) && /^massif-\d+$/.test(champ('external_id')) && e.corps.includes('<TrainingCenterDatabase'));
  await vas('photos'); await attend(1.5); dit('les quatre images', await c.dit(`massif.notes.filter(n=>/fichier : (affiche|photo-\\d)\\.jpg/.test(n)).length`) === 4); await photo('s6_photos'); await vas('photos'); dit('puis la page où les déposer', (await c.dit('massif.notes.at(-1)')).endsWith('/activities/4242/edit'), await c.dit('massif.notes.at(-1)'));
  // Un bouton du Zwift Click n'est pas un clic pour le navigateur : la page ne s'ouvrirait pas, et le jeu doit le dire.
  await c.attend('!navigator.userActivation.isActive', 9000); await c.dit(`(()=>{const f=massif.fin; f.choix=f.boutons.indexOf('voir'); f.age=1; massif.pilote.oks=1})()`); await attend(0.4);
  dit("sans vrai clic, le jeu l'explique", (await c.dit('massif.fin.dit')).includes('que sur un clic') && !(await c.dit('massif.notes.at(-1)')).includes('ouvre ')); await vas('voir'); dit('avec la touche Entrée, elle s\'ouvre', (await c.dit('massif.notes.at(-1)')).endsWith('/activities/4242') && !(await c.dit('massif.fin.dit')));
  dit('la sortie ne sera plus proposée', await c.dit('massif.memoire.lit()===null'));
  const publie = () => c.dit(`${F}.etape=4; void ${F}.publie({fichier:'<x/>',titre:'t',texte:'d',marque:'m'})`);
  etat.faute = '77.tcx duplicate of activity 1234'; await publie(); dit('déjà là : pas de doublon', await etape(7) && (await c.dit(`${F}.deja+${F}.adresse`)) === `true${faux}/activities/1234`);
  etat.faute = 'The file is malformed.'; await publie(); dit('fichier refusé', await etape(8) && (await c.dit(F + '.pourquoi')).includes("pas su lire")); await attend(0.3); await photo('s7_echec'); etat.faute = null;
  for (const [code, mot] of [[429, "quart d'heure"], [403, 'refuse'], [503, 'en panne']]) { etat.uploads = code; await publie(); dit(`réponse ${code}`, await etape(8) && (await c.dit(F + '.pourquoi')).includes(mot)); }
  etat.uploads = 500; await publie(); dit('une panne', await etape(8) && (await c.dit(F + '.pourquoi')).includes('en panne')); etat.uploads = 201; etat.trous = 2; await vas('reessayer'); dit('Réessayer : en ligne, malgré deux trous dans le suivi', await etape(7, 15000) && etat.trous < 0);
  etat.uploads = 401; await publie(); dit('accord retiré : on relie à nouveau', await etape(2) && !(await c.dit(`${F}.cles.reprise`)));
  await c.dit(`${F}.cles.reprise='r'; ${F}.cles.jusqua=0; ${F}.base='http://localhost:9'`); await publie(); dit('réseau coupé', await etape(8) && (await c.dit(F + '.pourquoi')).includes('vérifie le réseau'));
  await c.dit(`${F}.base='${faux}'; ${F}.cles={numero:'12345',secret:'${SECRET}',reprise:'reprise-inventee'}; ${F}.retient(); ${F}.range()`); await vas('delier'); await attend(0.4); const o = recu.findLast(x => x.chemin === '/oauth/revoke' && x.methode === 'POST');
  dit("Oublier mes clés : l'accord est retiré, rien ne reste ici", o?.entetes.authorization === 'Basic ' + Buffer.from(`12345:${SECRET}`).toString('base64') && new URLSearchParams(o.corps).get('token') === 'reprise-inventee' && await etape(1) && await c.dit("localStorage.getItem('massif.strava')===null"), JSON.stringify(o ?? null));
  await c.dit(`${F}.muet=true`); const n = recu.length; await publie(); await attend(0.3); dit("le cycliste imaginaire n'envoie rien", recu.length === n && (await c.dit(F + '.pourquoi')).includes('imaginaire'));
} catch (e) { ++rate; console.log(String(e.stack ?? e)); }
const J = c.journal.filter(x => !/status of (4|5)\d\d|ERR_/.test(x)); if (J.length) { ++rate; console.log('--- console\n' + J.slice(0, 8).join('\n')); }
console.log(rate ? `${rate} erreur(s)` : "L'envoi vers Strava est juste."); c.ferme(); S.close(); setTimeout(() => process.exit(rate ? 1 : 0), 700);
