// Barwy, ekspozycja i winieta każdej trasy z src/world/themes.js → Content/Drift/grades.json. node Tools/export-grades.mjs <folder oryginalnej gry>
import fs from 'node:fs'; import path from 'node:path'; import { pathToFileURL, fileURLToPath } from 'node:url';
const L = (p) => import(pathToFileURL(path.join(path.resolve(process.argv[2]), p)).href), { THEMES } = await L('src/world/themes.js'), { TRACKS } = await L('src/track/tracks.js'), c = (v) => v.toArray().map((x) => +x.toFixed(6)), o = {};
for (const t of Object.values(TRACKS)) { const g = THEMES[t.theme].grade; o[t.id] = { exposure: g.exposure, sat: g.sat, contrast: g.contrast, bloom: g.bloom, vignette: g.vignette, lift: c(g.lift), gain: c(g.gain) }; }
o.garage = { exposure: 1, sat: 1.04, contrast: 1.07, bloom: 0.1, vignette: 0.42, lift: [0.012, 0.012, 0.018], gain: [1, 0.985, 0.96] }; // src/game/garage.js
fs.writeFileSync(path.join(path.dirname(fileURLToPath(import.meta.url)), '../Content/Drift/grades.json'), JSON.stringify(o, null, 1)); console.log(Object.keys(o).join(' '));
