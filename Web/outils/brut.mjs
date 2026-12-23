// Lit l'export brut du jeu Unreal : monde.json dit ce qu'il y a, monde.brut contient les nombres.
import { readFileSync, openSync, readSync, fstatSync, closeSync } from 'node:fs';
export function brut(dossier) {
  const j = JSON.parse(readFileSync(dossier + '/monde.json', 'utf8')), f = openSync(dossier + '/monde.brut', 'r'), octets = fstatSync(f).size;
  /** Un tableau : type (Float64Array…), [début, nombre], et combien de valeurs par élément. */
  const lit = (Type, [debut, nombre], par = 1) => {
    const n = nombre * par * Type.BYTES_PER_ELEMENT, b = new ArrayBuffer(n), v = new Uint8Array(b);
    for (let i = 0; i < n;) i += readSync(f, v, i, Math.min(n - i, 1 << 28), debut + i);
    return new Type(b);
  };
  return { j, lit, octets, ferme: () => closeSync(f) };
}
/** L'île, telle que js/ile.js l'attend. */
export function ile({ j, lit }) {
  const i = j.ile, F = Float64Array;
  return { tour: i.tour, minZ: i.minZ, maxZ: i.maxZ, route: lit(F, i.route, 3), T: lit(F, i.T), rivage: lit(F, i.rivage), plage: lit(F, i.plage), hauteurs: lit(F, i.hauteurs), lieux: j.lieux };
}
