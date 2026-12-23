// Petits calculs communs. Les mêmes que dans la version Unreal, au chiffre près : essais/logique.mjs les compare.
export const borne = (x, a, b) => x < a ? a : x < b ? x : b;
export const entre = (a, b, t) => a + (b - a) * t;
export const lisse = (a, b, x) => { const t = borne((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
export const reste = x => x - Math.floor(x);
/** Se rapproche d'un but, d'autant plus vite qu'il est loin. */
export function versBut(x, but, dt, vitesse) {
  const d = but - x;
  return d * d < 1e-8 ? but : x + d * borne(dt * vitesse, 0, 1);
}
/** L'heure du jeu, en secondes. Un essai peut l'avancer, pour jouer une longue sortie en une minute. */
export const horloge = { avance: 0, t: () => performance.now() / 1000 + horloge.avance };
export const DEG = 180 / Math.PI, TOUR = Math.PI * 2;

// --- Vecteurs [x, y, z] : x vers l'est, y vers le sud, z vers le haut, comme dans le jeu d'origine
export const plus = (a, b, k = 1) => [a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k];
export const moins = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
export const norme = a => Math.sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
export function unite(a) { const c = a[0] * a[0] + a[1] * a[1] + a[2] * a[2]; if (c === 1) return a; if (c < 1e-8) return [0, 0, 0]; const k = 1 / Math.sqrt(c); return [a[0] * k, a[1] * k, a[2] * k]; }

/** Orientation d'après ses trois angles, en degrés : tangage, lacet, roulis. Rend un quaternion [x, y, z, w]. */
export function quat(tangage, lacet, roulis) {
  const k = Math.PI / 360, sp = Math.sin(tangage * k), cp = Math.cos(tangage * k), sy = Math.sin(lacet * k), cy = Math.cos(lacet * k), sr = Math.sin(roulis * k), cr = Math.cos(roulis * k);
  return [cr * sp * sy - sr * cp * cy, -cr * sp * cy - sr * cp * sy, cr * cp * sy - sr * sp * cy, cr * cp * cy + sr * sp * sy];
}
/** Angles [tangage, lacet] d'une direction, en degrés. */
export const cap = d => [Math.atan2(d[2], Math.sqrt(d[0] * d[0] + d[1] * d[1])) * DEG, Math.atan2(d[1], d[0]) * DEG];
/** a puis b : la rotation qui applique d'abord b, ensuite a. */
export const quatFois = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
export function tourne(q, v) {
  const [x, y, z, w] = q, tx = 2 * (y * v[2] - z * v[1]), ty = 2 * (z * v[0] - x * v[2]), tz = 2 * (x * v[1] - y * v[0]);
  return [v[0] + w * tx + (y * tz - z * ty), v[1] + w * ty + (z * tx - x * tz), v[2] + w * tz + (x * ty - y * tx)];
}
