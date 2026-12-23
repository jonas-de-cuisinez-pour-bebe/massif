// Un lot : beaucoup de formes de la même matière, dans un seul tampon, dessinées en un appel par vue (l'image, puis chaque carte d'ombre).
import { BufferAttribute, BufferGeometry, DataTexture, FloatType, Mesh, NearestFilter, RGBAFormat, RGFormat, Sphere, Vector3 } from '../../vendor/three.module.min.js';

export const VUES = 4, TIRS = 256; // l’image et trois cartes d’ombre ; au plus 256 formes différentes dans chacune
const LARGE = 1024;

const pixels = (v, large, haut, format, type = FloatType) => { const t = new DataTexture(v, large, haut, format, type); t.magFilter = t.minFilter = NearestFilter; t.generateMipmaps = false; t.needsUpdate = true; return t; };

/** Deux points par exemplaire : place et échelle, puis rotation. */
export class Exemplaires {
  constructor(n) { this.haut = Math.ceil(n * 2 / LARGE); this.v = new Float32Array(LARGE * this.haut * 4); this.texture = pixels(this.v, LARGE, this.haut, RGBAFormat); }
  pose(i, p, q, echelle = 1) { const o = i * 8, v = this.v; v[o] = p[0]; v[o + 1] = p[1]; v[o + 2] = p[2]; v[o + 3] = echelle; v[o + 4] = q[0]; v[o + 5] = q[1]; v[o + 6] = q[2]; v[o + 7] = q[3]; }
  change() { this.texture.needsUpdate = true; }
}

/** p : trois entiers par sommet, n : normale sur deux octets ; rend quatre entiers, la normale dans le dernier. */
export function placeEtNormale(p, n) {
  const k = p.length / 3, r = new Int16Array(k * 4);
  for (let i = 0; i < k; ++i) { r[i * 4] = p[i * 3]; r[i * 4 + 1] = p[i * 3 + 1]; r[i * 4 + 2] = p[i * 3 + 2]; r[i * 4 + 3] = n[i * 2] * 256 + n[i * 2 + 1]; }
  return new BufferAttribute(r, 4);
}

export class Lot {
  /** attributs : { nom: BufferAttribute } ; index : Uint32Array ; formes : [[premier sommet, premier indice, nombre, cx, cy, cz, rayon]…] ; pas : mètres par unité ;
   *  matiere(uniforms), ombre(uniforms) : fabriquent les matières ; capacite : exemplaires visibles au plus, toutes vues confondues. */
  constructor({ nom, attributs, index, formes, pas, exemplaires, matiere, ombre, capacite = 16384, vues = VUES }) {
    this.nom = nom; this.formes = formes; this.pas = pas; this.exemplaires = exemplaires;
    this.haut = Math.ceil((VUES * TIRS + capacite) / LARGE); this.liste = new Float32Array(LARGE * this.haut * 2); this.visibles = pixels(this.liste, LARGE, this.haut, RGFormat);
    this.max = LARGE * this.haut;
    const g = this.geometrie = new BufferGeometry();
    for (const k in attributs) g.setAttribute(k, attributs[k]);
    g.setIndex(new BufferAttribute(index, 1)); g.boundingSphere = new Sphere(new Vector3(), 1e6);
    this.maillages = Array.from({ length: vues }, (_, v) => {
      const u = { visibles: { value: this.visibles }, exemplaires: { value: exemplaires.texture }, vue: { value: v * TIRS }, pas: { value: pas } };
      const m = new Mesh(g, (v ? ombre : matiere)(u));
      m.name = nom; m.isBatchedMesh = true; m.frustumCulled = false; m.matrixAutoUpdate = m.matrixWorldAutoUpdate = false;
      m._multiDrawStarts = new Int32Array(TIRS); m._multiDrawCounts = new Int32Array(TIRS); m._multiDrawInstances = new Int32Array(TIRS); m._multiDrawCount = 0;
      m._matricesTexture = m._indirectTexture = m._colorsTexture = null; m.colorTexture = null; m.visible = false;
      return m;
    });
    this.debut();
  }
  /** Avant de choisir quoi dessiner : on repart de rien, pour toutes les vues ou pour certaines seulement. */
  debut() { this.n = VUES * TIRS; for (const m of this.maillages) { m._multiDrawCount = 0; m.visible = false; } this.triangles = 0; }
  /** Ouvre un tir : les exemplaires ajoutés ensuite auront cette forme. */
  tir(vue, forme) { this.vue = vue; this.forme = forme; this.premier = this.n; }
  ajoute(numero, parametre = 0) { if (this.n >= this.max) return; const o = this.n++ * 2; this.liste[o] = numero; this.liste[o + 1] = parametre; }
  ferme() {
    const k = this.n - this.premier; if (!k) return;
    const m = this.maillages[this.vue], i = m._multiDrawCount, f = this.formes[this.forme];
    if (i >= TIRS) { this.n = this.premier; return; }
    m._multiDrawStarts[i] = f[1] * 4; m._multiDrawCounts[i] = f[2]; m._multiDrawInstances[i] = k; m._multiDrawCount = i + 1; m.visible = true;
    this.liste[(this.vue * TIRS + i) * 2] = this.premier; this.triangles += f[2] / 3 * k;
  }
  fin() { this.visibles.needsUpdate = true; }
}

/** Au début du programme des sommets d'un lot. */
export const LOT = `
#ifndef GL_ANGLE_multi_draw
uniform int numeroTir;
#define gl_DrawID numeroTir
#endif
uniform sampler2D visibles, exemplaires; uniform int vue; uniform float pas;
vec2 case_(int i){return texelFetch(visibles,ivec2(i&1023,i>>10),0).rg;}
/** x : numéro de l'exemplaire, y : son paramètre */
vec2 exemplaire(){return case_(int(case_(vue+gl_DrawID).x)+gl_InstanceID);}
void place(float n,out vec4 A,out vec4 Q){int i=int(n)*2; ivec2 o=ivec2(i&1023,i>>10); A=texelFetch(exemplaires,o,0); Q=texelFetch(exemplaires,o+ivec2(1,0),0);}
`;
