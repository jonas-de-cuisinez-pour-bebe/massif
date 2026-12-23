// Seulement le plan de l'île : 355 ko au lieu de 22 Mo.
import { deballe } from '/js/paquet.js';
export const paquet = async () => null;
export async function charge(premier, dit) { const r = await fetch('/monde/ile.bin.gz'), b = await r.blob(); dit(0.5, 1e5, 2e5); const t = await new Response(b.stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer(); dit(1, 2e5, 2e5); return { ile: deballe(t) }; }
