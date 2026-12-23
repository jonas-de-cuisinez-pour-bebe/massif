// Massif dans le navigateur. Prépare l'île derrière l'affiche, puis fait tourner la sortie : home trainer, cycliste, pages, dessin, clavier. Portage de AMsfRider::Tick, de Doze et des touches.
import { Rendu } from './rendu/rendu.js';
import { Finesse } from './rendu/finesse.js';
import { charge, paquet } from './charge.js';
import { Monde } from './monde.js';
import { Coureur } from './cycliste.js';
import { HomeTrainer, PRET } from './bluetooth.js';
import { Pilote } from './pilote.js';
import { Affiche } from './affiche.js';
import { Ecran } from './ecran.js';
import { Fin, ROUTE, RETROUVEE } from './fin.js';
import { garde, Memoire } from './garde.js';
import { police } from './dessin.js';
import { PIED_A_TERRE } from './arret.js';
import { horloge, plus, moins, norme, versBut } from './outils.js';

const ici = id => document.getElementById(id), Q = new URLSearchParams(location.search), attend = s => new Promise(r => setTimeout(r, s * 1000));
const CHANTIER = ["L'île sort de la mer", "Le marché s'installe", 'On plante les cocotiers', 'Les habitants arrivent sur la plage'];
const CHARGE = 0, LEVE = 1, JOUE = 2, SORT = 3, DEHORS = 4, PANNE = 5; // l'affiche est devant ; elle se lève ; en selle ; elle redescend ; à bientôt ; rien ne va plus

class Jeu {
  garde = garde; memoire = new Memoire(); affichage = true; pause = false; retrouvee = null; pile = -1; is = 0; notes = [];
  etat = CHARGE; voile = 1; but = 0; avant = 0; tours = 0; saut = true; encore = 3; // but : où doit arriver la route de l'affiche ; encore : images à dessiner avant de souffler, quand rien ne bouge
  selle = false; vues = 0; calme = 0; souris = 0; nis = 0; tis = 0; discret = Q.has('discret'); // déjà monté en selle ; demandes de caméra du Zwift Click ; secondes sans bouger ; discret : aucune page ne s'ouvre, pour les essais

  constructor() {
    this.affiche = new Affiche(ici('affiche')); this.mesure(); requestAnimationFrame(this.image);
    addEventListener('resize', () => this.mesure()); addEventListener('keydown', e => this.touche(e)); addEventListener('paste', e => this.fin?.colle(e.clipboardData?.getData('text') ?? ''));
    addEventListener('pointermove', e => { if (e.movementX || e.movementY) this.souris = this.avant; }); addEventListener('pointerdown', () => { this.souris = this.avant; if (this.etat === DEHORS) this.revient(); else if (this.etat === PANNE) location.reload(); });
    addEventListener('contextmenu', e => e.preventDefault());
    document.addEventListener('visibilitychange', () => { if (document.hidden) this.range(); this.battement(document.hidden); this.verrou = null; });
    addEventListener('pagehide', () => { this.range(); this.trainer?.part(); });
    navigator.getBattery?.().then(b => { const lit = () => { this.pile = b.charging ? -1 : b.level; }; lit(); b.addEventListener('levelchange', lit); b.addEventListener('chargingchange', lit); }, () => {});
    this.prepare();
  }
  note(t) { this.notes.push(`${horloge.t().toFixed(1)} ${t}`); if (this.notes.length > 500) this.notes.shift(); }
  mesure() {
    this.ratio = devicePixelRatio; const l = innerWidth, h = innerHeight; if (this.etat !== JOUE) { this.affiche.taille(l, h, this.ratio); this.affiche.dessine(this.avant, this.voile); }
    this.rendu?.taille(l, h, this.ratio); this.finesse?.accorde(); if (this.ecran) this.ecran.version = -1; this.saut = true; this.encore = 3;
  }

  // ---------------------------------------------------------------- L'ouverture
  async prepare() {
    const a = this.affiche, image = () => new Promise(requestAnimationFrame), debut = performance.now(); await police;
    let rendu, d;
    try { rendu = this.rendu = new Rendu(ici('toile')); } catch (e) { this.tombe("Ce navigateur ne sait pas dessiner l'île : ouvre Massif dans Chrome", e); return; }
    ici('toile').addEventListener('webglcontextlost', e => { e.preventDefault(); this.range(); this.tombe('La carte graphique a décroché. Ta sortie est gardée : appuie sur Entrée', e); });
    rendu.taille(innerWidth, innerHeight, this.ratio); this.finesse = new Finesse(rendu);
    const elle = garde.lit('elle') === true, Mo = x => Math.round(x / 1e6);
    try { d = await charge(elle ? 'elle' : 'lui', (part, r, t) => { this.but = part * 0.62; if (performance.now() - debut > 2500) a.texte = `L'île traverse l'océan : ${Mo(r)} Mo sur ${Mo(t)}`; }); }
    catch (e) { this.tombe("L'île n'est pas arrivée : vérifie le réseau, puis appuie sur Entrée", e); return; }
    const { penchePied, pencheElan } = d.ile.meta, monde = this.monde = new Monde(d);
    await monde.fabrique(rendu, async n => { a.texte = CHANTIER[n]; this.but = 0.66 + 0.05 * n; await image(); await image(); });
    const moi = this.moi = new Coureur(monde.ile, penchePied, pencheElan); moi.elle = elle;
    // Reconnaissance : une image à chacun de vingt endroits, cachée derrière l'affiche, pour que la carte graphique ait déjà tout dessiné une fois.
    a.texte = 'On gonfle les pneus';
    for (let k = 0; k < 20; ++k) { moi.vaA((0.9 + k * 0.75) % 15); this.peint(0, true); this.but = 0.84 + 0.007 * k; await image(); }
    this.chronometre(); moi.enPlace(); moi.ageLieu = 100;
    const essai = +Q.get('trainer') || 0, pauses = (Q.get('pauses') ?? '').split(':').map(Number).filter(p => p > 0);
    this.trainer = new HomeTrainer({ t: horloge.t, connu: garde.lit('trainer')?.id, fantome: essai ? { watts: essai, pauses } : null }); this.pilote = new Pilote(monde.ile, this.trainer, garde);
    this.fin = new Fin(this); this.ecran = new Ecran(ici('ecran'), this);
    const r = this.memoire.lit(); if (r && !essai) this.retrouvee = { ...r, fraiche: Date.now() - r.quand < 6 * 3600e3 };
    this.note(`prêt en ${((performance.now() - debut) / 1000).toFixed(1)} s`); a.texte = 'En selle !'; this.but = 1; await attend(1.1);
    this.leve();
    paquet(elle ? 'lui' : 'elle').then(p => { this.autre = [elle ? 'lui' : 'elle', p]; }, () => {}); // l'autre cycliste, pour la touche P
  }
  /** Ce que coûte une image à dix endroits de l'île : de là vient la netteté du départ. Toujours quatre images d'avance : une à la fois, la carte graphique se rendort entre deux et paraît deux fois trop lente. */
  chronometre() {
    const { moi, rendu, finesse } = this, C = [], T = () => performance.now(), debut = T(), quatre = () => { for (let k = 0; k < 4; ++k) { ++this.tours; this.peint(1 / 60, true); } rendu.attend(); };
    moi.vaA(1.95); rendu.attend(); do quatre(); while (T() - debut < 250); // le temps qu'elle prenne son élan
    for (let k = 0; k < 10 && T() - debut < 1500; ++k) { moi.vaA((0.6 + k * 1.5) % 15); this.peint(1 / 60, true); rendu.attend(); const t = T(); quatre(); C.push((T() - t) / 4000); }
    finesse.etalonne(C); this.note(`netteté ${finesse.valeur}, ${(finesse.cout(finesse.valeur) * 1000).toFixed(1)} ms par image`);
  }
  tombe(texte, e) { console.error(e); this.etat = PANNE; this.voile = 1; this.affiche.toile.hidden = false; this.affiche.texte = texte; this.affiche.taille(innerWidth, innerHeight, this.ratio); }
  /** L'affiche se lève sur la route immobile. */
  leve() { this.saut = true; this.peint(0, true); this.ecran.rafraichit(this.avant); if (this.retrouvee) this.fin.tourne(RETROUVEE); this.etat = LEVE; }
  /** Un onglet ne se ferme pas tout seul : l'affiche redescend et tout s'arrête. */
  quitte() {
    this.range(); this.trainer.part(); this.veille(false); if (document.fullscreenElement) document.exitFullscreen();
    this.etat = SORT; this.but = 1; this.affiche.toile.hidden = false; this.affiche.texte = "À bientôt ! Ferme l'onglet, ou appuie sur une touche pour repartir"; this.affiche.taille(innerWidth, innerHeight, this.ratio);
  }
  revient() { this.fin.renouvelle(); this.fin.rideau = 0; this.calme = 0; this.affiche.texte = 'En selle !'; this.leve(); }
  accueil(t, dt) {
    const a = this.affiche; a.montre = versBut(a.montre, this.but, dt, 7);
    if (this.etat === LEVE) { this.voile = Math.max(0, this.voile - Math.min(dt, 0.05) / 1.6); if (!this.voile) { this.etat = JOUE; a.toile.hidden = true; return; } }
    if (this.etat === SORT) { this.voile = Math.min(1, this.voile + Math.min(dt, 0.05)); if (this.voile === 1) this.etat = DEHORS; }
    else if (this.etat === DEHORS) return;
    a.dessine(t, this.voile);
  }

  // ---------------------------------------------------------------- Une image
  image = ms => {
    if (this.glace) return; requestAnimationFrame(this.image);
    const t = ms / 1000, reel = t - this.avant; if (reel < 0.012) return; // écran très rapide : une image sur deux suffit
    this.avant = t; if (devicePixelRatio !== this.ratio) this.mesure();
    if (this.etat !== JOUE) { this.accueil(t, Math.min(reel, 0.1)); return; }
    const { finesse, fin } = this; this.avance(reel);
    const { corps } = this.moi, sage = this.calme > 40 && this.tours % 2 === 1, plat = this.pause && corps.etat !== PIED_A_TERRE; ++this.tours;
    if (this.etat === JOUE && fin.rideau < 1 && !sage && !(plat && this.encore <= 0)) {
      this.peint(this.calme > 40 ? reel * 2 : reel, this.pause); --this.encore;
      if (this.calme < 40 && !plat) finesse.image(reel);
    }
    this.ecran.rafraichit(t);
    this.nis++; this.tis += reel; if (this.tis > 0.5) { this.is = this.nis / this.tis; this.nis = this.tis = 0; this.veille(this.calme < 240); document.body.classList.toggle('cache-souris', fin.page === ROUTE && t - this.souris > 2.5); if (this.autre && (this.moi.V === 0 || this.voulu)) { this.monde.cycliste(...this.autre); this.autre = null; } }
  };
  /** La route vue par la caméra du moment. */
  peint(dt, fige) {
    const { moi, monde, rendu } = this, { oeil } = rendu, f = moi.filme(), n = this.tours, saut = this.saut || norme(moins(f.a, oeil.p)) > 6; this.saut = false;
    const refait = i => saut || !i || (i === 1 ? n % 2 === 0 : n % 4 === 1); // les ombres du premier plan à chaque image, les autres à tour de rôle
    oeil.vise(f.a, f.q, f.champ, rendu.l / rendu.h); monde.vit(Math.min(dt, 0.1), fige, f.a); monde.joueur(moi.place(), moi.roues, moi.elle);
    rendu.ombres.forEach((o, i) => { if (refait(i)) o.place(plus(f.a, oeil.d, [9, 30, 100][i])); });
    monde.choisit(plus(f.a, oeil.d, 9), refait, 1); rendu.dessine({ refait });
  }
  /** Le temps passe, avec ou sans dessin. */
  avance(reel) { for (let r = Math.min(reel, 2); r > 1e-6 && this.etat === JOUE; r -= 0.1) this.pas(Math.min(r, 0.1)); }
  pas(dt) {
    const { moi, pilote, fin } = this, derriere = fin.clos && fin.rideau >= 1; // derrière le rideau du bilan, plus rien ne bouge
    pilote.pas(dt, moi.S, moi.V, this.pause || fin.clos);
    if (pilote.main && !this.selle && !fin.clos) { this.selle = true; fin.retient(); fin.commence(); } // la sortie commence au premier coup de pédale, jamais sous un bilan ouvert
    if (pilote.vues !== this.vues) { this.vues = pilote.vues; this.changeVue(); }
    if (!this.pause && !derriere) moi.avance(dt, pilote, this.journal, fin.clos); else if (this.pause && !this.journal.vide && !fin.clos) this.journal.pas(dt, false, false, moi.ici(pilote));
    if (derriere) moi.V = 0; if (moi.V > 0) this.repart = false;
    fin.pas(dt);
    const immobile = (moi.corps.immobile || this.pause || fin.clos) && !pilote.pousse; this.calme = immobile ? this.calme + dt : 0;
    if (!this.pause || moi.corps.etat === PIED_A_TERRE) moi.patiente(dt);
  }
  /** Onglet caché : le navigateur ne demande plus d'images. Une petite horloge à part fait continuer la sortie, sans rien dessiner. */
  battement(cache) {
    this.horloge ??= (() => { const w = new Worker(URL.createObjectURL(new Blob(['let i=0;onmessage=e=>{clearInterval(i);if(e.data)i=setInterval(()=>postMessage(0),100)}']))); w.onmessage = () => { if (!document.hidden || this.etat !== JOUE) return; const t = performance.now() / 1000; this.avance(t - this.avant); this.avant = t; }; return w; })();
    this.horloge.postMessage(cache);
  }
  /** L'écran reste allumé pendant la sortie ; quatre minutes sans bouger, et il a le droit de s'éteindre. */
  async veille(allume) {
    if (allume === !!this.verrou || this.demande || !navigator.wakeLock || document.hidden) return;
    if (!allume) { this.verrou.release(); this.verrou = null; return; }
    this.demande = true; try { this.verrou = await navigator.wakeLock.request('screen'); } catch { this.verrou = null; } this.demande = false;
  }
  range() { if (!this.fin) return; if (!this.fin.clos) this.fin.retient(); this.pilote.retient(); }

  // ---------------------------------------------------------------- Ce que demandent les pages
  imageSuivante() { return new Promise(requestAnimationFrame); }
  /** Une page web, dans un nouvel onglet. Le navigateur ne l'accepte qu'après un clic ou une touche : un bouton du Zwift Click ne lui suffit pas, alors on le dit. Rend faux s'il n'a pas voulu. */
  ouvre(url) {
    if (navigator.userActivation?.isActive === false) { this.fin.dit = "Le navigateur n'ouvre une page que sur un clic ou la touche Entrée."; return false; }
    this.note('ouvre ' + url); if (!this.discret) window.open(url, '_blank', 'noopener'); return true;
  }
  /** Un clic ou la touche R : le home trainer d'abord, les boutons du Zwift Click ensuite. */
  relie() { if (this.pilote.ligne().geste) this.trainer.choisit(); else if (this.proposeClick()) this.trainer.choisitClick(); }
  /** Il a déjà roulé avec un home trainer : au départ, on lui propose d'abord de le relier. Le navigateur veut un geste à chaque ouverture de la page. */
  habitue() { return this.fin.page === ROUTE && this.pilote.ami && !this.pilote.main && this.moi.V === 0 && this.pilote.ligne().geste; }
  proposeClick() { const { trainer: t } = this; return t.etat === PRET && !t.fantome && !t.pods.length && (this.journal.vide || this.pause || this.fin.page !== ROUTE); }
  /** La sortie d'avant la fermeture reprend là où elle s'était arrêtée. */
  reprendSortie() {
    const { moi, retrouvee: r } = this; this.retrouvee = null; this.selle = true; this.fin.commence(); this.journal = r.journal; this.saut = true;
    Object.assign(moi, { roule: r.metres, monte: r.monte, chrono: r.chrono, parti: r.parti, S: r.S, lieu: '' }); this.journal.avant = moi.roule; this.journal.t = Math.max(this.journal.t, (Date.now() - r.parti) / 1000);
    this.fin.reprend(); this.repart = true;
  }

  // ---------------------------------------------------------------- Le clavier
  changeVue() { this.moi.vue = (this.moi.vue + 1) % 4; this.saut = true; this.encore = 3; }
  pleinEcran() { if (document.fullscreenElement) document.exitFullscreen(); else document.documentElement.requestFullscreen({ navigationUI: 'hide' }).then(() => navigator.keyboard?.lock?.(['Escape']), () => {}); }
  touche(e) {
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    const k = e.key.length === 1 ? e.key.toLowerCase() : e.key, { fin, moi, pilote } = this;
    if (/^(Arrow|Tab| |Enter)/.test(k)) e.preventDefault();
    if (e.repeat && !k.startsWith('Arrow')) return;
    if (k === 'f') { this.pleinEcran(); return; }
    if (this.etat === PANNE) { if (k === 'Enter' || k === ' ') location.reload(); return; }
    if (this.etat === DEHORS) { if (!/^(Shift|Caps|Dead|Escape)/.test(k)) this.revient(); return; }
    if (this.etat !== JOUE) return;
    switch (k) {
      case 'ArrowUp': if (fin.clos) fin.choisit(-1); else if (!pilote.change(1)) { moi.but = moi.but < 5 ? Math.max(moi.croisiere, 50) : Math.min(moi.but + 10, 600); moi.croisiere = moi.but; } break; // à l'arrêt, un seul appui suffit pour repartir
      case 'ArrowDown': if (fin.clos) fin.choisit(1); else if (!pilote.change(-1)) { moi.but = moi.but < 35 ? 0 : moi.but - 10; if (moi.but >= 50) moi.croisiere = moi.but; } break;
      case 'ArrowLeft': fin.choisit(-1); break;
      case 'ArrowRight': case 'Tab': fin.choisit(e.shiftKey ? -1 : 1); break;
      case 'Enter': if (this.habitue()) this.relie(); else fin.valide(); break;
      case ' ': if (fin.page !== ROUTE) fin.valide(); else { this.pause = !this.pause; this.encore = 3; } break;
      case 'Escape': fin.echap(); break;
      case 'c': this.changeVue(); break;
      case 'n': if (!fin.clos) { this.journal.ferme(moi.ici(pilote)); moi.suivant(); this.saut = true; this.encore = 3; } break; // un saut n'est pas une route : le fichier de la séance y change de morceau
      case 'p': moi.elle = !moi.elle; this.voulu = true; this.encore = 3; garde.ecrit('elle', moi.elle); break;
      case 'h': this.affichage = !this.affichage; break;
      case 'b': pilote.auto(); break;
      case 'r': this.relie(); break;
      case 'v': if (fin.boutons.includes('coller')) fin.fait('coller'); break;
    }
  }
  /** Pour les essais : l'image s'arrête, le temps de la photographier. */
  gele(oui) { this.glace = oui; if (!oui) { this.avant = performance.now() / 1000; requestAnimationFrame(this.image); } }
  /** Pour les essais : le temps passe d'un coup, sans dessin. */
  accelere(s) { for (let k = Math.round(s * 30); k > 0; --k) { horloge.avance += 1 / 30; this.avance(1 / 30); } }
}
window.massif = new Jeu();
