// Le format des fichiers de l'île : un en-tête JSON, puis des tableaux de nombres rangés pour bien se comprimer. L'écriture est dans outils/paquet.mjs.
const TYPES = { i8: Int8Array, u8: Uint8Array, i16: Int16Array, u16: Uint16Array, i32: Int32Array, u32: Uint32Array, f32: Float32Array, f64: Float64Array };

/** Rend { meta, t } : ce que dit l'en-tête, et les tableaux par leur nom. */
export function deballe(tampon) {
  const long = new DataView(tampon).getUint32(0, true), tete = JSON.parse(new TextDecoder().decode(new Uint8Array(tampon, 4, long)));
  const o = new Uint8Array(tampon), t = {};
  let ou = 4 + long;
  for (const { nom, type, n, c, code } of tete.tableaux) {
    const T = TYPES[type], par = T.BYTES_PER_ELEMENT, total = n * c, v = new T(total);
    if (code === 'brut') { new Uint8Array(v.buffer).set(o.subarray(ou, ou + total * par)); ou += total * par; }
    else {
      // Chaque composante est rangée à la suite, octets faibles puis octets forts ; « ecart » : on garde l'écart avec la valeur précédente.
      for (let k = 0; k < c; ++k) {
        if (par === 1) {
          if (code === 'ecart') for (let i = 0, a = 0; i < n; ++i) { const z = o[ou + i]; a = (a + ((z >> 1) ^ -(z & 1))) & 255; v[i * c + k] = a; }
          else for (let i = 0; i < n; ++i) v[i * c + k] = o[ou + i];
        } else if (par === 2) {
          const h = ou + n;
          if (code === 'ecart') for (let i = 0, a = 0; i < n; ++i) { const z = o[ou + i] | o[h + i] << 8; a = (a + ((z >> 1) ^ -(z & 1))) & 65535; v[i * c + k] = a; }
          else for (let i = 0; i < n; ++i) v[i * c + k] = o[ou + i] | o[h + i] << 8;
        } else {
          const h = ou + n, g = h + n, f = g + n;
          if (code === 'ecart') for (let i = 0, a = 0; i < n; ++i) { const z = (o[ou + i] | o[h + i] << 8 | o[g + i] << 16 | o[f + i] << 24) >>> 0; a = (a + ((z >>> 1) ^ -(z & 1))) | 0; v[i * c + k] = a; }
          else for (let i = 0; i < n; ++i) v[i * c + k] = o[ou + i] | o[h + i] << 8 | o[g + i] << 16 | o[f + i] << 24;
        }
        ou += n * par;
      }
    }
    t[nom] = v;
  }
  return { meta: tete.meta, t };
}
/** Les triangles de plusieurs formes mises bout à bout. Chaque forme numérote ses sommets dans l'ordre où elle s'en sert : on ne garde que « combien avant le prochain nouveau ».
 *  formes : [{ v: premier sommet, i: premier indice, n: nombre d'indices }]. Rend les numéros dans le tableau commun. */
export function triangles(codes, formes) {
  const r = new Uint32Array(codes.length);
  for (const f of formes) {
    let neuf = 0;
    for (let k = f.i, fin = f.i + f.n; k < fin; ++k) { const c = codes[k]; r[k] = f.v + neuf - c; if (c === 0) ++neuf; }
  }
  return r;
}
