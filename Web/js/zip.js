// Range plusieurs fichiers dans un seul, sans rien compresser : les photos le sont déjà.
const TABLE = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; ++k) n = n & 1 ? 0xEDB88320 ^ n >>> 1 : n >>> 1; return n >>> 0; });
const controle = o => { let c = 0xFFFFFFFF; for (let i = 0; i < o.length; ++i) c = TABLE[(c ^ o[i]) & 255] ^ c >>> 8; return (c ^ 0xFFFFFFFF) >>> 0; };

/** fichiers : [{ nom, octets }] ; quand : la date qu'ils porteront. */
export function zip(fichiers, quand = new Date()) {
  const heure = quand.getHours() << 11 | quand.getMinutes() << 5 | quand.getSeconds() >> 1, jour = quand.getFullYear() - 1980 << 9 | quand.getMonth() + 1 << 5 | quand.getDate();
  const morceaux = [], table = []; let ou = 0;
  const champs = (n, L) => { const v = new DataView(new ArrayBuffer(n)); let k = 0; for (const [taille, x] of L) { if (taille === 2) v.setUint16(k, x, true); else v.setUint32(k, x, true); k += taille; } return new Uint8Array(v.buffer); };
  for (const { nom, octets } of fichiers) {
    const n = new TextEncoder().encode(nom), commun = [[2, 20], [2, 0x0800], [2, 0], [2, heure], [2, jour], [4, controle(octets)], [4, octets.length], [4, octets.length], [2, n.length], [2, 0]]; // 0x0800 : noms en UTF-8
    morceaux.push(champs(30, [[4, 0x04034b50], ...commun]), n, octets);
    table.push(champs(46, [[4, 0x02014b50], [2, 0x0314], ...commun, [2, 0], [2, 0], [2, 0], [4, 0x81A40000], [4, ou]]), n);
    ou += 30 + n.length + octets.length;
  }
  const long = table.reduce((s, x) => s + x.length, 0);
  return new Blob([...morceaux, ...table, champs(22, [[4, 0x06054b50], [2, 0], [2, 0], [2, fichiers.length], [2, fichiers.length], [4, long], [4, ou], [2, 0]])], { type: 'application/zip' });
}
