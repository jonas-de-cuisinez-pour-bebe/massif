// Un cycliste sur la route : puissance, pente, air et roulement. Portage de MsfPhysics.h.
import { borne } from './outils.js';
export const MASSE = 83, CRR = 0.004, CDA = 0.32, RHO = 1.2, RENDEMENT = 0.97;
export function avance(v, watts, pente, dt) {
  const a = Math.atan(pente), resiste = MASSE * 9.81 * (Math.sin(a) + CRR * Math.cos(a)) + 0.5 * RHO * CDA * v * v;
  const pousse = Math.min(watts * RENDEMENT / Math.max(v, 0.5), 90 + 0.25 * watts); // on n'appuie pas plus que son poids
  return borne(v + (pousse - resiste) / MASSE * dt, 0, 25);
}
/** Dans les virages serrés, on freine comme dans la vraie vie. */
export const allureVirage = courbe => Math.sqrt(5.2 / Math.max(1e-4, Math.abs(courbe)));
export const cadencePour = (watts, pente) => watts < 5 ? 0 : borne(88 - 260 * Math.max(0, pente) + watts * 0.02, 55, 110);
