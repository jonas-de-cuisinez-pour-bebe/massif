// Une fausse carte graphique : elle accepte tous les ordres, ne dessine rien, et contrôle ce qu'on lui donne. Elle sert à dérouler la vraie page, île comprise, là où il n'y a pas de carte graphique libre.
// À charger avant la page (voir chrome.mjs, option « avant »). window.fausse dit ce qui a été demandé et ce qui n'allait pas. window.sansGroupe = true : un navigateur qui ne sait pas grouper les dessins, comme Firefox.
(() => {
  const G = WebGL2RenderingContext, vrai = HTMLCanvasElement.prototype.getContext, S = window.fausse = { fautes: [], programmes: 0, octets: 0, appels: 0, tirs: 0, triangles: 0, images: 0 };
  const faute = t => { if (S.fautes.length < 40 && !S.fautes.includes(t)) S.fautes.push(t); };
  const GENRES = { float: 0x1406, vec2: 0x8B50, vec3: 0x8B51, vec4: 0x8B52, int: 0x1404, ivec2: 0x8B53, ivec3: 0x8B54, ivec4: 0x8B55, uint: 0x1405, bool: 0x8B56, mat2: 0x8B5A, mat3: 0x8B5B, mat4: 0x8B5C, sampler2D: 0x8B5E, samplerCube: 0x8B60, sampler2DShadow: 0x8B62, sampler3D: 0x8B5F, sampler2DArray: 0x8DC1 };
  const NOMBRES = { 0x1F02: 'WebGL 2.0 (fausse)', 0x8B8C: 'WebGL GLSL ES 3.00', 0x8872: 16, 0x8B4C: 16, 0x8B4D: 32, 0x0D33: 16384, 0x851C: 16384, 0x8869: 16, 0x8DFB: 1024, 0x8DFC: 30, 0x8DFD: 1024, 0x8D57: 4, 0x84FF: 16, 0x8A2F: 24, 0x8B9A: 0x1401, 0x8B9B: 0x1908 };
  const lie = {}; let vao = { a: [] }; const sansVao = vao, forme = [0, 0, 1, 1]; let programme = null;
  const entrees = (src, mot) => { // les « uniform » ou les « in » d'un programme, tableaux compris
    let s = src.replace(/\/\*[\s\S]*?\*\//g, '').replace(/\/\/.*/g, ''); if (!window.sansGroupe) s = s.replace(/#ifndef GL_ANGLE_multi_draw[\s\S]*?#endif/g, ''); const L = [];
    for (const [, genre, noms] of s.matchAll(new RegExp(`(?:^|[;}\\n\\s])${mot}\\s+(?:(?:flat|lowp|mediump|highp)\\s+)*(\\w+)\\s+([^;(){}]+);`, 'g'))) for (const n of noms.split(',')) { const [, nom, taille] = n.trim().match(/^(\w+)(?:\[(.+)\])?$/) ?? []; if (!nom) { faute(`entrée illisible : ${n}`); continue; } if (!GENRES[genre]) faute(`genre inconnu : ${genre} ${nom}`); L.push({ nom, name: taille ? nom + '[0]' : nom, type: GENRES[genre], size: taille ? +taille : 1 }); }
    return L;
  };
  const fini = (v, quoi) => { if (v === undefined || v === null) return faute(`${quoi} : rien`); if (typeof v === 'number' || typeof v === 'boolean') { if (!Number.isFinite(+v)) faute(`${quoi} : ${v}`); return; } for (const x of v) if (!Number.isFinite(x)) return faute(`${quoi} : contient ${x}`); };
  const plages = new Map(); // plus grand sommet d'une suite de triangles, calculé une fois
  const tire = (mode, nombre, type, debut, exemplaires) => {
    const b = vao.i; S.tirs++; S.triangles += nombre / 3 * exemplaires;
    if (!b) return faute('tir sans suite de triangles'); if (!(nombre > 0) || !(exemplaires > 0) || nombre % 3) faute(`tir vide ou bancal : ${nombre} points, ${exemplaires} exemplaires`);
    const par = type === 0x1405 ? 4 : 2; if (debut + nombre * par > b.taille) return faute(`tir hors du tampon : ${debut} + ${nombre * par} sur ${b.taille}`);
    const c = `${b.n}:${debut}:${nombre}`; let haut = plages.get(c); if (haut === undefined && b.v) { haut = 0; for (let k = debut / par, f = k + nombre; k < f; ++k) if (b.v[k] > haut) haut = b.v[k]; plages.set(c, haut); }
    for (const e of programme.entrees) { const a = vao.a[e.lieu]; if (!a?.ouvert) { faute(`entrée ${e.nom} sans donnée`); continue; } const pas = a.pas || a.taille * a.octets; if (haut * pas + a.debut + a.taille * a.octets > a.b.taille) faute(`${e.nom} : sommet ${haut} au-delà de ${a.b.taille / pas}`); }
  };
  let compte = 0; const objet = () => ({ n: ++compte });
  const M = {
    getContextAttributes: () => ({ alpha: false, antialias: false, depth: false, stencil: false, premultipliedAlpha: true, preserveDrawingBuffer: false, powerPreference: 'high-performance' }),
    getExtension: n => n === 'WEBGL_multi_draw' ? window.sansGroupe ? null : { multiDrawElementsInstancedWEBGL: (mode, C, c, type, D, d, E, e, n) => { S.appels++; for (let i = 0; i < n; ++i) tire(mode, C[c + i], type, D[d + i], E[e + i]); }, multiDrawElementsWEBGL: (mode, C, c, type, D, d, n) => { S.appels++; for (let i = 0; i < n; ++i) tire(mode, C[c + i], type, D[d + i], 1); } }
      : n === 'EXT_texture_filter_anisotropic' ? { TEXTURE_MAX_ANISOTROPY_EXT: 0x84FE, MAX_TEXTURE_MAX_ANISOTROPY_EXT: 0x84FF } : /^(EXT_color_buffer_float|EXT_color_buffer_half_float|OES_texture_float_linear|EXT_float_blend)$/.test(n) ? {} : null,
    getParameter: p => p === 0x0BA2 || p === 0x0C10 ? new Int32Array(forme) : NOMBRES[p] ?? 0, getShaderPrecisionFormat: () => ({ precision: 23, rangeMin: 127, rangeMax: 127 }), isContextLost: () => false, getError: () => 0,
    createBuffer: objet, createTexture: objet, createFramebuffer: objet, createRenderbuffer: objet, createSampler: objet, createQuery: objet, createVertexArray: () => ({ a: [], n: ++compte }), createShader: type => ({ type, n: ++compte }), createProgram: () => ({ s: [], n: ++compte }),
    shaderSource: (s, t) => { s.t = t; }, getShaderSource: s => s.t, attachShader: (p, s) => { p.s.push(s); }, getShaderParameter: () => true, getShaderInfoLog: () => '', getProgramInfoLog: () => '', bindAttribLocation: (p, i, n) => { (p.lieux ??= {})[n] = i; },
    linkProgram: p => {
      const [v, f] = [p.s.find(s => s.type === 0x8B31).t, p.s.find(s => s.type === 0x8B30).t]; S.programmes++; let libre = 0; const pris = new Set(Object.values(p.lieux ?? {}));
      p.entrees = entrees(v, 'in').map(e => { let lieu = p.lieux?.[e.nom]; if (lieu === undefined) { while (pris.has(libre)) ++libre; pris.add(lieu = libre); } return { ...e, lieu }; });
      const vus = new Map(); for (const u of [...entrees(v, 'uniform'), ...entrees(f, 'uniform')]) { const a = vus.get(u.nom); if (a && a.type !== u.type) faute(`${u.nom} : deux genres différents`); vus.set(u.nom, u); } p.u = [...vus.values()]; p.poses = new Set();
      const sortent = new Set([...v.replace(/\/\/.*/g, '').matchAll(/(?:^|[;}\n\s])(?:flat\s+)?out\s+(?:highp\s+)?\w+\s+([^;(){}]+);/g)].flatMap(m => m[1].split(',').map(x => x.trim()))); for (const e of entrees(f, 'in')) if (!sortent.has(e.nom)) faute(`${e.nom} : lu par les points, jamais écrit par les sommets`);
    },
    getProgramParameter: (p, q) => q === 0x8B86 ? p.u.length : q === 0x8B89 ? p.entrees.length : true, getActiveUniform: (p, i) => p.u[i], getActiveAttrib: (p, i) => p.entrees[i], getUniformLocation: (p, nom) => { const u = p.u.find(u => u.name === nom || u.nom === nom); return u ? { p, u } : null; }, getAttribLocation: (p, nom) => p.entrees.find(e => e.nom === nom)?.lieu ?? -1,
    useProgram: p => { programme = p; }, bindVertexArray: v => { vao = v ?? sansVao; }, bindBuffer: (c, b) => { lie[c] = b; if (c === 0x8893) vao.i = b; },
    bufferData: (c, v, usage) => { const b = c === 0x8893 ? vao.i : lie[c]; b.taille = typeof v === 'number' ? v : v.byteLength; S.octets += b.taille; if (c === 0x8893) b.v = v; }, bufferSubData: () => {},
    enableVertexAttribArray: i => { (vao.a[i] ??= {}).ouvert = true; }, disableVertexAttribArray: i => { (vao.a[i] ??= {}).ouvert = false; }, vertexAttribPointer: (i, taille, type, normal, pas, debut) => { Object.assign(vao.a[i] ??= {}, { b: lie[0x8892], taille, octets: { 0x1400: 1, 0x1401: 1, 0x1402: 2, 0x1403: 2 }[type] ?? 4, pas, debut }); }, vertexAttribIPointer: (i, taille, type, pas, debut) => { M.vertexAttribPointer(i, taille, type, false, pas, debut); },
    drawElements: (mode, n, type, d) => { S.appels++; tire(mode, n, type, d, 1); }, drawElementsInstanced: (mode, n, type, d, e) => { S.appels++; tire(mode, n, type, d, e); }, drawArrays: () => { S.appels++; S.tirs++; },
    checkFramebufferStatus: () => 0x8CD5, viewport: (x, y, l, h) => { for (const v of [x, y, l, h]) if (!Number.isFinite(v)) faute(`fenêtre de dessin : ${[x, y, l, h]}`); }, readPixels: (x, y, l, h, f, t, v) => { if (!v) return; if (v instanceof Float32Array) v.fill(0.5); else for (let i = 0; i < v.length; ++i) v[i] = i % 4 === 3 ? 255 : 90 + (i >> 14) % 120; },
    texStorage2D: (c, e, f, l, h) => { if (!(l > 0) || !(h > 0)) faute(`image de taille ${l} x ${h}`); S.images++; },
    texSubImage2D: (...a) => { if (a.length === 9 && a[8] && a[8].BYTES_PER_ELEMENT) { const [, , , , l, h, f, , v] = a, n = { 0x1908: 4, 0x8227: 2, 0x1903: 1, 0x1907: 3 }[f] ?? 0; if (n && v.length < l * h * n) faute(`image ${l} x ${h} : ${v.length} valeurs au lieu de ${l * h * n}`); } },
  };
  for (const n of ['1f', '2f', '3f', '4f', '1i', '2i', '3i', '4i', '1ui']) M['uniform' + n] = (l, ...v) => { if (l) for (const x of v) fini(x, l.u.nom); };
  for (const n of ['1fv', '2fv', '3fv', '4fv', '1iv', '2iv', '3iv', '4iv']) M['uniform' + n] = (l, v) => { if (!l) return; fini(v, l.u.nom); if (v.length < parseInt(n) * l.u.size) faute(`${l.u.nom} : ${v.length} nombres au lieu de ${parseInt(n) * l.u.size}`); };
  for (const n of [2, 3, 4]) M[`uniformMatrix${n}fv`] = (l, t, v) => { if (l) { fini(v, l.u.nom); if (v.length < n * n * l.u.size) faute(`${l.u.nom} : matrice trop courte`); } };
  const rien = () => {}, cartes = new WeakMap();
  HTMLCanvasElement.prototype.getContext = function (genre, ...r) {
    if (genre !== 'webgl2') return vrai.call(this, genre, ...r);
    if (!cartes.has(this)) cartes.set(this, new Proxy({ canvas: this, drawingBufferColorSpace: 'srgb' }, { get: (o, k) => k in o ? o[k] : k in M ? M[k] : typeof G[k] === 'number' ? G[k] : typeof k === 'string' && k in G.prototype ? rien : undefined, set: (o, k, v) => { o[k] = v; return true; } }));
    return cartes.get(this);
  };
})();
