// La liaison Bluetooth du navigateur, sans home trainer : un faux D100 et un faux Zwift Click répondent à la place des vrais, pannes comprises. Le temps y passe dix fois plus vite.
//   node Web/essais/bluetooth.mjs
const VITE = 10, vrai = globalThis.setTimeout, vraiI = globalThis.setInterval;
globalThis.setTimeout = (f, ms = 0, ...a) => vrai(f, ms / VITE, ...a); globalThis.setInterval = (f, ms, ...a) => vraiI(f, ms / VITE, ...a);
const { HomeTrainer, LIBRE, ETEINT, REFUSE, CHOIX, RELIE, PRET, PERDU, ABSENT } = await import('../js/bluetooth.js');
const { Loi } = await import('../js/boite.js');
const t0 = performance.now(), t = () => 100 + (performance.now() - t0) / 1000 * VITE, passe = s => new Promise(r => setTimeout(r, s * 1000));
let fautes = 0; const vrai_ = (quoi, x) => { console.log(`  ${x ? 'ok  ' : 'FAUX'} ${quoi}`); if (!x) ++fautes; };
const long = n => `0000${n.toString(16).padStart(4, '0')}-0000-1000-8000-00805f9b34fb`;

/** Comme le navigateur : une demande à la fois par appareil, et plus rien ne marche une fois la liaison coupée. */
class Appareil extends EventTarget {
  constructor(name, id, services) {
    super(); this.name = name; this.id = id; this.occupe = false; this.bousculades = 0; this.endormi = false; this.connexions = 0; const d = this;
    this.gatt = { connected: false, async connect() { await passe(0.3); if (d.endormi) { await passe(2); throw Error('Connection attempt failed.'); } this.connected = true; ++d.connexions; return this; }, disconnect() { if (!this.connected) return; this.connected = false; d.occupe = false; d.parti?.(); d.dispatchEvent(new Event('gattserverdisconnected')); }, async getPrimaryServices() { await d.demande(0.05); return services.map(s => ({ uuid: s.uuid, getCharacteristics: async () => { await d.demande(0.05); return s.c; } })); } };
    for (const s of services) for (const c of s.c) c.d = this;
  }
  async demande(s) { if (!this.gatt.connected) throw Error('GATT Server is disconnected.'); if (this.occupe) { ++this.bousculades; throw Error('GATT operation already in progress.'); } this.occupe = true; await passe(s); this.occupe = false; if (!this.gatt.connected) throw Error('GATT Server is disconnected.'); }
}
class Carac extends EventTarget {
  constructor(uuid, lue) { super(); this.uuid = uuid; this.lue = lue; this.ecoutee = false; this.ecrits = []; }
  async startNotifications() { await this.d.demande(0.05); this.ecoutee = true; return this; }
  async readValue() { await this.d.demande(0.05); return new DataView(Uint8Array.from(this.lue).buffer); }
  async writeValueWithResponse(v) { const o = [...new Uint8Array(v.buffer ?? v)]; await this.d.demande(0.08); this.ecrits.push({ t: t(), o }); this.ecrit?.(o); }
  async writeValueWithoutResponse(v) { return this.writeValueWithResponse(v); }
  dit(o) { if (!this.d.gatt.connected || !this.ecoutee) return; this.value = new DataView(Uint8Array.from(o).buffer); this.dispatchEvent(new Event('characteristicvaluechanged')); }
}
/** Un D100 qu'on fait pédaler : ses messages ont dix octets de plus que la norme. */
function d100({ refuse = 0 } = {}) {
  const donnees = new Carac(long(0x2ad2)), commande = new Carac(long(0x2ad9)), plage = new Carac(long(0x2ad5), [0, 0, 60, 0, 1, 0]), d = new Appareil('VANRYSEL-HT 1234', 'velo', [{ uuid: long(0x1826), c: [plage, commande, donnees] }]), loi = new Loi();
  let V = 0, frein = { pente: 0, roulement: 0.004, air: 0.384 }; d.watts = 0; d.muet = false; d.commande = commande; d.pentes = [];
  commande.ecrit = o => { if (o[0] === 0) { const bon = refuse-- <= 0; setTimeout(() => commande.dit([0x80, 0, bon ? 1 : 5]), 50); } if (o[0] === 0x11) { frein = { pente: ((o[3] | o[4] << 8) << 16 >> 16) / 10000, roulement: o[5] / 10000, air: o[6] / 100 }; d.pentes.push({ t: t(), ...frein }); setTimeout(() => commande.dit([0x80, 0x11, 1]), 50); } };
  setInterval(() => { const F = loi.force(frein, V); V = Math.max(0, V + ((d.watts ? Math.min(d.watts / Math.max(V, 2), 40) : 0) - F) / 15.5 * 0.25); const k = Math.round(V * 360), p = Math.round(F * V); if (!d.muet) donnees.dit([0x40, 0, k & 255, k >> 8, p & 255, p >> 8, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10]); }, 250);
  return d;
}
function click() {
  const dit = new Carac('00000002-19ca-4651-86e5-fa29dcdd09d1'), bonjour = new Carac('00000003-19ca-4651-86e5-fa29dcdd09d1'), suite = new Carac('00000004-19ca-4651-86e5-fa29dcdd09d1'), d = new Appareil('Zwift Click', 'click', [{ uuid: long(0xfc82), c: [dit, bonjour, suite] }]);
  let reveille = false; bonjour.ecrit = o => { reveille = String.fromCharCode(...o) === 'RideOn'; }; d.parti = () => { reveille = false; }; d.bouton = 0;
  setInterval(() => { if (!reveille) return; const m = ~d.bouton & 0xFFFF | 0xFFFF0000, o = [0x23, 0x08]; let v = m >>> 0; for (let i = 0; i < 5; ++i) { o.push(i < 4 ? (v & 127) | 128 : v & 127); v = Math.floor(v / 128); } dit.dit(o); }, 100);
  return d;
}
const liste = (...L) => { const b = { demandes: [], async requestDevice(o) { b.demandes.push(o); await passe(0.1); const r = L.shift(); if (r instanceof Error) throw r; return r; } }; return b; };
const err = (n, m) => Object.assign(Error(m), { name: n });
const entre = (x, a, b) => x >= a && x <= b;

console.log('Sans Bluetooth'); vrai_('le navigateur ne sait pas faire', new HomeTrainer({ t, ble: null }).etat === ABSENT);

console.log('Le choix dans la liste');
{
  const b = liste(err('NotFoundError', 'User cancelled the requestDevice() chooser.'), err('NotFoundError', 'Bluetooth adapter not available.'), err('NotFoundError', 'User denied the browser permission to scan for Bluetooth devices.')), h = new HomeTrainer({ t, ble: b });
  const p = h.choisit(); vrai_('la liste est ouverte', h.etat === CHOIX); await p;
  vrai_('liste refermée : on peut recommencer', h.etat === LIBRE && h.tout); vrai_('le nom et les services servent de filtre', b.demandes[0].filters.some(f => f.namePrefix === 'VANRYSEL') && b.demandes[0].filters.some(f => f.services?.[0] === 0x1826));
  await h.choisit(); vrai_('la seconde fois, tout ce qui émet est montré', b.demandes[1].acceptAllDevices === true); vrai_('Bluetooth éteint', h.etat === ETEINT); await h.choisit(); vrai_('navigateur sans autorisation', h.etat === REFUSE); clearInterval(h.coeur);
}

console.log('Une sortie sur un D100, qui commence par refuser ses commandes');
const d = d100({ refuse: 1 }), k = click(), h = new HomeTrainer({ t, ble: liste(d, k) });
await h.choisit(); vrai_('trouvé, on le relie', h.etat === RELIE && h.nom === 'VANRYSEL-HT 1234');
await passe(1.5); vrai_('relié', h.etat === PRET); vrai_('refus entendu', !h.frein);
await passe(3.5); vrai_('commandes obtenues au second essai', h.frein); vrai_('pente la plus forte : 6 %', Math.abs(h.raide - 0.06) < 1e-9);
d.watts = 160; h.sent({ pente: 0.031, roulement: 0.004, air: 0.384 }); await passe(12);
vrai_(`il roule : ${h.watts} W, ${h.kmh.toFixed(1)} km/h`, entre(h.watts, 120, 200) && h.kmh > 5); vrai_('pas de cadence', h.cadence < 0); vrai_('la pente est arrivée', Math.abs(d.pentes.at(-1).pente - 0.031) < 1e-9);
// On note l'instant où le jeu décide d'envoyer, pas celui où le message arrive : un ordinateur occupé fait trembler le second.
const E = [], ecrit = h.ecrit; h.ecrit = o => { if (o[0] === 0x11) E.push(t()); ecrit.call(h, o); }; d.pentes.length = 0; const n0 = h.recues; for (let i = 0; i < 40; ++i) { h.sent({ pente: 0.02 + 0.03 * Math.sin(i / 6), roulement: 0.004, air: 0.384 }); await passe(0.25); }
delete h.ecrit; const pause = Math.min(...E.slice(1).map((x, i) => x - E[i])); vrai_(`pente changeante : ${E.length} envois en 10 s, ${pause.toFixed(2)} s au moins entre deux, ${d.pentes.length} arrivés`, entre(E.length, 10, 24) && pause >= 0.45 && E.length - d.pentes.length <= 1); vrai_(`${h.recues - n0} mesures en 10 s`, entre(h.recues - n0, 30, 45));
vrai_('aucune demande refusée parce qu\'une autre courait', d.bousculades === 0); vrai_('jamais de pente négative', d.pentes.every(p => p.pente >= 0));

console.log('Le Zwift Click');
const c = h.choisitClick(); await c; await passe(1.5); vrai_('boîtier relié', h.boitiers === 1);
const appui = async (b, s) => { k.bouton = b; await passe(s); k.bouton = 0; await passe(0.4); };
await appui(0x1000, 0.25); vrai_('un appui sur + : une vitesse', h.vitesses === 1); await appui(0x0100, 0.25); vrai_('un appui sur - : une de moins', h.vitesses === 0);
await appui(0x1000, 1.6); vrai_(`un appui long répète : ${h.vitesses} vitesses`, entre(h.vitesses, 3, 6)); await appui(0x0010, 0.25); vrai_('une lettre : la caméra', h.regards === 1); await appui(0x0001, 0.25); vrai_('une flèche : la boîte', h.autos === 1);
k.endormi = true; k.gatt.disconnect(); await passe(6); vrai_('boîtier endormi', h.boitiers === 0); k.endormi = false; await passe(8); const v0 = h.vitesses; await appui(0x1000, 0.25); vrai_('boîtier réveillé, il compte à nouveau', h.boitiers === 1 && h.vitesses === v0 + 1);

console.log('Les pannes');
d.endormi = true; d.gatt.disconnect(); await passe(0.5); vrai_('liaison perdue, plus de watts', h.etat === PERDU && h.watts === 0 && h.coupures === 1); await passe(6); vrai_('on cherche encore', h.etat === PERDU);
d.endormi = false; await passe(9); vrai_('revenu tout seul, commandes reprises', h.etat === PRET && h.frein && h.watts > 0);
const cx = d.connexions; d.muet = true; await passe(4); vrai_('muet : la mesure vieillit', h.vue().age > 3 && h.etat === PRET); await passe(7); d.muet = false; await passe(4); vrai_('muet plus de huit secondes : on raccroche et on rappelle', d.connexions > cx && h.etat === PRET && h.vue().age < 1);
d.pentes.length = 0; h.sent({ pente: 0.05, roulement: 0.004, air: 0.384 }); await passe(2); h.part(); await passe(0.4); vrai_('en partant, le vélo est rendu à plat', d.pentes.at(-1).pente === 0); vrai_('toujours aucune bousculade', d.bousculades === 0 && k.bousculades === 0);
console.log(fautes ? `${fautes} FAUTES` : 'tout est juste'); process.exit(fautes ? 1 : 0);
