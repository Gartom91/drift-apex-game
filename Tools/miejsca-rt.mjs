// Ile miejsc na różnice między sąsiednimi pikselami potrzebuje w promieniach każdy materiał (DaxRt w Shaders/Engine.ush): T odczyty obrazów, S inne różnice, H wysokości.
// To główny koszt path tracingu: przy stałych 128 miejscach klatka trwała 16 ms, więc każdy plik materiału dostaje własne rozmiary. Górna granica, liczona bez pomijania rozgałęzień.
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath, pathToFileURL } from 'node:url';
const S = path.join(path.dirname(fileURLToPath(import.meta.url)), '..', 'Shaders');
const functions = (src) => { src = src.replace(/\/\/[^\n]*/g, ''); const out = {}; for (const m of src.matchAll(/(?:^|[;}\n])\s*(?:static |inline )?(?:float\d?|void|bool|int|half\d?|uint)\s+(\w+)\s*\([^;{]*?\)\s*\{/g)) { let i = m.index + m[0].length, d = 1; const a = i; while (d && i < src.length) d += { '{': 1, '}': -1 }[src[i++]] || 0; out[m[1]] ??= src.slice(a, i); } return out; };
const BASE = { TX: [1, 0, 0], dFdx: [0, 1, 0], dFdy: [0, 1, 0], fwidth: [0, 2, 0], DAX_DX: [0, 1, 0], DAX_DY: [0, 1, 0], nUV: [0, 4, 0], bumpN: [0, 2, 2], nUVw: [1, 0, 0], bumpW: [0, 0, 2], dXY: [1, 0, 0] };
export function sizes() {
  const C = {}; for (const f of fs.readdirSync(S)) if (f.endsWith('.ush') && f !== 'Engine.ush') for (const [k, v] of Object.entries(functions(fs.readFileSync(path.join(S, f), 'utf8')))) C[k] ??= v;
  const cost = (src, L, memo, seen) => { const t = [0, 0, 0]; for (const m of src.matchAll(/\b(\w+)\s*\(/g)) { const k = m[1]; let c = Object.hasOwn(BASE, k) ? BASE[k] : null; if (!c) { const b = Object.hasOwn(L, k) ? L[k] : Object.hasOwn(C, k) ? C[k] : null; if (!b || seen.includes(k)) continue; c = memo[k] ??= cost(b, L, memo, [...seen, k]); } c.forEach((x, i) => { t[i] += x; }); } return t; };
  const of = (file) => { const L = functions(fs.readFileSync(file, 'utf8')), memo = {}, r = [0, 0, 0]; for (const k in L) cost(L[k], L, memo, [k]).forEach((x, i) => { r[i] = Math.max(r[i], x); }); return r; };
  const out = []; const walk = (d) => { for (const e of fs.readdirSync(d, { withFileTypes: true })) { const p = path.join(d, e.name); if (e.isDirectory()) walk(p); else if (e.name.endsWith('.ush')) out.push([p, of(p)]); } }; walk(path.join(S, 'Mat'));
  for (const f of ['Car', 'Wheel', 'Glass', 'Cabin', 'Cabhand', 'Trees', 'Cactus', 'Life', 'Rock', 'Fx', 'Garage']) out.push([path.join(S, f + '.ush'), of(path.join(S, f + '.ush'))]); return out;
}
/** FINE: z ilu cm widać drobne wypukłości materiału. REAL: zmierzone na obrazie zużycie materiałów, w których większość kodu to wykluczające się rozgałęzienia. */
const FINE = { leaf: 3500, fir: 3500, fern: 2500, shrub: 2500, leafs: 2500, plant: 2500, ground: 8000, road: 9000, snow: 8000, curb: 5000, metal: 5000, painted: 5000, container: 6000, roof: 9000, tyre: 4000, barrier: 5000, concrete: 7000, stone: 6000, stump: 4000 };
const REAL = { bldg: [34, 8, 2], bldgp: [34, 8, 2] };
/** Wpisuje rozmiary na początek plików. */
export function stamp() {
  let n = 0; for (const [f, z] of sizes()) { const [t, s, h] = REAL[path.basename(f, ".ush")] ?? z; const L = `#define DAX_NT ${Math.min(96, Math.max(1, t))}\n#define DAX_NS ${Math.min(40, Math.max(1, s))}\n#define DAX_NH ${Math.max(1, h)}\n${FINE[path.basename(f, '.ush')] ? `#define DAX_FINE ${FINE[path.basename(f, '.ush')]}\n` : ''}`, a = fs.readFileSync(f, 'utf8'), b = a.replace(/(?:#define DAX_(?:N[TSH]|FINE) \d+\r?\n)+/, '').replace(/\bnUV\(normal, ?-vViewPosition,/g, 'nUVw(normal,').replace(/\bbumpN\(normal, ?-vViewPosition,/g, 'bumpW(normal,'), i = b.search(/^#include|^#pragma once/m), at = /^#pragma once/.test(b.slice(i)) ? i + b.slice(i).indexOf('\n') + 1 : i; const c = b.slice(0, at) + L + b.slice(at); if (c !== a) { fs.writeFileSync(f, c); n++; } } return n;
}
if (import.meta.url === pathToFileURL(process.argv[1] ?? '').href) { if (process.argv[2] === 'wpisz') console.log(`Zmienione pliki: ${stamp()}`); else for (const [f, [t, s, h]] of sizes().sort((a, b) => b[1][0] + b[1][1] - a[1][0] - a[1][1])) console.log(`T ${t}  S ${s}  H ${h}  ${path.relative(S, f)}`); }
