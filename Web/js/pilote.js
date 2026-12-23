// Relie le home trainer au cycliste : ses watts, sa cadence, la boîte de vitesses, la pente rendue au frein, et le journal de la sortie. Portage de MsfPilot.cpp.
import { Boite, Jambes } from './boite.js';
import { cadencePour } from './physique.js';
import { borne } from './outils.js';
import * as bt from './bluetooth.js';

export class Pilote {
  /** trainer : HomeTrainer ; garde : là où l'on retient les réglages d'une sortie à l'autre, { lit(nom), ecrit(nom, valeur) }. */
  constructor(ile, trainer, garde = { lit: () => null, ecrit() {} }) {
    this.ile = ile; this.trainer = trainer; this.garde = garde; this.boite = new Boite(); this.jambes = new Jambes(); this.sens = trainer.vue();
    this.main = false;    // vrai depuis le premier coup de pédale : le cycliste suit le home trainer
    this.attend = false;  // relié, mais personne ne pédale encore : le cycliste se laisse rouler
    this.watts = 0; this.cadence = 0; this.pousse = false; // ce que le cycliste donne en ce moment
    this.menu = false; this.gestes = 0; this.oks = 0; // une page est ouverte : les boutons du Zwift Click y choisissent au lieu de changer de vitesse
    this.age = 0; this.vues = 0; // secondes depuis cette prise en main ; demandes de caméra du Zwift Click
    this.roue = false; this.clavier = false; this.pente = 0; this.recues = 0; this.vit = this.auto_ = this.reg = 0; this.seconde = 0; this.lignes = 0; this.page = [];
    const m = garde.lit('trainer'); this.ami = !!m?.id;
    if (m) {
      this.jambes.developpement = m.developpement ?? 5; this.boite.automatique = m.automatique ?? true;
      if (this.ami && m.masse) { Object.assign(this.boite.loi, { masse: m.masse, frottement: m.frottement, obei: m.obei }); this.boite.loi.connue(); }
      if (this.ami && m.gout) this.boite.base = this.boite.gout = m.gout;
    }
  }
  /** Le jeu se ferme, ou la séance s'achève : retient ce qui a été appris. */
  retient() {
    this.range();
    if (this.lignes < 60 || this.sens.id === 'essai') return; // moins d'une minute de pédalage : rien à retenir
    const { loi, automatique, base } = this.boite;
    this.garde.ecrit('trainer', { id: this.sens.id, nom: this.sens.nom, developpement: this.jambes.developpement, automatique, masse: loi.masse, frottement: loi.frottement, obei: loi.obei, gout: base });
  }
  /** Une vitesse de plus ou de moins ; faux si le home trainer ne mène pas le jeu. */
  change(d) {
    if (this.sens.etat !== bt.PRET) this.main = false; // liaison perdue : les flèches rendent la main au clavier
    if (this.main) this.boite.change(d); else this.clavier = true;
    return this.main;
  }
  auto() { this.boite.automatique = !this.boite.automatique; }

  /** Une image de jeu. S : place sur la route ; V : allure ; pause : la route est à plat pour le frein. */
  pas(dt, S, V, pause) {
    const s = this.sens = this.trainer.lit(), I = this.ile, vif = s.etat === bt.PRET && s.age < 3, J = this.jambes;
    this.roue ||= s.kmh > 1;
    if (s.recues !== this.recues) {
      this.recues = s.recues;
      if (s.cadence < 0) J.mesure(this.trainer.t() - s.age, s.kmh, s.watts);
      else if (s.cadence > 45 && s.kmh > 8) J.developpement += (borne(s.kmh / 3.6 * 60 / s.cadence, 2.5, 12) - J.developpement) * 0.05;
    }
    // Le frein obéit avec près d'une seconde de retard : on lui donne la pente où le vélo sera alors.
    const la = S + V * 0.9;
    this.pente = (I.pente(la - 4) + I.pente(la) * 2 + I.pente(la + 4)) / 4;
    const devine = s.cadence < 0 && this.roue;
    this.watts = vif && (!devine || J.tournent) ? s.watts : 0;
    this.cadence = !vif ? 0 : devine ? J.cadence : s.cadence >= 0 ? s.cadence : cadencePour(s.watts, this.pente);
    this.pousse = vif && (devine ? J.tournent : this.cadence > 15 && (this.watts > 5 || s.kmh > 3));
    if (!this.main && this.pousse && (this.watts > 15 || s.kmh > 3)) { this.main = true; this.age = 0; } // dès le premier coup de pédale
    this.attend = s.etat === bt.PRET && !this.main && !this.clavier;
    this.age += dt;
    const d = s.vitesses - this.vit, a = s.autos - this.auto_, l = s.regards - this.reg;
    this.vit = s.vitesses; this.auto_ = s.autos; this.reg = s.regards;
    if (this.menu) { this.gestes += d + a; this.oks += l; }
    else { if (d) this.boite.change(d); if (a) this.auto(); this.vues += l; }
    this.boite.loi.raide = Math.min(s.raide, 0.2);
    const f = this.boite.pas(dt, this.watts, this.cadence, s.kmh / 3.6, J.developpement, pause ? 0 : this.pente);
    this.trainer.sent(f);
    if (this.main) this.note(dt, V, f);
  }
  /** Sa cadence est-elle mesurée ? Une cadence devinée n'entre pas dans le fichier de la séance. */
  get cadenceMesuree() { return this.sens.cadence >= 0; }

  /** Une ligne par seconde, de quoi comprendre une sortie après coup. Elle ne quitte pas le navigateur. */
  note(dt, V, f) {
    this.seconde += dt;
    if (this.seconde < 1) return;
    this.seconde = 0; const s = this.sens, b = this.boite, n = (v, l, d = 0) => v.toFixed(d).padStart(l);
    if (!this.lignes && !this.page.length) this.page.push(`--- ${new Date().toLocaleString('fr-FR')}, ${s.nom}`, 'secondes | home trainer : W, km/h, tr/min | route : pente, km/h | frein : pente, air | vitesse, effort, gout | loi : masse, frottement | mesures, coupures, boitiers, bouton');
    this.page.push(`${n(this.age, 6)} | ${n(s.watts, 4)} ${n(s.kmh, 5, 2)} ${n(this.cadence, 3)} | ${n(this.pente * 100, 5, 1)} ${n(V * 3.6, 4, 1)} | ${n(f.pente * 100, 4, 1)} ${f.air.toFixed(2)} | ${n(b.vitesse + 1, 2)}${b.automatique ? 'a' : 'm'} ${n(b.effort, 3)} ${n(b.gout, 3)} | ${n(b.loi.masse, 0)} ${b.loi.frottement.toFixed(1)} | ${s.recues} ${s.coupures} ${s.boitiers} ${s.presse.toString(16).padStart(4, '0')}`);
    if (++this.lignes % 30 === 0) this.range();
  }
  range() { if (!this.page.length) return; const t = (this.garde.lit('carnet') ?? '') + this.page.join('\n') + '\n'; this.page = []; this.garde.ecrit('carnet', t.slice(-400000)); }

  /** Une ligne pour l'écran, vide s'il n'y a rien à dire. humeur : 1 tout va bien, 0 en attente, -1 à régler. geste : un clic ouvre la liste des appareils. */
  ligne() {
    const s = this.sens, dit = (texte, humeur = 0, geste = false) => ({ texte, humeur, geste });
    switch (s.etat) {
      case bt.ABSENT: return dit(s.depuis < 60 ? 'Home trainer : ouvre le jeu dans Chrome ou Edge' : '');
      case bt.LIBRE: return dit(this.trainer.tout ? 'Pas dans la liste ? Zwift est peut-être ouvert' : this.ami ? 'Relier mon home trainer' : 'Relier un home trainer', 0, true);
      case bt.ETEINT: return dit('Bluetooth éteint : allume-le, puis clique', -1, true);
      case bt.REFUSE: return dit("Le navigateur n'a pas droit au Bluetooth", -1, true);
      case bt.CHOIX: return dit('Choisis ton home trainer dans la liste');
      case bt.RELIE: return s.depuis < 15 ? dit('Trouvé, je le relie') : dit('Il ne répond pas : Zwift ouvert ?', -1, true);
      case bt.PERDU: return dit('Liaison perdue, je cherche', -1, s.depuis > 20);
    }
    if (!this.main) return dit("C'est relié : pédale !", 1);
    if (!s.frein) return dit('Relié, sans frein réglable', 1);
    return dit(`Vitesse ${this.boite.vitesse + 1}, ${this.boite.automatique ? 'automatique' : 'manuelle'}`, 1);
  }
}
