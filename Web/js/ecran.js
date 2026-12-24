// Ce qui s'affiche par-dessus la route : compteurs, profil, carte, question, bilan et page Strava. Portage du dessin de MsfGame.cpp et MsfPages.cpp en éléments de page.
// Toutes les mesures sont en unités d'écran : la fenêtre en fait 800 de haut, et au moins 1192 de large (voir --u dans style.css).
import { borne } from './outils.js';
import { C, SOLEIL, teinte, disque, large, relief } from './dessin.js';
import { nombre, duree } from './seance.js';
import { ROUTE, QUESTION, BILAN, STRAVA, RETROUVEE } from './fin.js';
import * as strava from './strava.js';

const U = () => Math.min(innerHeight / 800, innerWidth / 1192), BAS = 1.09;
const cree = (balise, parent, classe = '', texte = null) => { const e = document.createElement(balise); if (classe) e.className = classe; if (texte !== null) e.textContent = texte; parent?.append(e); return e; };
const met = (e, o) => { for (const k in o) e.style.setProperty('--' + k, o[k]); return e; };
/** Un texte posé comme le fait la version Unreal. x, y : unités ; t : taille ; a : 0 il part de x, 0.5 il y est centré, 1 il finit à x du bord droit. sur : un autre texte, qu'il suit ('apres') ou précède ('avant'). */
function mot(parent, x, y, t, { a = 0, c = '', sur = null, cote = 'apres', texte = '' } = {}) {
  const e = cree('span', sur ?? parent, `mot ${c} ${sur ? cote : a === 1 ? 'fin' : a ? 'centre' : ''}`), n = document.createTextNode(texte); e.append(n);
  met(e, { x, y: sur ? y - sur.y - sur.t * 0.1465 : y, t }); e.y = y; e.t = t; e.dit = s => { if (n.data !== s) n.data = s; };
  return e;
}
/** Une petite toile, en unités d'écran. */
function toile(parent, x, y, l, h, classe = '') {
  const e = met(cree('canvas', parent, 'dessin ' + classe), { x, y, l, h }), g = e.getContext('2d');
  e.pret = () => { const k = U() * Math.min(devicePixelRatio, 2), L = Math.max(1, Math.round(l * k)), H = Math.max(1, Math.round(h * k)); if (e.width !== L || e.height !== H) { e.width = L; e.height = H; } g.setTransform(L / l, 0, 0, H / h, 0, 0); g.clearRect(0, 0, l, h); return g; };
  return e;
}
/** Une ponctuation double ne commence jamais une ligne, un guillemet ouvrant n'en finit jamais une. */
const soude = s => s.replace(/ ([?!:;»])/g, '\u00a0$1').replace(/« /g, '«\u00a0');

export class Ecran {
  constructor(racine, jeu) {
    this.j = jeu; this.racine = racine; this.quand = 0; this.version = -1; this.tour = 0;
    const r = this.route = cree('div', racine, 'route');
    // --- Puissance, vitesse, cadence, puis l'état du home trainer
    const g = cree('div', r, 'carte puissance'); this.watts = mot(g, 18, 2, 70); mot(g, 6, 40, 28, { sur: this.watts, c: 'moutarde', texte: 'W' }); met(cree('i', g, 'bandes'), { x: 18, y: 88, l: 200, h: 9 });
    this.kmh = mot(g, 18, 104, 27); mot(g, 6, 116, 13.5, { sur: this.kmh, c: 'doux', texte: 'km/h' });
    const tr = mot(g, 18, 116, 13.5, { a: 1, c: 'doux', texte: 'tr/min' }); this.cadence = mot(g, 5, 104, 27, { sur: tr, cote: 'avant' }); this.cadence.classList.add('vif');
    const P = cree('div', r, 'pastilles'); this.lien = this.pastille(P, 'lien', () => jeu.relie()); this.click = this.pastille(P, 'lien', () => jeu.trainer.choisitClick()); this.pile = this.pastille(P, 'mal');
    // --- Profil : 150 m derrière, 1 050 m devant
    const p = cree('div', r, 'carte profil'); this.profil = toile(p, 14, 0, 282, 92); this.pente = mot(p, 14, 14, 27, { a: 1 }); this.altitude = mot(p, 14, 54, 17, { a: 1, c: 'doux' });
    // --- Carte et compteurs
    const c = cree('div', r, 'carte ile'); this.carte = toile(c, 0, 0, 186, 168); this.km = mot(c, 14, 168, 20); this.temps = mot(c, 14, 168, 20, { a: 1 }); this.monte = mot(c, 14, 198, 13.5, { c: 'doux' }); this.is = mot(c, 14, 198, 13.5, { a: 1, c: 'doux' });
    // --- Le lieu, les touches, la pause, l'invitation à partir
    this.lieu = cree('div', r, 'lieu'); this.lieuNom = cree('span', this.lieu); cree('i', this.lieu, 'bandes');
    this.touches = cree('div', r, 'touches'); this.pause = cree('div', r, 'pause', 'PAUSE');
    this.invite = cree('div', r, 'invite'); this.inviteMot = cree('span', this.invite); cree('i', this.invite, 'bandes'); this.invite.addEventListener('click', () => { if (jeu.habitue()) jeu.relie(); });
    // --- La question, sur le côté : le cycliste et la route restent visibles
    this.question = cree('div', racine, 'question');
    // --- Le bilan et la page Strava, sur une affiche de sable
    const f = this.feuille = cree('div', racine, 'feuille');
    f.insertAdjacentHTML('beforeend', `<div class="scene"><svg class="soleil" viewBox="-286 -286 572 572">${SOLEIL.slice(0, 5).map((k, i) => `<circle r="${286 - 34 * i}" fill="${k}"/>`).join('')}</svg></div>`);
    [C.turquoise, C.petrole, C.mer].forEach((k, i) => { // une période de vague, répétée, qui glisse d'elle-même
      let d = 'M0 12'; for (let x = 0; x <= 40; ++x) d += `L${(x * 4.8695).toFixed(2)} ${(6 + 6 * Math.sin(x / 40 * Math.PI * 2)).toFixed(2)}`;
      const v = met(cree('div', f, 'vague'), { n: i }); v.style.background = `url("data:image/svg+xml,${encodeURIComponent(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 194.78 12" preserveAspectRatio="none"><path d="${d}L194.78 12Z" fill="${k}"/></svg>`)}") 0 0 / calc(194.78 * var(--u)) calc(12 * var(--u)) repeat-x, linear-gradient(${k}, ${k}) 0 calc(11.5 * var(--u)) no-repeat`;
    });
    this.scene = cree('div', f, 'scene'); this.tirages = cree('div', this.scene, 'tirages'); this.recit = cree('div', this.scene, 'recit'); this.aide = cree('div', this.scene, 'aide');
    racine.addEventListener('pointermove', e => { const b = e.target.closest?.('button[data-k]'); if (b && (e.movementX || e.movementY)) jeu.fin.choix = +b.dataset.k; });
    racine.addEventListener('click', e => { const b = e.target.closest?.('button[data-k]'); if (b) { jeu.fin.choix = +b.dataset.k; jeu.fin.valide(); } });
  }
  pastille(parent, classe, clic = null) { const e = cree('button', parent, 'pastille ' + classe), i = cree('i', e), s = cree('span', e); e.tabIndex = -1; e.hidden = true; if (clic) e.addEventListener('click', () => { if (!e.disabled) clic(); }); e.dit = (t, humeur = 0, geste = false) => { if (e.hidden !== !t) e.hidden = !t; if (s.textContent !== t) s.textContent = t; i.className = humeur > 0 ? 'bien' : humeur < 0 ? 'mal' : 'attend'; if (e.disabled === geste) e.disabled = !geste; }; return e; }

  /** Une image. t : l'heure. Les textes et les petits dessins ne sont refaits qu'une douzaine de fois par seconde. */
  rafraichit(t) {
    const { j } = this, { fin, moi } = j, rideau = fin.rideau;
    if (rideau !== this.rideau) { this.rideau = rideau; this.feuille.style.visibility = rideau > 0 ? 'visible' : 'hidden'; this.feuille.style.transform = `translateY(${-100 * (1 - rideau) ** 2}%)`; }
    const voit = j.affichage && rideau < 1; if (this.route.hidden === voit) this.route.hidden = !voit;
    if (voit) {
      const a = moi.ageLieu < 5.5 && moi.lieu ? Math.min(borne(moi.ageLieu / 0.5, 0, 1), borne((5.5 - moi.ageLieu) / 0.8, 0, 1)) : 0;
      if (a !== this.a) { this.a = a; this.lieu.style.opacity = a; this.lieu.style.transform = `translateY(calc(${(1 - a) * 14} * var(--u)))`; }
      if (this.lieuNom.textContent !== moi.lieu) this.lieuNom.textContent = moi.lieu;
      if (t - this.quand > 0.08 || t < this.quand) { this.quand = t; this.compteurs(); }
    }
    if (fin.version !== this.version) { this.version = fin.version; this.pages(); }
    if (fin.choix !== this.choix) { this.choix = fin.choix; this.marque(); }
    if (rideau > 0 && !fin.affiche && this.barre) this.barre.style.width = fin.tirage * 100 + '%';
  }
  compteurs() {
    const { j } = this, { moi, pilote, fin, monde } = j, I = moi.ile;
    this.watts.dit(String(Math.round(moi.watts))); this.kmh.dit(nombre(moi.V * 3.6, 1)); this.cadence.dit(String(Math.round(moi.cadence)));
    const l = pilote.ligne(); this.lien.dit(l.texte, l.humeur, l.geste);
    this.click.dit(j.proposeClick() ? 'Relier le Zwift Click' : '', 0, true);
    this.pile.dit(j.pile >= 0 && j.pile < 0.2 ? `Batterie à ${Math.round(j.pile * 100)} % : branche l'ordinateur` : '', -1);
    const p = I.pente(moi.S) * 100, x = I.a(moi.S); this.pente.dit(`${p < -0.05 ? '-' : ''}${nombre(Math.abs(p), 1)} %`); this.altitude.dit(`${Math.round(x[2])} m`);
    this.km.dit(`${nombre(moi.roule / 1000, 1)} km`); this.temps.dit(duree(Math.min(moi.chrono, 359999))); this.monte.dit(`${Math.round(moi.monte)} m grimpés`); this.is.dit(`${Math.round(j.is)} i/s`);
    if (this.tour++ % 2) this.dessineProfil(I, moi.S); else this.dessineCarte(I, moi, monde);
    const aide = j.pause || moi.chrono < 14; this.touches.hidden = !aide;
    if (aide) { const t = `${pilote.main ? 'Haut / Bas : vitesses     B : boîte automatique' : 'Haut / Bas : watts'}${l.geste ? '     R : home trainer' : ''}     C : caméra     N : lieu suivant     P : cycliste     H : affichage     F : plein écran     Espace : pause     Échap : terminer`; if (this.touches.textContent !== t) this.touches.textContent = t; }
    this.pause.hidden = !j.pause;
    const part = fin.page === ROUTE && (j.journal.vide || j.repart) && !j.pause; this.invite.hidden = !part;
    if (part) { const h = j.habitue(), t = h ? 'Entrée pour relier ton home trainer' : pilote.attend || pilote.main ? 'Pédale pour partir' : 'Flèche Haut pour partir'; if (this.inviteMot.textContent !== t) { this.inviteMot.textContent = t; this.invite.classList.toggle('geste', h); } }
  }
  dessineProfil(I, S) {
    const g = this.profil.pret(), N = 72, L = 282, bas = 78, H = 52, Z = Array.from({ length: N + 1 }, (_, k) => I.a(S - 150 + 1200 * k / N)[2]), lo = Math.min(...Z), e = Math.max(Math.max(...Z) - lo, 30), y = k => bas - (0.10 + 0.90 * (Z[k] - lo) / e) * H;
    for (let k = 0; k < N; ++k) { g.globalAlpha = k < 9 ? 0.45 : 1; g.fillStyle = teinte((Z[k + 1] - Z[k]) / (1200 / N)); const a = L * k / N, b = L * (k + 1) / N + (k < 8 ? 0 : 0.4); g.beginPath(); g.moveTo(a, bas); g.lineTo(a, y(k)); g.lineTo(b, y(k + 1)); g.lineTo(b, bas); g.fill(); }
    const x = L * 9 / N; g.globalAlpha = 0.72; g.fillStyle = C.creme; g.fillRect(x - 1, 12, 2, bas - 12); g.globalAlpha = 1; disque(g, x, y(9), 6.5, C.creme); disque(g, x, y(9), 4, C.orange);
  }
  dessineCarte(I, moi, monde) {
    const g = this.carte.pret(), k = 72 / 1330, X = p => 93 + p[0] * k, Y = p => 84 + p[1] * k;
    if (!this.trace) { this.cote = new Path2D(); for (let i = 0; i < 90; ++i) { const a = i * Math.PI / 45, r = I.rayon(a); this.cote.lineTo(X([Math.cos(a) * r]), Y([0, Math.sin(a) * r])); } this.cote.closePath(); this.trace = new Path2D(); for (let i = 0; i < I.n; i += 6) { const p = I.pt(i); this.trace.lineTo(X(p), Y(p)); } this.trace.closePath(); }
    g.globalAlpha = 0.55; g.fillStyle = C.avocat; g.fill(this.cote); g.globalAlpha = 1; g.strokeStyle = C.creme; g.lineWidth = 3.2; g.lineJoin = 'round'; g.stroke(this.trace);
    for (const c of monde?.croises ?? []) { const p = I.a(c.S); disque(g, X(p), Y(p), 3.2, C.moutarde); }
    const p = I.a(moi.S); disque(g, X(p), Y(p), 6.5, C.creme); disque(g, X(p), Y(p), 4.5, C.orange);
  }

  // ---------------------------------------------------------------- Les pages
  bouton(k, l, nuit) {
    const { fin } = this.j, b = fin.boutons[k], t = fin.mot(b), e = cree('button', null, `bouton ${b} ${nuit ? 'nuit' : ''}`, t); e.dataset.k = k; e.tabIndex = -1; met(e, { t: Math.min(20, 20 * (l - 30) / Math.max(1, large(t, 20))) }); return e;
  }
  marque() { const { choix } = this.j.fin; for (const b of this.racine.querySelectorAll('button[data-k]')) b.classList.toggle('choisi', +b.dataset.k === choix); }
  pages() {
    const { fin } = this.j, q = fin.page === QUESTION || fin.page === RETROUVEE;
    if (q) this.dessineQuestion(); this.question.classList.toggle('la', q); if (!q) this.question.querySelectorAll('button').forEach(b => delete b.dataset.k);
    if (fin.clos) this.dessineFeuille(); else this.recit.querySelectorAll('button').forEach(b => delete b.dataset.k); // sous le rideau qui se lève, plus rien ne répond
    this.marque();
  }
  dessineQuestion() {
    const { j } = this, { fin, moi } = j, e = this.question, perdue = fin.page === RETROUVEE, neuve = !perdue && j.journal.vide, s = j.retrouvee; e.textContent = '';
    const titre = perdue ? 'Ta sortie est gardée' : neuve ? 'Tu pars déjà ?' : "On s'arrête là ?"; mot(e, 165, 14, Math.min(30, 30 * 290 / large(titre, 30)), { a: 0.5, texte: titre }); met(cree('i', e, 'bandes'), { x: 24, y: 60, l: 282, h: 7 });
    let y = 84;
    if (!neuve) {
      [[`${nombre((perdue ? s.metres : moi.roule) / 1000, 1)} km`, 'roulés'], [duree(perdue ? s.chrono : moi.chrono), 'en selle'], [`${nombre(perdue ? s.monte : moi.monte, 0)} m`, 'grimpés']].forEach(([v, l], k) => { const x = 330 * (0.19 + 0.31 * k); mot(e, x, y - 4, 20, { a: 0.5, texte: v }); mot(e, x, y + 23, 14, { a: 0.5, c: 'doux', texte: l }); });
      y += 58;
    }
    fin.boutons.forEach((_, k) => { const b = this.bouton(k, 282, true); met(b, { x: 24, y: y + k * 52, l: 282, h: 42 }); e.append(b); });
    const h = y + fin.boutons.length * 52 + 36; met(e, { h }); mot(e, 165, h - 29, 14, { a: 0.5, c: 'doux', texte: perdue ? 'Flèches : choisir     Entrée : valider' : fin.pied ? 'Pédale pour repartir' : 'Entrée : choisir     Échap : fermer' });
  }
  dessineFeuille() {
    const { j } = this, { fin } = j, e = this.recit, T = this.tirages; e.textContent = T.textContent = ''; this.barre = null;
    const image = (t, classe, x, y, l, h, angle) => { const a = met(cree('a', T, 'tirage ' + classe), { x, y, l, h, angle }); a.href = t.url; a.download = `${fin.nom || 'Massif'} ${t.nom}`; a.title = 'Garder cette image'; a.tabIndex = -1; const i = cree('img', a); i.src = t.url; i.alt = ''; i.draggable = false; };
    if (fin.affiche) image(fin.affiche, 'grand', 218, 286, 376, 470, -3);
    else { const a = met(cree('div', T, 'tirage grand vide'), { x: 218, y: 286, l: 376, h: 470, angle: -3 }), b = cree('div', a, 'droit'); mot(b, 188, 209, 22, { a: 0.5, c: 'cacao', texte: 'Je développe tes photos' }); met(cree('i', b, 'bandes pale'), { x: 68, y: 249, l: 240, h: 10 }); this.barre = cree('i', met(cree('div', b, 'barre'), { x: 68, y: 249, l: 240, h: 10 }), 'bandes'); }
    fin.tirages.forEach((t, k) => image(t, 'petit', 60 + 146 * k, 606 + (k % 2 ? 0 : 10), 122, 151, [4, -5, 3][k]));
    if (fin.page === STRAVA) this.dessineStrava(e); else this.dessineBilan(e);
    this.aide.textContent = `Flèches : choisir     Entrée : valider${fin.page === STRAVA ? '     Échap : retour' : fin.facteur.etape === strava.EN_LIGNE ? '' : '     Échap : reprendre la route'}`;
  }
  dessineBilan(e) {
    const { fin, journal } = this.j, b = fin.bilan; mot(e, 0, 0, 60, { texte: 'Belle sortie !' }); met(cree('i', e, 'bandes'), { x: 0, y: 84, l: 660, h: 10 }); mot(e, 0, 106, 25, { texte: fin.titre }); mot(e, 0, 140, 17, { c: 'doux', texte: fin.quand });
    [[nombre(b.km, 1), 'km', 'distance'], [duree(b.roule), '', 'en selle'], [nombre(b.monte, 0), 'm', 'grimpés'], [nombre(b.watts, 0), 'W', 'de moyenne'], [nombre(b.kmh, 1), 'km/h', 'de moyenne'], [nombre(b.kcal, 0), 'kcal', 'brûlées']].forEach(([v, u, l], k) => {
      const x = 220 * (k % 3), y = 176 + 88 * Math.floor(k / 3), m = mot(e, x, y, 44, { c: 'rouille', texte: v }); mot(e, 6, y + 22, 20, { sur: m, c: 'cacao', texte: u }); mot(e, x, y + 55, 16.5, { c: 'doux', texte: l });
    });
    const r = met(cree('div', e, 'carte releve'), { x: 0, y: 366, l: 660, h: 116 }), t = toile(r, 16, 11, 628, 91); relief(t.pret(), journal.points, 0, 3, 628, 88, C.creme);
    this.rangees(e, 502);
  }
  /** Les boutons du bas de page : le premier en grand, les autres côte à côte ; et la remarque éventuelle. */
  rangees(e, y) {
    const { fin } = this.j, L = fin.boutons, grand = L.length && !['fichiers', 'encore', 'retour'].includes(L[0]); let k = 0;
    if (fin.dit) { mot(e, 0, y - 2, Math.min(19, 19 * 660 / large(fin.dit, 19)), { c: 'rouille', texte: fin.dit }); y += 30; }
    if (grand) { e.append(met(this.bouton(0, 660), { x: 0, y, l: 660, h: 50 })); y += 62; k = 1; }
    const n = L.length - k, l = (660 - 12 * (n - 1)) / n; for (let i = 0; i < n; ++i) e.append(met(this.bouton(k + i, l), { x: i * (l + 12), y, l, h: 42 }));
  }
  dessineStrava(e) {
    const { fin } = this.j, f = fin.facteur, tard = fin.direct && f.etape === strava.EN_LIGNE; mot(e, 0, 0, 46, { texte: tard ? f.deja ? 'Elle y était déjà' : "C'est en ligne !" : 'Partager sur Strava' }); met(cree('i', e, 'bandes'), { x: 0, y: 68, l: 660, h: 10 });
    const b = cree('div', e, 'texte'), p = (t, taille, apres = 0, c = '') => { if (t) met(cree('p', b, c, soude(t)), { t: taille, apres }); }, h = t => cree('h2', b, '', t);
    const pas = (n, t, etat = '', fait = false) => { const d = cree('div', b, 'pas' + (fait ? ' fait' : '')); cree('b', d, '', n); met(cree('p', d, '', soude(t)), { t: 21.5, apres: 0 }); if (etat) cree('em', d, '', etat); };
    const attente = t => { p(t, 26); cree('i', b, 'bandes attente'); };
    if (fin.aLaMain) {
      pas(1, "Dans la page de Strava qui vient de s'ouvrir, choisis le fichier seance.tcx : il est dans tes téléchargements."); pas(2, 'Écris le titre qui te plaît et colle la description : elle est déjà copiée.'); pas(3, "Une fois la sortie enregistrée, modifie-la et glisse l'affiche et les photos tout en bas, dans le cadre « Support ».");
      p(fin.texte(), 16.5, 0, 'doux copie');
    } else if (!fin.direct && !strava.CHEZ_LUI) {
      p("Massif te donne le fichier de ta sortie, ouvre la page d'envoi de Strava et copie la description. Tu déposes le fichier. Rien à régler.", 24, 18);
      p("Tu glisses ensuite toi-même l'affiche et les photos : Strava ne les accepte pas autrement.", 21.5, 18);
      p("L'envoi direct demande une clé secrète. Par prudence, il n'existe que dans la version à lancer sur ton ordinateur.", 17, 0, 'doux');
    } else if (!fin.direct) {
      h('Envoi direct'); p('Massif envoie la sortie tout seul, avec son titre et sa description. À régler une seule fois : il faut un abonnement Strava et cinq minutes.', 21.5, 16);
      h('À la main'); p("Massif te donne le fichier de ta sortie, ouvre la page d'envoi de Strava et copie la description. Tu déposes le fichier. Rien à régler.", 21.5, 16);
      p("Dans les deux cas, tu glisses toi-même l'affiche et les photos : Strava ne les accepte pas autrement.", 17, 0, 'doux');
    } else switch (f.etape) {
      case strava.CLES:
        pas(1, `Ouvre la page de Strava et crée ton application. Domaine de rappel : ${location.hostname}. Le reste est libre.`); pas(2, 'Copie le Client ID, reviens ici, puis Coller.', f.cles.numero ? 'Reçu : ' + f.cles.numero : 'Pas encore reçu', !!f.cles.numero);
        pas(3, 'Copie le Client Secret, reviens ici, puis Coller.', f.cles.secret ? 'Reçu, et gardé dans ce navigateur' : 'Pas encore reçu', !!f.cles.secret); p("Ces clés sont à toi : elles restent dans ce navigateur et ne servent qu'à envoyer tes sorties. Ne les montre à personne, et ne les colle pas sur un ordinateur partagé.", 17, 0, 'doux'); break;
      case strava.COMPTE: p("Tes clés sont prêtes. Il reste à donner ton accord à Strava, dans sa fenêtre. Laisse coché l'envoi d'activités.", 24, 10); p(f.pourquoi, 21, 0, 'rouille'); break;
      case strava.NAVIGATEUR: attente("J'attends ton accord dans la fenêtre de Strava."); break;
      case strava.PRET: { const c = cree('div', b, 'message'); met(cree('p', c, '', fin.titre), { t: 26, apres: 6 }); met(cree('p', c, '', fin.texte()), { t: Math.min(19, 19 * 620 / Math.max(...fin.texte().split('\n').map(l => large(l, 19)))), apres: 0 }); p("Elle partira comme sortie virtuelle, visible selon tes réglages Strava. Sa trace est posée sur Swains, un atoll du Pacifique qui a la taille de notre île. L'affiche et les photos s'ajoutent juste après.", 18, 0, 'doux'); break; }
      case strava.ENVOI: attente("La sortie s'en va…"); break; case strava.ATTENTE: attente('Strava prépare ta sortie…'); break;
      case strava.EN_LIGNE: p(f.deja ? "Strava avait déjà cette sortie : rien n'a été envoyé en double." : 'Ta sortie est sur Strava, avec son titre et sa description.', 25, 12); if (fin.boutons.includes('photos')) { p("Il reste l'affiche et les photos, que Strava n'accepte que de ta main :", 22, 10); pas(1, 'Le bouton télécharge les images, puis il ouvre la page de ta sortie.'); pas(2, 'Glisse-les tout en bas de cette page, dans le cadre « Support ». La première sera la couverture.'); pas(3, 'Enregistre, en haut de la page.'); }
        else p("Il reste à y ajouter l'affiche et les photos : « Télécharger la sortie » te les donne.", 22); break;
      case strava.ECHEC: p(f.pourquoi, 26, 12, 'rouille'); p(fin.sauve ? "Ta sortie est gardée, rien n'est perdu." : 'Télécharge-la avant de partir : ce navigateur ne peut pas la garder.', 22); break;
      default: p('Un instant…', 26);
    }
    this.rangees(e, 502);
  }
}
