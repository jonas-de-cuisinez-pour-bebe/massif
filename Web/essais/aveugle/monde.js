// L'île sans ses images : la route, le relief et les lieux, rien d'autre.
import { Ile } from '/js/ile.js';
export class Monde {
  constructor(d) { const { meta: m, t } = d.ile; this.ile = new Ile({ tour: m.tour, minZ: m.minZ, maxZ: m.maxZ, lieux: m.lieux, route: t.route, T: t.T, rivage: t.rivage, plage: t.plage, hauteurs: Float64Array.from(t.hauteurs, h => h / 1000) }); this.croises = [500, 2100, 4300].map(S => ({ S })); }
  async fabrique(rendu, pas) { for (let k = 0; k < 4; ++k) await pas(k); }
  vit() {} joueur() {} choisit() {} cycliste() {}
}
