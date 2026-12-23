// Écrit les fichiers de l'île ; la lecture est dans js/paquet.js.
import { gzipSync, constants } from 'node:zlib';
import { writeFileSync } from 'node:fs';
const NOMS = new Map([[Int8Array, 'i8'], [Uint8Array, 'u8'], [Int16Array, 'i16'], [Uint16Array, 'u16'], [Int32Array, 'i32'], [Uint32Array, 'u32'], [Float32Array, 'f32'], [Float64Array, 'f64']]);

export class Paquet {
  constructor(meta = {}) { this.meta = meta; this.tableaux = []; this.corps = []; }
  /** c : valeurs par élément ; code : brut, plans ou ecart. */
  ajoute(nom, v, c = 1, code = 'ecart') {
    const type = NOMS.get(v.constructor), n = v.length / c, par = v.BYTES_PER_ELEMENT;
    if (!Number.isInteger(n)) throw Error(`${nom} : ${v.length} valeurs pour ${c} par élément`);
    if (type[0] === 'f') code = 'brut';
    this.tableaux.push({ nom, type, n, c, code });
    if (code === 'brut') { this.corps.push(Buffer.from(v.buffer, v.byteOffset, v.byteLength)); return this; }
    const o = Buffer.alloc(v.byteLength), bits = par * 8;
    let ou = 0;
    for (let k = 0; k < c; ++k, ou += n * par) {
      let a = 0;
      for (let i = 0; i < n; ++i) {
        let z = v[i * c + k];
        if (code === 'ecart') { const x = z; let d = x - a; d = bits === 32 ? d | 0 : (d << (32 - bits)) >> (32 - bits); z = (d << 1) ^ (d >> 31); a = x; }
        for (let b = 0; b < par; ++b) o[ou + b * n + i] = (z >>> (8 * b)) & 255;
      }
    }
    this.corps.push(o);
    return this;
  }
  octets() {
    const tete = Buffer.from(JSON.stringify({ meta: this.meta, tableaux: this.tableaux })), long = Buffer.alloc(4);
    long.writeUInt32LE(tete.length);
    return Buffer.concat([long, tete, ...this.corps]);
  }
  ecrit(fichier) {
    const o = this.octets(), z = gzipSync(o, { level: 9, memLevel: 9, windowBits: 15, strategy: constants.Z_DEFAULT_STRATEGY });
    writeFileSync(fichier, z);
    return [o.length, z.length];
  }
}
