// Le langage Bluetooth commun des home trainers (FTMS) et des capteurs de puissance (CPS). Portage de MsfFtms.h. Les messages arrivent en DataView.
import { borne } from './outils.js';

class Lecture {
  constructor(d) { this.d = d; this.i = 0; this.bon = true; }
  u8() { if (this.i >= this.d.byteLength) { this.bon = false; return 0; } return this.d.getUint8(this.i++); }
  u16() { const a = this.u8(); return a | this.u8() << 8; }
  s16() { const a = this.u16(); return a > 32767 ? a - 65536 : a; }
  saute(k) { while (k-- > 0) this.u8(); }
}
/** Une mesure reçue. Valeur négative : l'appareil ne la donne pas dans ce message. */
const rien = () => ({ watts: -1, cadence: -1, kmh: -1 });

/** Indoor Bike Data (2AD2) : les drapeaux disent quels champs suivent. Un message tronqué est ignoré. */
export function velo(d) {
  const r = new Lecture(d), m = rien(), f = r.u16();
  if (!(f & 1)) m.kmh = r.u16() * 0.01;
  if (f & 2) r.saute(2);                 // vitesse moyenne
  if (f & 4) m.cadence = r.u16() * 0.5;
  if (f & 8) r.saute(2);                 // cadence moyenne
  if (f & 16) r.saute(3);                // distance
  if (f & 32) r.saute(2);                // résistance
  if (f & 64) m.watts = Math.max(0, r.s16());
  return r.bon ? m : rien();
}
/** Cycling Power Measurement (2A63) : la cadence se déduit de deux passages de la manivelle c = { vue, tours, temps, rpm, depuis }. */
export const manivelle = () => ({ vue: false, tours: 0, temps: 0, rpm: 0, depuis: 0 });
export function puissance(d, c, maintenant) {
  const r = new Lecture(d), m = rien(), f = r.u16();
  m.watts = Math.max(0, r.s16());
  if (f & 1) r.saute(1);                 // équilibre gauche-droite
  if (f & 4) r.saute(2);                 // couple cumulé
  if (f & 16) r.saute(6);                // tours de roue
  if (f & 32) {
    const tours = r.u16(), temps = r.u16();
    if (!r.bon) return rien();
    const dt = (temps - c.temps) & 0xFFFF, dn = (tours - c.tours) & 0xFFFF; // les compteurs repartent de zéro
    if (c.vue && dn > 0 && dn < 20 && dt > 0) { c.rpm = dn * 61440 / dt; c.depuis = maintenant; }
    else if (maintenant - c.depuis > 2.5) c.rpm = 0;
    c.vue = true; c.tours = tours; c.temps = temps;
    m.cadence = Math.min(c.rpm, 200);
  }
  return r.bon ? m : rien();
}
/** Zwift Click : message 23, un nombre dont chaque bit à zéro est un bouton enfoncé. F000 le +, 0F00 le -, 00F0 les lettres, 000F les flèches. */
export function boutons(d) {
  const n = d.byteLength;
  if (n < 3 || d.getUint8(0) !== 0x23 || d.getUint8(1) !== 0x08) return 0;
  let m = 0;
  for (let i = 2; i < n && i < 7; ++i) { const b = d.getUint8(i); if (i < 5) m |= (b & 127) << 7 * (i - 2); if (!(b & 128)) break; }
  return ~m & 0xFFFF;
}
/** Set Indoor Bike Simulation Parameters (commande 11) : sans vent ; pente en fraction (0,05 = 5 %), roulement, air en kg/m. */
export function pente(g, crr, cw) {
  const o = new Uint8Array(7), s = arrondi(borne(g, -0.4, 0.4) * 10000);
  o[0] = 0x11; o[3] = s & 0xFF; o[4] = (s >> 8) & 0xFF;
  o[5] = arrondi(borne(crr, 0, 0.0255) * 10000); o[6] = arrondi(borne(cw, 0, 2.55) * 100);
  return o;
}
/** Comme std::lround : les demis s'éloignent de zéro. */
const arrondi = x => x < 0 ? -Math.floor(-x + 0.5) : Math.floor(x + 0.5);
