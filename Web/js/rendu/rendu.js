// La fabrique d'images : ombres du soleil, île en haute lumière avec bords lissés, éclat, puis couleurs finales. Tout le reste du jeu ne connaît que Rendu.dessine().
import {
  WebGLRenderer, WebGLRenderTarget, WebGLCubeRenderTarget, DepthTexture, Texture, DataTexture, Data3DTexture, Camera, Scene, Mesh, BufferGeometry, BufferAttribute, RawShaderMaterial, GLSL3, Sphere, Vector3,
  HalfFloatType, UnsignedByteType, UnsignedShortType, UnsignedIntType, FloatType, RGBAFormat, RGBFormat, RedFormat, DepthFormat, LinearFilter, LinearMipmapLinearFilter, NearestFilter, RepeatWrapping, ClampToEdgeWrapping,
  LessEqualCompare, NoColorSpace, SRGBColorSpace, LinearSRGBColorSpace, NoBlending, CustomBlending, OneFactor, SrcAlphaFactor, AddEquation, DoubleSide,
} from '../../vendor/three.module.min.js';
import { U, SOLEIL, CASCADES, TETE } from './commun.js';
import { Lot } from './lot.js';
import { tourne } from '../outils.js';

/** L'éclat de la version Unreal : six flous en cloche, de plus en plus larges. Pour chacun, sa force, puis son écart type en part de la largeur de l'image. */
export const HALO = [[.3465, .00104], [.138, .00346], [.1176, .0069], [.066, .0346], [.066, .104], [.061, .221]].map(([f, l]) => [f * .45 / 6, l]);
/** Chez nous, huit images réduites de moitié en moitié : chaque flou se partage entre les deux qui l'encadrent. t : le côté d'un point réduit, en points de l'image. */
const ETAGES = 8;
export function partage(large, halo = HALO) {
  const t = i => 4 << i, V = [], P = Array(ETAGES).fill(0); let bas = 1.25, haut = 8 / 3;
  for (let i = 0; i < ETAGES; ++i) { if (i) { bas += 1.25 * t(i - 1) ** 2; haut += 2 / 3 * t(i) ** 2; } V.push(bas + haut); }
  for (const [f, l] of halo) { const v = (l * large) ** 2; let i = 0; while (i < ETAGES - 2 && v > V[i + 1]) ++i; const k = Math.min(1, Math.max(0, (v - V[i]) / (V[i + 1] - V[i]))); P[i] += f * (1 - k); P[i + 1] += f * k; }
  return P;
}
/** Piqué des photos : à cette valeur, leurs détails ont la même force que dans la version Unreal. */
const PIQUE = .5;
/** Un seul triangle qui couvre toute l'image. */
const VOILE = new BufferGeometry(); VOILE.setAttribute('position', new BufferAttribute(new Float32Array([-1, -1, 3, -1, -1, 3]), 2)); VOILE.boundingSphere = new Sphere(new Vector3(), 1e6);
const PLEIN = 'precision highp float; in vec2 position; out vec2 vU; void main(){vU=position*.5+.5; gl_Position=vec4(position,0.,1.);}';

/** La caméra du jeu : on lui donne une place, une orientation et un champ ; elle sait aussi ce qu'elle voit. */
export class Oeil {
  constructor() { this.camera = new Camera(); this.camera.matrixAutoUpdate = this.camera.matrixWorldAutoUpdate = false; this.p = [0, 0, 0]; this.d = [1, 0, 0]; this.r = [0, 1, 0]; this.h = [0, 0, 1]; }
  /** p : place, en mètres ; q : orientation du jeu ; champ : en degrés, donné pour une image 16:9 dont on garde la hauteur ; format : largeur / hauteur. haut : le champ est celui de la hauteur. */
  vise(p, q, champ, format, haut = false, pres = 0.2, loin = 14000) {
    const d = tourne(q, [1, 0, 0]), r = tourne(q, [0, 1, 0]), h = tourne(q, [0, 0, 1]), t = Math.tan(champ * Math.PI / 360) / (haut ? 1 : 16 / 9);
    this.p = p; this.d = d; this.r = r; this.h = h; this.fy = 1 / t; this.fx = this.fy / format; this.grand = Math.max(this.fx, this.fy);
    this.nx = 1 / Math.sqrt(1 + this.fx * this.fx); this.ny = 1 / Math.sqrt(1 + this.fy * this.fy); this.pres = pres;
    const c = this.camera, k = p => a => a[0] * p[0] + a[1] * p[1] + a[2] * p[2], e = k(p);
    c.matrixWorld.set(r[0], h[0], -d[0], p[0], r[1], h[1], -d[1], p[1], r[2], h[2], -d[2], p[2], 0, 0, 0, 1);
    c.matrixWorldInverse.set(r[0], r[1], r[2], -e(r), h[0], h[1], h[2], -e(h), -d[0], -d[1], -d[2], e(d), 0, 0, 0, 1);
    const a = -(loin + pres) / (loin - pres), b = -2 * loin * pres / (loin - pres);
    c.projectionMatrix.set(this.fx, 0, 0, 0, 0, this.fy, 0, 0, 0, 0, a, b, 0, 0, -1, 0); c.projectionMatrixInverse.copy(c.projectionMatrix).invert();
    // Direction de chaque point de l'image, pour le ciel : colonnes droite, haut, devant
    U.rayons.value.set(r[0] / this.fx, h[0] / this.fy, d[0], r[1] / this.fx, h[1] / this.fy, d[1], r[2] / this.fx, h[2] / this.fy, d[2]);
  }
  /** Une boule touche-t-elle l'image ? */
  voit(x, y, z, rayon) {
    const a = x - this.p[0], b = y - this.p[1], c = z - this.p[2], { d, r, h } = this, f = a * d[0] + b * d[1] + c * d[2];
    if (f < this.pres - rayon) return false;
    if (Math.abs(a * r[0] + b * r[1] + c * r[2]) * this.fx - f > rayon / this.nx) return false;
    return Math.abs(a * h[0] + b * h[1] + c * h[2]) * this.fy - f <= rayon / this.ny;
  }
}

// ---------------------------------------------------------------- Ombres
const W = SOLEIL.toArray(), A = Math.hypot(W[0], W[1]), X = [-W[1] / A, W[0] / A, 0], Y = [W[1] * X[2] - W[2] * X[1], W[2] * X[0] - W[0] * X[2], W[0] * X[1] - W[1] * X[0]];
const vers = (a, p) => a[0] * p[0] + a[1] * p[1] + a[2] * p[2];
/** Une carte d'ombre : un carré de terrain vu depuis le soleil. */
export class Ombre {
  constructor(i, rayon, cote, avant) {
    this.i = i; this.rayon = rayon; this.cote = cote; this.avant = avant;
    this.cible = new WebGLRenderTarget(cote, cote, { format: RedFormat, type: UnsignedByteType, minFilter: NearestFilter, magFilter: NearestFilter, generateMipmaps: false });
    const d = this.cible.depthTexture = new DepthTexture(cote, cote, UnsignedShortType); d.format = DepthFormat; d.compareFunction = LessEqualCompare; d.minFilter = d.magFilter = LinearFilter;
    this.scene = new Scene(); this.scene.matrixWorldAutoUpdate = false;
    this.camera = new Camera(); this.camera.matrixAutoUpdate = this.camera.matrixWorldAutoUpdate = false;
    U.ombreT.value[i].set(1 / cote, 2.2 * rayon / cote, 0, 0); // taille d'un point, décalage le long de la normale
  }
  /** La place autour du point c (en mètres) : par pas d'un point de la carte, pour que les bords ne grouillent pas. */
  place(c) {
    const pas = 2 * this.rayon / this.cote, x = Math.round(vers(X, c) / pas) * pas, y = Math.round(vers(Y, c) / pas) * pas, w = Math.round(vers(W, c)), haut = w + this.rayon + 70, bas = w - this.rayon - 20, r = this.rayon, e = haut - bas;
    this.x = x; this.y = y; this.w = w;
    const m = this.camera.matrixWorldInverse.identity(), p = this.camera.projectionMatrix;
    p.set(X[0] / r, X[1] / r, X[2] / r, -x / r, Y[0] / r, Y[1] / r, Y[2] / r, -y / r, -2 * W[0] / e, -2 * W[1] / e, -2 * W[2] / e, 2 * haut / e - 1, 0, 0, 0, 1);
    U.ombreM.value[this.i].set(X[0] / r / 2, X[1] / r / 2, X[2] / r / 2, .5 - x / r / 2, Y[0] / r / 2, Y[1] / r / 2, Y[2] / r / 2, .5 - y / r / 2, -W[0] / e, -W[1] / e, -W[2] / e, haut / e, 0, 0, 0, 1);
    return m;
  }
  /** Une boule peut-elle faire de l'ombre dans la carte ? */
  voit(x, y, z, rayon) {
    const r = this.rayon + rayon;
    return Math.abs(X[0] * x + X[1] * y + X[2] * z - this.x) < r && Math.abs(Y[0] * x + Y[1] * y + Y[2] * z - this.y) < r && W[0] * x + W[1] * y + W[2] * z > this.w - r;
  }
}

/** Ce que le relief cache du soleil, vu de dessus : 1 au soleil, 0 à l'ombre. Le soleil ne bouge pas, on le calcule une fois. */
export function ombreDuRelief(ile, cote = 582) {
  const v = new Uint8Array(cote * cote), S = 291, H = new Float32Array(S * S); for (let i = 0; i < S * S; ++i) H[i] = ile.hauteurs[i];
  const g = (x, y) => { const u = Math.min(Math.max((x + 1450) / 10, 0), 289.999), w = Math.min(Math.max((y + 1450) / 10, 0), 289.999), i = u | 0, j = w | 0, f = u - i, k = w - j, a = j * S + i; return (H[a] * (1 - f) + H[a + 1] * f) * (1 - k) + (H[a + S] * (1 - f) + H[a + S + 1] * f) * k; };
  const pas = 9, dx = W[0] / A * pas, dy = W[1] / A * pas, dz = W[2] / A * pas; let haut = 0; for (const h of H) haut = Math.max(haut, h);
  for (let j = 0; j < cote; ++j) for (let i = 0; i < cote; ++i) {
    const x0 = ((i + .5) / cote - .5) * 2910, y0 = ((j + .5) / cote - .5) * 2910; let x = x0, y = y0, z = g(x0, y0) + .4, m = 1;
    for (let k = 1; z < haut && k < 90; ++k) { x += dx; y += dy; z += dz; const e = (z - g(x, y)) / (k * pas) * 26 + .5; if (e < m) { m = e; if (m <= 0) break; } } // bord flou : le soleil a une taille
    v[j * cote + i] = Math.max(0, Math.min(1, m)) * 255;
  }
  const t = new DataTexture(v, cote, cote, RedFormat, UnsignedByteType); t.minFilter = t.magFilter = LinearFilter; t.wrapS = t.wrapT = ClampToEdgeWrapping; t.unpackAlignment = 1; t.needsUpdate = true;
  return t;
}

// ---------------------------------------------------------------- Images de matière
export async function image(tampon, nom, anisotropie) {
  const b = await createImageBitmap(new Blob([tampon], { type: 'image/avif' }), { premultiplyAlpha: 'none', colorSpaceConversion: 'none' });
  const t = new Texture(b); t.name = nom; t.flipY = false; t.premultiplyAlpha = false; t.colorSpace = nom === 'feuilles' ? SRGBColorSpace : NoColorSpace;
  t.wrapS = RepeatWrapping; t.wrapT = nom === 'nuages' ? ClampToEdgeWrapping : RepeatWrapping; t.magFilter = LinearFilter; t.minFilter = LinearMipmapLinearFilter; t.generateMipmaps = true;
  t.anisotropy = nom === 'nuages' || nom === 'bruits' ? 1 : anisotropie; t.needsUpdate = true;
  return t;
}

export class Rendu {
  constructor(toile) {
    const r = this.r = new WebGLRenderer({ canvas: toile, antialias: false, alpha: false, depth: false, stencil: false, powerPreference: 'high-performance' });
    r.autoClear = false; r.info.autoReset = false; r.outputColorSpace = LinearSRGBColorSpace; r.setPixelRatio(1); r.debug.checkShaderErrors = true;
    this.gl = r.getContext(); this.groupe = Lot.groupe = !!r.extensions.get('WEBGL_multi_draw');
    this.scene = new Scene(); this.scene.matrixWorldAutoUpdate = false; this.oeil = new Oeil();
    this.ombres = [new Ombre(0, 11, 2048, 4), new Ombre(1, 40, 2048, 26), new Ombre(2, 130, 2048, 100)];
    this.ombres.forEach((o, i) => { U['ombre' + i].value = o.cible.depthTexture; });
    this.passes = new Scene(); this.passes.matrixWorldAutoUpdate = false; this.ecran = new Mesh(VOILE); this.ecran.frustumCulled = false; this.ecran.matrixAutoUpdate = false; this.passes.add(this.ecran);
    this.plat = new Camera(); this.plat.matrixAutoUpdate = this.plat.matrixWorldAutoUpdate = false;
    this.finesse = 1.5; this.compte = 0;
    this.prepareFin();
  }
  /** Taille de l'image à l'écran, en vrais points ; finesse : points calculés par point de la page. */
  taille(l, h, ratio) {
    this.l = l; this.h = h; this.ratio = ratio; const L = Math.max(1, Math.round(l * ratio)), H = Math.max(1, Math.round(h * ratio));
    if (this.L !== L || this.H !== H) { this.L = L; this.H = H; this.r.setSize(L, H, false); }
    this.regle(this.finesse);
  }
  regle(finesse) {
    this.finesse = Math.min(finesse, this.ratio);
    if (this.somme) return; // une photo se tire : finPhoto() remettra l'image à la taille de l'écran
    const k = this.finesse, w = Math.max(2, Math.round(this.l * k / 2) * 2), h = Math.max(2, Math.round(this.h * k / 2) * 2);
    this.cible = this.redimensionne(this.cible, w, h); U.taille.value.set(w, h);
  }
  nouvelleCible(w, h) {
    const c = new WebGLRenderTarget(w, h, { samples: 4, format: RGBAFormat, type: HalfFloatType, minFilter: LinearFilter, magFilter: LinearFilter, generateMipmaps: false, depthBuffer: true, stencilBuffer: false });
    c.texture.colorSpace = NoColorSpace; return c;
  }
  redimensionne(c, w, h) { if (c && c.width === w && c.height === h) return c; if (c) c.setSize(w, h); else c = this.nouvelleCible(w, h); this.etages(w, h); return c; }
  etages(w, h) {
    this.eclats ??= []; this.parts = partage(w);
    for (let i = 0; i < ETAGES; ++i) {
      const a = Math.max(1, Math.round(w / (4 << i))), b = Math.max(1, Math.round(h / (4 << i)));
      if (this.eclats[i]) this.eclats[i].setSize(a, b);
      else { const c = this.eclats[i] = new WebGLRenderTarget(a, b, { format: RGBAFormat, type: HalfFloatType, minFilter: LinearFilter, magFilter: LinearFilter, generateMipmaps: false, depthBuffer: false }); c.texture.colorSpace = NoColorSpace; }
    }
  }

  matiere(points, uniforms, plus = {}) { return new RawShaderMaterial({ glslVersion: GLSL3, vertexShader: PLEIN, fragmentShader: 'precision highp float; precision highp sampler2D; precision highp sampler3D; in vec2 vU; layout(location=0) out vec4 s;\n' + points, uniforms, depthTest: false, depthWrite: false, blending: NoBlending, ...plus }); }
  prepareFin() {
    const v = x => ({ value: x });
    // Éclat : on réduit l'image quatre fois, puis de moitié en moitié, et on remonte en additionnant.
    this.reduit = this.matiere(`uniform sampler2D t; uniform vec2 p; uniform float premier;
vec3 l(vec2 o){vec3 c=texture(t,vU+o*p).rgb; if(premier>.5){c=c/max(1.-max(c.r,max(c.g,c.b)),.004); c*=1./(1.+max(c.r,max(c.g,c.b))*.02);} return c;}
void main(){s=vec4((l(vec2(-1.,-1.))+l(vec2(1.,-1.))+l(vec2(-1.,1.))+l(vec2(1.,1.)))*.25,1.);}`, { t: v(null), p: v([0, 0]), premier: v(0) });
    this.monte = this.matiere(`uniform sampler2D t; uniform vec2 p; uniform float k, deja;
void main(){vec3 c=texture(t,vU).rgb*4.; c+=(texture(t,vU+vec2(p.x,0.)).rgb+texture(t,vU-vec2(p.x,0.)).rgb+texture(t,vU+vec2(0.,p.y)).rgb+texture(t,vU-vec2(0.,p.y)).rgb)*2.;
c+=texture(t,vU+p).rgb+texture(t,vU-p).rgb+texture(t,vU+vec2(p.x,-p.y)).rgb+texture(t,vU+vec2(-p.x,p.y)).rgb; s=vec4(c/16.*k,deja);}`, { t: v(null), p: v([0, 0]), k: v(1), deja: v(1) }, { blending: CustomBlending, blendSrc: OneFactor, blendDst: SrcAlphaFactor, blendEquation: AddEquation });
    this.fin = this.matiere(`uniform sampler2D t, eclat; uniform sampler3D couleurs; uniform float graine, brut, sombre;
float alea(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031+graine); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z);}
void main(){vec3 c=texture(t,vU).rgb;
 c=c/max(1.-max(c.r,max(c.g,c.b)),.002);
 if(brut<.5||brut>1.5) c+=texture(eclat,vU).rgb;
 if(brut>.5){s=vec4(c,1.); return;}
 vec2 q=(vU*2.-1.)*.28; float v=1./(1.+dot(q,q)); c*=v*v; // les bords, un peu plus sombres
 c=texture(couleurs,log2(1.+64.*max(c,vec3(0.)))*(32./33./log2(3073.))+.5/33.).rgb; c=pow(clamp(c,0.,1.),vec3(1./2.2)); // voir poseCouleurs
 c+=(alea(gl_FragCoord.xy)+alea(gl_FragCoord.xy+71.7)-1.)*.011; s=vec4(c*sombre,1.);}`, { t: v(null), eclat: v(null), couleurs: v(null), graine: v(0), brut: v(0), sombre: v(1) });
  }
  /** Attend que la carte graphique ait vraiment fini : pour mesurer, jamais en temps normal. */
  attend() { const gl = this.gl; this.r.setRenderTarget(null); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, this.point ??= new Uint8Array(4)); }
  passe(m, cible) { this.ecran.material = m; this.r.setRenderTarget(cible); this.r.render(this.passes, this.plat); }

  /** Les couleurs finales : une table qui donne, pour 33 x 33 x 33 lumières, la réponse de l'image d'Unreal avec les réglages du jeu. De 0 à 48, plus serrée dans les sombres. */
  poseCouleurs({ meta: { cote: n }, t: { table } }) {
    const v = new Uint16Array(n * n * n * 4); for (let i = 0; i < n * n * n; ++i) { v.set(table.subarray(i * 3, i * 3 + 3), i * 4); v[i * 4 + 3] = 0x3c00; }
    const c = new Data3DTexture(v, n, n, n); c.format = RGBAFormat; c.type = HalfFloatType; c.minFilter = c.magFilter = LinearFilter; c.colorSpace = NoColorSpace; c.needsUpdate = true; this.r.initTexture(c); this.fin.uniforms.couleurs.value = c;
  }
  /** Le ciel, pris une fois pour toutes : ce qu'il éclaire (neuf nombres par couleur) et ce qui s'y reflète. */
  capteCiel(matiere) {
    const n = 128, c = new WebGLCubeRenderTarget(n, { format: RGBAFormat, type: HalfFloatType, minFilter: LinearMipmapLinearFilter, magFilter: LinearFilter, generateMipmaps: true }); c.texture.colorSpace = NoColorSpace;
    const F = [[0, 0, 1, 0, -1, 0, -1, 0, 0], [0, 0, -1, 0, -1, 0, 1, 0, 0], [1, 0, 0, 0, 0, 1, 0, 1, 0], [1, 0, 0, 0, 0, -1, 0, -1, 0], [1, 0, 0, 0, -1, 0, 0, 0, 1], [-1, 0, 0, 0, -1, 0, 0, 0, -1]]; // lignes de la matrice : x, y, z d'après (s, t, 1)
    const L = Array.from({ length: 9 }, () => [0, 0, 0]), v = new Float32Array(n * n * 4), avant = U.rayons.value.clone(); let total = 0;
    F.forEach((m, f) => {
      U.rayons.value.set(...m); c.texture.generateMipmaps = f === 5; this.ecran.material = matiere; this.r.setRenderTarget(c, f); this.r.render(this.passes, this.plat);
      const plat = new WebGLRenderTarget(n, n, { format: RGBAFormat, type: FloatType, minFilter: NearestFilter, magFilter: NearestFilter, depthBuffer: false }); // relecture : une copie à plat
      this.passe(matiere, plat); this.r.readRenderTargetPixels(plat, 0, 0, n, n, v); plat.dispose();
      for (let j = 0; j < n; ++j) for (let i = 0; i < n; ++i) {
        const s = (i + .5) / n * 2 - 1, t = (j + .5) / n * 2 - 1, k = 1 / Math.sqrt(1 + s * s + t * t), w = 4 * k * k * k / (n * n), x = (m[0] * s + m[1] * t + m[2]) * k, y = (m[3] * s + m[4] * t + m[5]) * k, z = (m[6] * s + m[7] * t + m[8]) * k, o = (j * n + i) * 4;
        const B = [.282095, .488603 * y, .488603 * z, .488603 * x, 1.092548 * x * y, 1.092548 * y * z, .315392 * (3 * z * z - 1), 1.092548 * x * z, .546274 * (x * x - y * y)];
        for (let q = 0; q < 9; ++q) for (let e = 0; e < 3; ++e) L[q][e] += v[o + e] * B[q] * w;
        total += w;
      }
    });
    const K = [.282095, .488603, .488603, .488603, 1.092548, 1.092548, .315392, 1.092548, .546274], E = [1, 2 / 3, 2 / 3, 2 / 3, 1 / 4, 1 / 4, 1 / 4, 1 / 4, 1 / 4]; // rendu mat : chaque étage est adouci, puis divisé par pi
    U.sh.value.forEach((s, q) => s.set(...L[q].map(x => x * K[q] * E[q] * 4 * Math.PI / total)));
    U.rayons.value.copy(avant); U.reflets.value = c.texture; this.r.setRenderTarget(null);
  }

  // ---------------------------------------------------------------- Photos
  /** Une photo : plusieurs images décalées d'une fraction de point, additionnées. */
  debutPhoto(l, h) {
    const f = { format: RGBAFormat, type: HalfFloatType, minFilter: NearestFilter, magFilter: NearestFilter, depthBuffer: false, generateMipmaps: false };
    this.somme ??= new WebGLRenderTarget(l, h, f); this.tirage ??= new WebGLRenderTarget(l, h, { ...f, type: UnsignedByteType });
    this.redimensionne(this.cible, l, h); U.taille.value.set(l, h); this.r.setRenderTarget(this.somme); this.r.clear(true, false, false);
  }
  posePhoto(k, n) {
    const P = this.oeil.camera.projectionMatrix.elements, { width, height } = this.cible, suite = b => { let r = 0, f = 1; for (let i = k + 1; i; i = Math.floor(i / b)) r += (f /= b) * (i % b); return r - .5; };
    P[8] = 2 * suite(2) / width; P[9] = 2 * suite(3) / height;
    Object.assign(this.fin, { blending: CustomBlending, blendSrc: OneFactor, blendDst: OneFactor, blendEquation: AddEquation });
    this.dessine({ refait: () => k === 0, vers: this.somme, sombre: 1 / n }); this.fin.blending = NoBlending; P[8] = P[9] = 0;
  }
  /** La photo, sur une toile. */
  developpe() {
    const { width: l, height: h } = this.somme, o = new Uint8Array(l * h * 4), t = document.createElement('canvas');
    this.copie ??= this.matiere(`uniform sampler2D t; uniform float k; void main(){ivec2 T=textureSize(t,0), q=ivec2(gl_FragCoord.xy), m=T-1; q.y=m.y-q.y;
#define L(x,y) texelFetch(t,clamp(q+ivec2(x,y),ivec2(0),m),0).rgb
vec3 c=L(0,0), a=L(1,0), b=L(-1,0), d=L(0,1), e=L(0,-1), f=(c*4.+(a+b+d+e)*2.+L(1,1)+L(-1,1)+L(1,-1)+L(-1,-1))/16.; s=vec4(clamp(c+(c-f)*k,0.,1.),1.);}`, { t: { value: null }, k: { value: PIQUE } }); // seize images additionnées sont très douces : on leur rend du piqué
    this.copie.uniforms.t.value = this.somme.texture; this.passe(this.copie, this.tirage); this.r.readRenderTargetPixels(this.tirage, 0, 0, l, h, o);
    t.width = l; t.height = h; t.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(o.buffer), l, h), 0, 0); return t;
  }
  finPhoto() { this.somme?.dispose(); this.tirage?.dispose(); this.somme = this.tirage = null; this.regle(this.finesse); }

  /** Une image. refait(i) : faut-il redessiner la carte d'ombre i ? brut : la lumière telle quelle, pour les mesures (2 : avec l'éclat). */
  dessine({ refait = () => true, vers = null, cible = this.cible, brut = false, sombre = 1 } = {}) {
    const r = this.r, gl = this.gl; r.info.reset();
    for (const o of this.ombres) if (refait(o.i)) {
      r.setRenderTarget(o.cible);
      if (!o.nu) { o.nu = true; gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, null, 0); } // seule la profondeur nous sert
      r.clear(false, true, false); r.render(o.scene, o.camera);
    }
    r.setRenderTarget(cible); r.clear(true, true, false); r.render(this.scene, this.oeil.camera);
    const E = cible === this.cible ? this.eclats : null;
    if (E) {
      const R = this.reduit.uniforms, M = this.monte.uniforms;
      for (let i = 0; i < ETAGES; ++i) { const s = i ? E[i - 1] : cible; R.t.value = s.texture; R.p.value = [1 / s.width, 1 / s.height]; R.premier.value = i ? 0 : 1; if (!i) this.reduit.uniforms.p.value = [1 / s.width, 1 / s.height]; this.passe(this.reduit, E[i]); }
      for (let i = ETAGES - 1; i > 0; --i) { M.t.value = E[i].texture; M.p.value = [1 / E[i].width, 1 / E[i].height]; M.k.value = i === ETAGES - 1 ? this.parts[i] : 1; M.deja.value = this.parts[i - 1]; this.passe(this.monte, E[i - 1]); } // chaque étage : ce qu'il a déjà, dosé, plus tout ce qui vient des plus larges
      this.fin.uniforms.eclat.value = E[0].texture;
    }
    const F = this.fin.uniforms; F.t.value = cible.texture; F.graine.value = Math.random(); F.brut.value = +brut; F.sombre.value = sombre;
    this.passe(this.fin, vers); this.compte++;
  }
}
