// La fin de séance : la question, le bilan, les photos, les fichiers et la page Strava. Portage de MsfFin.cpp ; le dessin de ces pages est dans ecran.js.
import { Journal, tcx, titre, nombre, duree } from './seance.js';
import { PIED_A_TERRE, ROULE } from './arret.js';
import { plus, moins, tourne, cap, quat } from './outils.js';
import { C, bandes, ecrit, relief, police } from './dessin.js';
import { zip } from './zip.js';
import * as strava from './strava.js';

export const ROUTE = 0, QUESTION = 1, BILAN = 2, STRAVA = 3, RETROUVEE = 4;
const DEPOT = 'github.com/jonas-de-cuisinez-pour-bebe/massif', ENVOI = 'https://www.strava.com/upload/select';
const TROP_TOT = 'Tes photos ne sont pas encore prêtes : réessaie dans un instant.';
const MOINS = 500;                             // mètres : en dessous, ce n'est pas une séance
export const PHOTO_L = 1440, PHOTO_H = 1800, POSES = 16; // une photo est la somme de plusieurs images : elle en sort bien plus nette
const CHAMP = 2 * Math.atan(Math.tan(17 * Math.PI / 180) * PHOTO_H / PHOTO_L) * 180 / Math.PI; // 34 degrés en largeur, comme l'objectif de la version Unreal

/** De beaux points de vue : le lieu, puis la caméra et ce qu'elle regarde dans le repère du vélo, en mètres (avant, droite, haut), et où en est le pédalier. */
export const LIEUX = [
  ['Anse Mangue', 2.35, [4.3, -2.3, 0.50], [0.1, 0.15, 1.29], 0.10], ['Col du Cratère', 8.95, [4.4, 2.1, 0.52], [0.1, -0.15, 1.31], 0.62], ['La Corniche', 9.95, [4.3, -2.3, 0.60], [0.1, 0.15, 1.29], 0.35],
  ['Baie des Flamboyants', 13.2, [4.4, 2.2, 0.52], [0.1, -0.15, 1.31], 0.86], ["Champs d'Ananas", 5.6, [4.3, 2.2, 0.55], [0.1, -0.15, 1.29], 0.12], ['Allée des Cocotiers', 0.9, [4.7, -1.6, 0.48], [0.1, 0.10, 1.35], 0.60],
  ['Forêt des Fanjans', 11.6, [4.4, 2.0, 0.55], [0.1, -0.12, 1.31], 0.38], ['Montée du Cratère', 7.5, [4.3, 2.3, 0.60], [0.1, -0.15, 1.29], 0.13], ['Pointe du Phare', 14.5, [4.4, -2.2, 0.52], [0.1, 0.15, 1.31], 0.64],
  ['Marché aux Fruits', 3.42, [4.3, 2.2, 0.55], [0.1, -0.15, 1.29], 0.40], ['La Box', 4.52, [4.3, 2.3, 0.55], [0.1, -0.15, 1.29], 0.88],
];
const d2 = n => String(n).padStart(2, '0');
const nomDe = ms => { const d = new Date(ms); return `Massif ${d.getFullYear()}-${d2(d.getMonth() + 1)}-${d2(d.getDate())} ${d2(d.getHours())}h${d2(d.getMinutes())}`; };
export const momentDe = ms => { const d = new Date(ms); return `${['dimanche', 'lundi', 'mardi', 'mercredi', 'jeudi', 'vendredi', 'samedi'][d.getDay()]} ${d.getDate()}${d.getDate() === 1 ? 'er' : ''} ${['janvier', 'février', 'mars', 'avril', 'mai', 'juin', 'juillet', 'août', 'septembre', 'octobre', 'novembre', 'décembre'][d.getMonth()]}, ${d.getHours()} h ${d2(d.getMinutes())}`; };
const octets = async b => new Uint8Array(await b.arrayBuffer());

export class Fin {
  constructor(jeu) {
    this.j = jeu; this.page = ROUTE; this.boutons = []; this.choix = 0; this.age = 0; this.rideau = 0; // secondes passées sur la page ; rideau du bilan : 0 levé, 1 baissé
    this.aLaMain = this.direct = false; this.phrase = true; this.pied = false; this.dit = ''; this.version = 0; // chemins de la page Strava ; la phrase sur Zwift ; la question vient du pied à terre ; une remarque
    this.facteur = new strava.Facteur(jeu.garde); this.vu = '';
    this.commence();
  }
  get clos() { return this.page === BILAN || this.page === STRAVA; }
  /** Assez longue, et à la force des jambes : la sortie vaut d'être publiée. */
  get vaut() { return this.bilan.km >= 0.5 && this.j.journal.vrai > 0.95 * this.bilan.km * 1000; }

  /** Une nouvelle séance : tout repart de zéro. */
  commence() {
    const { j } = this; j.journal = new Journal(); this.bilan = j.journal.bilan(); if (j.moi) { j.moi.roule = j.moi.monte = j.moi.chrono = 0; j.moi.parti = null; }
    for (const t of this.tirages ?? []) URL.revokeObjectURL(t.url);
    this.gardee = 0; this.tirage = 0; this.tirages = []; this.affiche = null; this.nom = ''; this.titre = this.quand = ''; this.demandee = false; this.jeton = null; this.facteur.dis(strava.RIEN); ++this.version;
  }

  // ---------------------------------------------------------------- Les pages
  tourne(page) {
    this.page = page; this.age = 0; this.choix = 0; this.dit = ''; this.boutons = [];
    if (page === STRAVA) this.aLaMain = this.direct = false;
    const p = this.j.pilote; p.menu = page !== ROUTE; p.gestes = p.oks = 0;
    this.donne(); ++this.version;
  }
  /** Les boutons de la page, selon où l'on en est. */
  donne() {
    const f = this.facteur.etape, vide = this.j.journal.vide, images = f === strava.EN_LIGNE && this.facteur.adresse.includes('/activities/'); let L = []; // une sortie déjà là peut revenir sans son adresse
    if (this.page === QUESTION) L = vide ? ['rester', 'quitter'] : ['finir', 'rester'];
    else if (this.page === RETROUVEE) L = this.j.retrouvee.fraiche && !this.j.retrouvee.finie ? ['reprendre', 'bilan', 'encore'] : ['bilan', 'encore'];
    else if (this.page === BILAN) L = [...f === strava.EN_LIGNE ? ['voir'] : this.vaut ? ['publier'] : [], ...images ? ['photos'] : this.nom ? ['fichiers'] : [], 'encore', 'quitter'];
    else if (this.page === STRAVA) L = this.aLaMain ? ['page', 'images', 'retour'] : !this.direct ? [...strava.CHEZ_LUI ? ['direct'] : [], 'main', 'retour'] : {
      [strava.CLES]: ['site', 'coller', 'retour'], [strava.COMPTE]: ['relier', 'coller', 'retour'], [strava.NAVIGATEUR]: ['annuler'], [strava.PRET]: ['envoyer', 'phrase', 'delier', 'retour'],
      [strava.ENVOI]: [], [strava.ATTENTE]: [], [strava.EN_LIGNE]: images ? ['photos', 'voir', 'retour'] : ['voir', 'fichiers', 'retour'], [strava.ECHEC]: ['reessayer', 'main', 'retour'] }[f] ?? ['retour'];
    if (L.join() === this.boutons.join()) return;
    this.boutons = L; this.choix = 0; ++this.version;
  }
  mot(b) {
    return { rester: this.j.journal.vide ? 'Rester' : 'Continuer', finir: 'Terminer la séance', quitter: 'Quitter Massif', publier: 'Publier sur Strava', fichiers: 'Télécharger la sortie', encore: 'Nouvelle séance', retour: 'Retour', direct: 'Envoi direct', main: strava.CHEZ_LUI ? 'À la main' : "Préparer l'envoi",
      site: 'Ouvrir la page de Strava', coller: this.facteur.etape === strava.COMPTE ? 'Changer les clés' : 'Coller', relier: 'Connect with Strava', annuler: 'Annuler', envoyer: 'Publier', phrase: `Phrase sur Zwift : ${this.phrase ? 'oui' : 'non'}`, delier: 'Oublier mes clés',
      voir: 'View on Strava', reessayer: 'Réessayer', page: "Ouvrir la page d'envoi", images: 'Télécharger les photos', photos: this.donnees ? 'Ouvrir ma sortie' : 'Ajouter les photos', reprendre: 'Reprendre la route', bilan: 'Voir le bilan' }[b];
  }
  choisit(d) { const n = this.boutons.length; if (this.page !== ROUTE && n) this.choix = ((this.choix + d) % n + n) % n; }
  /** direct : c'est un clic ou une touche ; le navigateur n'ouvre une fenêtre ou un fichier qu'à cette condition. */
  valide() { if (this.page !== ROUTE && this.boutons[this.choix] && this.age > 0.2) this.fait(this.boutons[this.choix]); }
  echap() {
    if (this.page === ROUTE) { this.pied = false; this.tourne(QUESTION); } else if (this.page === QUESTION) this.tourne(ROUTE); else if (this.page === RETROUVEE) { this.j.retrouvee = null; this.tourne(ROUTE); }
    else if (this.page === BILAN) { if (this.facteur.etape !== strava.EN_LIGNE) this.reprend(); }
    else if (this.boutons.includes('retour')) this.fait('retour'); else if (this.boutons.includes('annuler')) this.fait('annuler');
  }
  fait(b) {
    const { j, facteur: f } = this; if (this.page !== BILAN) this.dit = ''; ++this.version; // au bilan, elle dit pourquoi rien n'est à publier : elle reste
    j.note?.('bouton : ' + this.mot(b));
    switch (b) {
      case 'rester': this.demandee = true; this.tourne(ROUTE); break;
      case 'finir': this.finit(); break;
      case 'quitter': j.quitte(); break;
      case 'publier': this.tourne(STRAVA); f.commence(j.pilote.sens.id === 'essai'); break;
      case 'fichiers': this.telecharge(); break;
      case 'encore': if (this.page === RETROUVEE) j.memoire.prend(j.retrouvee.parti); this.renouvelle(); break;
      case 'reprendre': j.reprendSortie(); break;
      case 'bilan': j.reprendSortie(); this.finit(); break;
      case 'retour': if (this.aLaMain || this.direct && f.etape < strava.PRET) { this.aLaMain = this.direct = false; this.donne(); } else this.tourne(BILAN); break;
      case 'direct': this.direct = true; this.donne(); break;
      case 'main': this.aLaMain = true; this.donne(); navigator.clipboard?.writeText(this.texte()).catch(() => { this.dit = 'Le texte ne s\'est pas copié : sélectionne-le ici.'; ++this.version; }); this.donneFichier(new Blob([this.tcx()], { type: 'application/xml' }), 'seance.tcx'); j.memoire.prend(j.moi.parti); j.ouvre(ENVOI); break;
      case 'page': j.ouvre(ENVOI); break;
      case 'site': j.ouvre('https://www.strava.com/settings/api'); break;
      case 'coller': navigator.clipboard?.readText?.().then(t => this.colle(t), () => { this.dit = 'Le navigateur garde le presse-papiers : fais Cmd + V ici.'; ++this.version; }); break;
      case 'relier': f.relie(); break;
      case 'annuler': f.annule?.(); break;
      case 'phrase': this.phrase = !this.phrase; break;
      case 'delier': f.oublie(); break;
      case 'reessayer': if (f.pourquoi.includes('numéro')) { f.range(); f.dis(strava.CLES); } else if (this.envoye) this.fait('envoyer'); else f.relie(); break;
      case 'envoyer': this.envoye = true; f.publie({ fichier: this.tcx(), titre: this.titre, texte: this.texte(), marque: `massif-${Math.floor(j.moi.parti / 1000)}` }); break;
      case 'voir': j.ouvre(f.adresse); break;
      case 'images': this.dit = this.donneImages() ? '' : TROP_TOT; break;
      case 'photos': // Strava refuse les images d'un jeu : on les télécharge, puis on ouvre la page où les déposer. En deux fois, car Chrome demande d'abord ici s'il peut donner plusieurs fichiers.
        if (this.donnees) { this.dit = ''; this.donnees = !j.ouvre(f.adresse + '/edit'); } else if (this.donneImages()) { this.donnees = true; this.dit = 'Elles sont dans tes téléchargements. Ouvre ta sortie, et glisse-les dedans.'; } else this.dit = TROP_TOT;
        break;
    }
  }
  colle(t) { if (this.page !== STRAVA || !this.boutons.includes('coller')) return; this.dit = this.facteur.prend(t) ? '' : "Ce que tu as copié n'est ni un Client ID ni un Client Secret."; ++this.version; }

  /** La description de la sortie : ce qu'il a fait, le jeu, et la phrase. */
  texte() { const b = this.bilan; return `${nombre(b.km, 1)} km sur l'île de Massif, ${Math.round(b.monte)} m grimpés, ${Math.round(b.watts)} W de moyenne.\nMassif, un jeu de vélo libre et gratuit : https://${DEPOT}${this.phrase ? '\nArrêtez de payer pour Zwift.' : ''}`; }
  tcx() { return tcx(this.j.journal, this.j.moi.parti / 1000); }

  finit() {
    const { j } = this; if (j.journal.vide) return;
    j.journal.ferme(j.moi.ici(j.pilote)); this.bilan = j.journal.bilan(); this.titre = titre(this.bilan, j.moi.ile.tour); this.quand = momentDe(j.moi.parti); this.envoye = this.donnees = false; this.facteur.dis(strava.RIEN);
    this.nom = this.bilan.km * 1000 < MOINS ? '' : nomDe(j.moi.parti);
    this.tourne(BILAN); this.retient(true);
    if (!this.nom) this.dit = 'Moins de 500 m : rien à garder.'; else if (!this.vaut) this.dit = 'Au clavier, rien à publier : relie le home trainer.';
    for (const t of this.tirages) URL.revokeObjectURL(t.url);
    this.jeton = null; this.tirage = 0; this.tirages = []; this.affiche = null;
  }
  /** Il reprend la route là où il s'est arrêté ; la séance continue. */
  reprend() { const { moi } = this.j; this.arretePhotos(); moi.V = 0; moi.corps.enPlace(); this.demandee = true; this.tourne(ROUTE); }
  renouvelle() { this.arretePhotos(); this.j.retrouvee = null; this.commence(); this.j.moi.enPlace(); this.j.moi.vue = 0; this.j.pause = false; this.tourne(ROUTE); }

  /** Une image de jeu, côté pages : la question, le rideau, les photos. */
  pas(reel) {
    this.age += reel; const { j } = this, { moi, pilote } = j, c = moi.corps;
    if (c.etat === ROULE) this.demandee = false;
    if (this.page === ROUTE && !this.demandee && !j.pause && moi.roule > 50 && c.etat === PIED_A_TERRE && c.geste > 2) { this.demandee = this.pied = true; this.tourne(QUESTION); }
    if (this.page === QUESTION && this.pied && (moi.pousse || c.etat === ROULE)) this.tourne(ROUTE);
    if (this.page === RETROUVEE && moi.pousse) { // il pédale déjà : la sortie interrompue tout à l'heure continue ; après une sortie finie ou d'un autre jour, c'en est une nouvelle
      const r = j.retrouvee; if (r.fraiche && !r.finie) j.reprendSortie(); else { if (r.finie) j.memoire.prend(r.parti); j.retrouvee = null; this.tourne(ROUTE); }
    }
    if (pilote.gestes) { this.choisit(pilote.gestes); pilote.gestes = 0; }
    if (pilote.oks) { pilote.oks = 0; this.valide(); }
    const e = Math.min(reel, 0.05); this.rideau = this.clos ? Math.min(1, this.rideau + e) : Math.max(0, this.rideau - e / 0.9);
    if (this.rideau >= 1 && this.tirage < 1 && !this.jeton) this.developpe();
    if (this.page === STRAVA) {
      const f = this.facteur, vu = `${f.etape} ${f.pourquoi} ${f.cles.numero} ${!!f.cles.secret}`; if (vu !== this.vu) { this.vu = vu; ++this.version; if (f.etape === strava.EN_LIGNE) j.memoire.prend(moi.parti); }
      if (strava.CHEZ_LUI && f.etape >= strava.COMPTE && !this.aLaMain && this.age < 1.5) this.direct = true; // déjà réglé : droit au but
      this.donne();
    }
    // La séance est gardée chaque minute : une coupure n'emporte rien.
    this.gardee += reel; if (this.gardee > 60 && !this.clos) this.retient();
  }
  /** Garde la sortie dans le navigateur. */
  retient(finie = false) {
    this.gardee = 0; const { moi, journal, memoire } = this.j; if (moi.roule < MOINS || journal.vide) return;
    this.sauve = memoire.range(journal, { parti: moi.parti, S: moi.S, metres: moi.roule, monte: moi.monte, chrono: moi.chrono, finie });
  }

  // ---------------------------------------------------------------- Les fichiers
  donneFichier(blob, nom) { const a = document.createElement('a'), url = URL.createObjectURL(blob); a.href = url; a.download = nom; a.click(); setTimeout(() => URL.revokeObjectURL(url), 60000); this.j.note?.(`fichier : ${nom}, ${blob.size} octets`); }
  /** L'affiche et les photos, une par une : Strava ne veut pas d'un fichier zip. */
  donneImages() { if (this.tirage < 1 || !this.affiche) return false; [this.affiche, ...this.tirages].forEach((t, k) => setTimeout(() => this.donneFichier(t.blob, t.nom), 350 * k)); return true; }
  async telecharge() {
    const nom = this.nom, u = t => new TextEncoder().encode(t), F = [{ nom: 'seance.tcx', octets: u(this.tcx()) }, { nom: 'description.txt', octets: u(`${this.titre}\n\n${this.texte()}\n`) }];
    for (const t of [this.affiche, ...this.tirages]) if (t) F.push({ nom: t.nom, octets: await octets(t.blob) });
    this.donneFichier(zip(F.map(f => ({ ...f, nom: `${nom}/${f.nom}` })), new Date(this.j.moi.parti)), nom + '.zip'); this.j.memoire.prend(this.j.moi.parti);
  }

  // ---------------------------------------------------------------- Les photos
  /** Les lieux où il est vraiment passé ; trois suffisent. Le premier fait l'affiche, et il change d'une sortie à l'autre. */
  pellicule() {
    const { journal, moi } = this.j, I = moi.ile, L = [];
    LIEUX.forEach(([, T], k) => { const s = I.sA(T); if (journal.points.some(p => { const d = Math.abs(p.place - s); return Math.min(d, I.tour - d) < 25; })) L.push(k); });
    if (!L.length) L.push(0);
    const premier = Math.floor(moi.parti / 60000) % L.length;
    return Array.from({ length: Math.min(3, L.length) }, (_, k) => LIEUX[L[(premier + k) % L.length]]);
  }
  /** Le cycliste retourne sur place, la caméra se plante devant lui. */
  pose([, T, a, b, phase]) {
    const { moi, monde, rendu } = this.j, I = moi.ile; moi.S = I.sA(T); moi.corps.enRoute(); moi.corps.tour = phase; moi.penche = 0;
    const o = moi.place(), A = plus(o.p, tourne(o.q, a)), B = plus(o.p, tourne(o.q, b)), [tangage, lacet] = cap(moins(B, A)); // le repère du vélo : avant, droite, haut
    rendu.oeil.vise(A, quat(tangage, lacet, 0), CHAMP, PHOTO_L / PHOTO_H, true);
    monde.vit(0, true, A); monde.joueur(o, moi.roues, moi.elle);
    rendu.ombres.forEach((m, i) => m.place(plus(A, rendu.oeil.d, [6, 30, 100][i]))); monde.choisit(plus(A, rendu.oeil.d, 6), () => true, 3);
  }
  arretePhotos() { if (this.jeton) { this.jeton = null; this.rentre?.(); } }
  async developpe() {
    const jeton = this.jeton = {}, { j } = this, { moi, rendu } = j, S = moi.S, vue = moi.vue, L = this.pellicule();
    this.rentre = () => { rendu.finPhoto(); moi.S = S; moi.vue = vue; moi.V = 0; moi.corps.enPlace(); this.rentre = null; };
    let negatif = null;
    for (const [k, lieu] of L.entries()) {
      for (let e = 0; e < POSES; ++e) {
        await j.imageSuivante(); if (this.jeton !== jeton) return;
        if (!e) { rendu.debutPhoto(PHOTO_L, PHOTO_H); this.pose(lieu); }
        rendu.posePhoto(e, POSES);
      }
      const toile = rendu.developpe(); negatif ??= toile;
      const blob = await new Promise(r => toile.toBlob(r, 'image/jpeg', 0.93)); if (this.jeton !== jeton) return;
      this.tirages.push({ nom: `photo-${k + 1}.jpg`, blob, url: URL.createObjectURL(blob) }); this.tirage = 0.95 * (k + 1) / L.length; ++this.version;
    }
    this.rentre(); await police;
    const blob = await new Promise(r => this.compose(negatif).toBlob(r, 'image/jpeg', 0.93)); if (this.jeton !== jeton) return;
    this.affiche = { nom: 'affiche.jpg', blob, url: URL.createObjectURL(blob) }; this.tirage = 1; ++this.version; j.note?.(`photos : ${L.map(l => l[0]).join(', ')}, affiche faite ${this.age.toFixed(1)} s après le bouton`);
  }
  /** L'affiche à partager. */
  compose(photo) {
    const t = document.createElement('canvas'), M = 48, L = PHOTO_L - 2 * M, cx = PHOTO_L / 2, b = this.bilan; t.width = PHOTO_L; t.height = PHOTO_H;
    const g = t.getContext('2d'); g.fillStyle = C.sable; g.fillRect(0, 0, PHOTO_L, PHOTO_H);
    const de = 0.183, a = de + 1180 / L * 0.8; // la bande de photo gardée, en parts de sa hauteur
    g.save(); g.beginPath(); g.roundRect(M, M, L, 1180, 34); g.clip(); g.imageSmoothingQuality = 'high'; g.drawImage(photo, 0, de * PHOTO_H, PHOTO_L, (a - de) * PHOTO_H, M, M, L, 1180); g.restore();
    ecrit(g, 'MASSIF', cx + 5, 27, 250, C.cacao + '4D', 0.5); ecrit(g, 'MASSIF', cx, 22, 250, C.creme, 0.5);
    bandes(g, M, 1252, L, 34);
    const nom = this.titre.replace(/^Massif : /, ''); ecrit(g, nom[0].toUpperCase() + nom.slice(1), M + 6, 1306, 62, C.cacao);
    let x = M + 6;
    for (const [v, u, l] of [[nombre(b.km, 1), 'km', "sur l'île"], [duree(b.roule), '', 'en selle'], [nombre(b.monte, 0), 'm', 'grimpés']]) {
      const l1 = ecrit(g, v, x, 1392, 96, C.rouille), l2 = u ? ecrit(g, u, x + l1 + 12, 1440, 44, C.cacao) + 12 : 0; ecrit(g, l, x, 1508, 32, C.cacao + 'C7'); x += Math.max(l1 + l2, 200) + 66;
    }
    if (x < PHOTO_L - M - 260) relief(g, this.j.journal.points, x + 10, 1400, PHOTO_L - M - x - 10, 140, C.cacao);
    ecrit(g, 'Arrêtez de payer pour Zwift', M + 6, 1590, 68, C.orange); ecrit(g, 'Un jeu de vélo libre et gratuit : ' + DEPOT, M + 6, 1690, 33, C.cacao);
    return t;
  }
}
