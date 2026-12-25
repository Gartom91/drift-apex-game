// Gdzie stoją budynki-symbole i kładki w Neonie: node Tools/symbole.mjs <gra> <trasa>; wypisuje s, stronę i gotowe oko do Tools/slady.sh
import path from 'node:path'; import { headless } from './headless.mjs';
const [, , GAME, ID = 'neon'] = process.argv, H = await headless(path.resolve(GAME), true), w = H.world(ID), p = w.path;
for (const b of w.buildings.filter((b) => b.mark || b.bridge).sort((a, c) => a.s - c.s)) { const back = b.mark ? 42 : 34, s0 = Math.max(2, b.s - back), q = p.at(b.s), o = ((b.x - q.cx) * q.lx + (b.z - q.cz) * q.lz); console.log(`${b.mark || 'kladka'}\ts ${b.s.toFixed(0)}\tstrona ${b.side}\tH ${b.H.toFixed(0)}\toko ${s0.toFixed(0)};${(-b.side * 3).toFixed(0)};1.7;${b.s.toFixed(0)};${b.mark ? (o * 0.8).toFixed(0) : 0};${b.mark ? Math.min(17, b.H * 0.3).toFixed(0) : 8};${b.mark ? 80 : 70}`); }
await H.close(); process.exit(0);
