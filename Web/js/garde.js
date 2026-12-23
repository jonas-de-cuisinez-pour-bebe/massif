// Ce que ce navigateur retient d'une visite à l'autre : les réglages, et les dernières sorties, pour qu'un onglet fermé n'emporte rien. Rien ne part ailleurs.
import { Journal } from './seance.js';

export const garde = {
  lit(nom) { try { return JSON.parse(localStorage.getItem('massif.' + nom)); } catch { return null; } },
  ecrit(nom, v) { try { if (v == null) localStorage.removeItem('massif.' + nom); else localStorage.setItem('massif.' + nom, JSON.stringify(v)); return true; } catch { return false; } }, // plein, ou interdit par le navigateur
};

const PAR = 240, SORTIES = 3; // points par morceau : on ne récrit que le dernier ; sorties gardées, la plus vieille s'en va
/** Les dernières sorties, rangées par petits morceaux et nommées d'après leur départ. Une nouvelle n'efface jamais la précédente. */
export class Memoire {
  departs = garde.lit('sorties') ?? []; n = 0; parti = 0;
  ecrit(nom, v) {
    while (!garde.ecrit(nom, v)) { if (garde.lit('carnet')) garde.ecrit('carnet', null); else if (this.departs[0] !== this.parti && this.departs.length > 1) this.oublie(this.departs[0]); else return false; } // plus de place : le carnet d'abord, puis la plus vieille
    return true;
  }
  /** Rend faux si le navigateur n'a pas la place. tete : ce que le jeu veut retrouver avec ({ parti, S, metres, monte, chrono, finie, prise }). */
  range(j, tete) {
    const p = tete.parti;
    if (this.parti !== p) {
      this.parti = p; this.n = 0;
      if (!this.departs.includes(p)) { this.departs.push(p); while (this.departs.length > SORTIES) this.oublie(this.departs[0]); this.ecrit('sorties', this.departs); }
    }
    let tient = true; for (let k = Math.max(0, Math.floor((this.n - 1) / PAR)); k * PAR < j.points.length; ++k) tient = this.ecrit(`sortie.${p}.${k}`, j.tranche(k * PAR, (k + 1) * PAR)) && tient;
    this.n = j.points.length; const { t, roule, travail, vmax, vrai } = j;
    return this.ecrit('sortie.' + p, { ...tete, quand: Date.now(), n: this.n, t, roule, travail, vmax, vrai }) && tient;
  }
  /** Le joueur l'a emportée, ou n'en veut plus : on ne la lui proposera pas une autre fois. */
  prend(p) { const o = garde.lit('sortie.' + p); if (o) garde.ecrit('sortie.' + p, { ...o, prise: true }); }
  /** La plus récente que personne n'a emportée : { journal, …tete }, ou null. */
  lit() {
    for (const p of [...this.departs].reverse()) {
      const o = garde.lit('sortie.' + p); if (!o || o.prise) continue;
      const points = []; for (let k = 0; k * PAR < o.n; ++k) points.push(...garde.lit(`sortie.${p}.${k}`) ?? []);
      if (points.length === o.n && o.n) return { ...o, journal: Journal.relit({ ...o, points }) };
    }
    return null;
  }
  oublie(p) { const n = garde.lit('sortie.' + p)?.n ?? 0; for (let k = 0; k * PAR <= n; ++k) garde.ecrit(`sortie.${p}.${k}`, null); garde.ecrit('sortie.' + p, null); this.departs = this.departs.filter(d => d !== p); garde.ecrit('sorties', this.departs); }
}
