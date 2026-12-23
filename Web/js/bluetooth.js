// Le home trainer en Bluetooth, par la norme commune FTMS (à défaut un simple capteur de puissance), et les boutons du Zwift Click. Rien ne sort de l'ordinateur.
// Portage de MsfTrainer.cpp pour le Bluetooth du navigateur : Chrome ou Edge, et c'est toujours un geste du joueur qui ouvre la liste des appareils.
import { velo, puissance, manivelle, boutons, pente } from './ftms.js';
import { Loi, CRR, AIR } from './boite.js';
import { borne, TOUR } from './outils.js';

export const ABSENT = 0, LIBRE = 1, ETEINT = 2, REFUSE = 3, CHOIX = 4, RELIE = 5, PRET = 6, PERDU = 7;
const FTMS = 0x1826, CAPTEUR = 0x1818, CLICK = 0xfc82, CLICK1 = '00000001-19ca-4651-86e5-fa29dcdd09d1';
// Certains home trainers, dont le Van Rysel D100, n'annoncent pas toujours leurs services : on les reconnaît aussi à leur nom. Le navigateur veut le début exact, majuscules comprises.
const NOMS = ['VANRYSEL', 'VAN RYSEL', 'VanRysel', 'Van Rysel', 'KICKR', 'Wahoo KICKR', 'Tacx', 'TACX', 'Direto', 'DIRETO', 'Suito', 'SUITO', 'Zumo', 'ZUMO', 'Justo', 'JUSTO', 'Elite', 'ELITE', 'Zwift Hub', 'ZWIFT HUB', 'Victory', 'VICTORY', 'Volt', 'VOLT', 'Magene', 'MAGENE', 'ThinkRider', 'THINKRIDER', 'Saris', 'SARIS', 'Hammer', 'HAMMER', 'H3', 'ZYCLE', 'Zycle', 'BKOOL', 'Bkool'];
const attend = s => new Promise(r => setTimeout(r, s * 1000));

/** Un appareil : ses demandes passent une par une, car le navigateur refuse la seconde tant que la première court. */
class File {
  constructor() { this.fin = Promise.resolve(); this.n = 0; }
  fait(f) { ++this.n; const p = this.fin.then(f).finally(() => { --this.n; }); this.fin = p.catch(() => {}); return p; }
}

export class HomeTrainer {
  /** t : l'heure en secondes ; ble : navigator.bluetooth ; connu : le numéro de l'appareil de la dernière fois ; fantome : { watts, pauses }, un cycliste imaginaire pour essayer sans home trainer. */
  constructor({ t, ble = globalThis.navigator?.bluetooth, connu = '', fantome = null } = {}) {
    this.t = t; this.ble = ble; this.connu = connu;
    this.etat = ble ? LIBRE : ABSENT; this.nom = ''; this.id = ''; this.pourquoi = '';
    this.watts = 0; this.kmh = 0; this.cadence = -1; // cadence négative : l'appareil ne la donne pas
    this.raide = 0.2; this.frein = false;            // pente la plus forte qu'il sait imiter ; accepte-t-il qu'on la lui envoie ?
    this.coupures = 0; this.recues = 0;              // depuis le départ
    this.boitiers = 0; this.vitesses = 0; this.regards = 0; this.autos = 0; this.presse = 0; // Zwift Click : boîtiers reliés, vitesses montées moins descendues, appuis sur les lettres et sur les flèches, derniers boutons
    this.derniere = 0; this.tourneA = t();
    this.voulu = { pente: 0, roulement: 0.004, air: 0.384 };
    this.appareil = null; this.commande = null; this.mien = false; this.demandeA = this.envoyeA = 0; this.envoye = new Uint8Array(7); this.manivelle = manivelle(); this.watts2AD2 = false; this.pods = [];
    if (fantome) this.fantome = new Fantome(this, fantome);
    else if (ble) { this.coeur = setInterval(() => this.bat(), 250); this.retrouve(); }
  }
  tourne(e, pourquoi = '') { if (this.etat !== e) { this.etat = e; this.tourneA = this.t(); } this.pourquoi = pourquoi; }
  prend(m) {
    if (m.watts < 0 && m.kmh < 0 && m.cadence < 0) return;
    if (m.watts >= 0) this.watts = m.watts;
    if (m.kmh >= 0) this.kmh = m.kmh;
    if (m.cadence >= 0) this.cadence = m.cadence;
    this.derniere = this.t(); ++this.recues;
  }
  /** Où l'on en est, à cet instant. */
  lit() { if (this.fantome?.watts > 0) this.fantome.pas(); return this.vue(); }
  vue() {
    const t = this.t(), { etat, nom, id, watts, kmh, cadence, raide, frein, coupures, recues, boitiers, vitesses, regards, autos, presse } = this;
    return { etat, nom, id, watts, kmh, cadence, raide, frein, coupures, recues, boitiers, vitesses, regards, autos, presse, age: this.derniere > 0 ? t - this.derniere : 1e9, depuis: t - this.tourneA };
  }
  /** Ce que le frein doit imiter. Transmis au plus deux fois par seconde. */
  sent(f) { this.voulu = f; }

  // ---------------------------------------------------------------- Le home trainer
  /** À appeler depuis un clic ou une touche. Le navigateur montre sa liste ; après un premier refus, on y met tout ce qui émet. */
  async choisit() {
    if (!this.ble || this.fantome || this.etat === CHOIX) return;
    const optionalServices = [FTMS, CAPTEUR], avant = this.etat;
    this.tourne(CHOIX);
    let d;
    try {
      d = await this.ble.requestDevice(this.tout ? { acceptAllDevices: true, optionalServices } : { filters: [{ services: [FTMS] }, { services: [CAPTEUR] }, ...NOMS.map(namePrefix => ({ namePrefix }))], optionalServices });
    } catch (e) {
      const m = String(e?.message ?? e);
      if (/adapter|turned off|not available/i.test(m)) this.tourne(ETEINT, m);
      else if (/permission|denied|globally|policy|blocked/i.test(m)) this.tourne(REFUSE, m);
      else { this.tout = true; this.tourne(avant === PERDU ? PERDU : LIBRE, m); } // il a refermé la liste
      return;
    }
    this.tout = false; this.adopte(d);
  }
  /** Quand le navigateur s'en souvient, on retrouve le home trainer de la dernière fois sans rien demander. */
  async retrouve() {
    if (!this.connu || !this.ble.getDevices) return;
    try {
      const d = (await this.ble.getDevices()).find(x => x.id === this.connu);
      if (!d || this.appareil) return;
      if (d.watchAdvertisements) { const a = new AbortController(); await new Promise((r, n) => { d.addEventListener('advertisementreceived', () => { a.abort(); r(); }, { once: true }); d.watchAdvertisements({ signal: a.signal }).catch(n); setTimeout(() => { a.abort(); n(Error('silence')); }, 60000); }); }
      if (!this.appareil && (this.etat === LIBRE || this.etat === ETEINT)) this.adopte(d);
    } catch { /* il choisira dans la liste */ }
  }
  adopte(d) {
    if (this.appareil && this.appareil !== d) { const a = this.appareil; this.appareil = null; try { a.gatt.disconnect(); } catch { /* déjà parti */ } }
    this.appareil = d; this.nom = d.name || 'home trainer'; this.id = d.id; this.vu = false;
    if (!d.massif) { d.massif = true; d.addEventListener('gattserverdisconnected', () => this.coupe(d)); }
    this.tourne(RELIE); this.branche(d);
  }
  coupe(d) {
    this.commande = null; this.mien = false; this.envoyeA = 0;
    if (this.appareil !== d) return;
    ++this.coupures; this.frein = false; this.watts = 0;
    this.tourne(PERDU); this.branche(d);
  }
  /** Relie, écoute, et recommence tant qu'il ne répond pas : un home trainer endormi ou pris par une autre appli finit par revenir. */
  async branche(d) {
    if (this.branchement === d) return;
    this.branchement = d;
    for (let n = 0; this.appareil === d; ++n) {
      try { await d.gatt.connect(); await this.ecoute(d); break; }
      catch (e) { this.pourquoi = String(e?.message ?? e); if (d.gatt.connected) { this.branchement = null; d.gatt.disconnect(); return; } await attend(Math.min(1 + n, 5)); } // la coupure relance tout
    }
    if (this.branchement === d) this.branchement = null;
  }
  async ecoute(d) {
    const file = this.file = new File(), S = await d.gatt.getPrimaryServices();
    this.commande = null; this.mien = false; this.watts2AD2 = false; this.manivelle = manivelle();
    let entendu = 0;
    for (const s of S) for (const c of await s.getCharacteristics()) {
      const n = parseInt(c.uuid.slice(4, 8), 16);
      if (n === 0x2ad2 || n === 0x2a63 || n === 0x2ad9) {
        c.addEventListener('characteristicvaluechanged', e => this.recoit(n, e.target.value));
        await file.fait(() => c.startNotifications());
        if (n === 0x2ad9) { this.commande = c; this.demande(); } else ++entendu;
      }
      if (n === 0x2ad5) file.fait(() => c.readValue()).then(v => this.recoit(n, v)).catch(() => {});
    }
    if (!entendu) throw Error('il ne donne ni vitesse ni puissance');
  }
  recoit(n, v) {
    if (n === 0x2ad2) { const m = velo(v); this.watts2AD2 ||= m.watts >= 0; this.prend(m); this.pret(); }
    else if (n === 0x2a63) {
      const m = puissance(v, this.manivelle, this.t());
      if (this.watts2AD2) m.watts = -1; // une seule source de puissance à la fois
      this.prend(m); if (!this.watts2AD2) this.pret();
    } else if (n === 0x2ad5 && v.byteLength >= 4) this.raide = Math.max(0.01, v.getInt16(2, true) * 0.001);
    else if (n === 0x2ad9 && v.byteLength >= 3 && v.getUint8(0) === 0x80) {
      if (v.getUint8(1) === 0) this.mien = v.getUint8(2) === 1;
      else if (v.getUint8(2) === 5) this.mien = false; // il a rendu les commandes à quelqu'un d'autre
      this.frein = this.mien;
    }
    this.bat(); // onglet caché, l'horloge du navigateur ralentit ; les messages du home trainer, non
  }
  pret() { this.vu = true; this.tourne(PRET); }
  ecrit(o) { const c = this.commande; if (!c) return; this.file.fait(() => c.writeValueWithResponse ? c.writeValueWithResponse(o) : c.writeValue(o)).catch(() => { this.envoyeA = 0; }); }
  /** « Je prends les commandes » */
  demande() { this.demandeA = this.t(); this.ecrit(Uint8Array.of(0)); }
  /** Quatre fois par seconde : transmettre la pente si elle a changé, reprendre la main ou la liaison si elle s'est perdue. */
  bat() {
    const t = this.t(), d = this.appareil;
    if (!d?.gatt?.connected) return;
    if (this.derniere > 0 && t - this.derniere > 8 && t - this.demandeA > 8) { this.demandeA = t; d.gatt.disconnect(); return; }
    if (!this.commande) return;
    if (!this.mien) { if (t - this.demandeA > 3) this.demande(); return; }
    const o = pente(borne(this.voulu.pente, 0, this.raide), this.voulu.roulement, this.voulu.air), g = x => (x[3] | x[4] << 8) << 16 >> 16;
    const neuf = Math.abs(g(o) - g(this.envoye)) >= 5 || Math.abs(o[6] - this.envoye[6]) >= 3;
    if (t - this.envoyeA < (neuf ? 0.45 : 5) || this.file.n > 1) return;
    this.envoyeA = t; this.envoye = o; this.ecrit(o);
  }
  /** En partant, on rend le vélo à plat. */
  part() { if (this.mien && this.appareil?.gatt.connected) this.ecrit(pente(0, CRR, AIR)); }

  // ---------------------------------------------------------------- Le Zwift Click
  /** À appeler depuis un clic ou une touche. Un boîtier s'annonce quand on appuie dessus. */
  async choisitClick() {
    if (!this.ble || this.fantome) return;
    try { const d = await this.ble.requestDevice({ filters: [{ namePrefix: 'Zwift Click' }, { services: [CLICK] }], optionalServices: [CLICK, CLICK1] }); if (!this.pods.some(p => p.d === d) && this.pods.length < 4) this.boitier({ d, avant: 0, tenu: 0 }); } catch { /* liste refermée */ }
  }
  async boitier(p) {
    const { d } = p; this.pods.push(p);
    d.addEventListener('gattserverdisconnected', () => { this.boitiers = Math.max(0, this.boitiers - 1); relie(); });
    const relie = async () => { // il se rendort après quelques minutes ; la demande de liaison reste ouverte
      for (let n = 0; ; ++n) try {
        const g = await d.gatt.connect(); ++this.boitiers;
        for (const s of await g.getPrimaryServices()) {
          const C = await s.getCharacteristics(), c = k => C.find(x => x.uuid.startsWith(k + '-19ca'));
          if (c('00000002')) { c('00000002').addEventListener('characteristicvaluechanged', e => this.appuie(p, boutons(e.target.value))); await c('00000002').startNotifications(); }
          if (c('00000004')) { await c('00000004').startNotifications(); const h = c('00000003'), o = new TextEncoder().encode('RideOn'); if (h) await (h.writeValueWithoutResponse ? h.writeValueWithoutResponse(o) : h.writeValue(o)); } // le boîtier attend un bonjour avant de parler
        }
        return;
      } catch { if (d.gatt.connected) { d.gatt.disconnect(); return; } await attend(Math.min(2 + n, 10)); }
    };
    relie();
  }
  /** Dix messages par seconde, bouton enfoncé ou non : on compte les appuis, et un appui long répète. */
  appuie(p, b) {
    p.tenu = b && b === p.avant ? p.tenu + 1 : 0;
    const d = b & 0xF000 ? 1 : b & 0x0F00 ? -1 : 0;
    if (b && (b !== p.avant || (d && p.tenu > 5 && p.tenu % 3 === 0))) {
      this.presse = b;
      if (d) this.vitesses += d; else if (b & 0xF0) ++this.regards; else ++this.autos;
    }
    p.avant = b;
  }
}

/** Cycliste imaginaire sur un D100 : il tient sa puissance, le frein obéit avec le même retard, et ses messages passent par le vrai décodeur. */
class Fantome {
  constructor(h, { watts, pauses = [] }) {
    this.h = h; this.watts = watts; this.pauses = pauses; // pauses [30, 55, 90, 120] : il s'arrête à 30 s, repart à 55 s…
    this.V = 0; this.a = 0; this.debut = 0; this.dit = 0; this.tire = 5; this.loi = new Loi();
    h.nom = "home trainer d'essai"; h.id = 'essai'; h.frein = true; h.raide = 0.06; h.tourne(PRET);
  }
  pas() {
    const T = this.h.t();
    if (this.a === 0) this.a = this.debut = T;
    for (; this.a < T; this.a += 0.01) {
      const tours = this.V / 5 * 60, w = tours * Math.PI / 30; let demi = 0; for (const p of this.pauses) demi += this.a - this.debut > p;
      const couple = this.a - this.debut < 9 || demi % 2 ? 0 : tours < 40 ? 32 : Math.min(this.watts / w, 62) * borne((125 - tours) / 18, 0, 1); // il monte en selle au bout de neuf secondes
      this.tire += (this.loi.force(this.h.voulu, this.V) - this.tire) * 0.01 / 1;
      this.V = Math.max(0, this.V + (couple * TOUR / 5 - this.tire) / 15.5 * 0.01);
      if (this.a - this.dit < 0.27) continue;
      this.dit = this.a;
      const k = Math.trunc(this.V * 360) & 0xFFFF, p = Math.trunc(this.tire * this.V) & 0xFFFF;
      this.h.prend(velo(new DataView(Uint8Array.of(0x40, 0, k & 255, k >> 8, p & 255, p >> 8).buffer)));
    }
  }
}
