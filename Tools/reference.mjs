// Nagrywa wzorce z oryginalnej gry: wejścia i stan auta krok po kroku (240 Hz), trasy, teren, bariery, uszkodzenia i punktację.
// node Tools/reference.mjs <folder oryginalnej gry> [plik wyjściowy]
import path from 'node:path'; import fs from 'node:fs'; import { fileURLToPath } from 'node:url'; import { headless } from './headless.mjs';
const GAME = path.resolve(process.argv[2]), OUT = process.argv[3] || path.join(path.dirname(fileURLToPath(import.meta.url)), 'reference.bin'), H = await headless(GAME), { L } = H;
const { CarPhysics, PHYS_DT: DT } = await L('/src/physics/car.js'), { CARS, CAR_IDS } = await L('/src/cars/specs.js'), { LEVELS } = await L('/src/physics/levels.js'), { GROUND } = await L('/src/physics/ground.js'), { KeySteer } = await L('/src/core/keysteer.js'), { clamp, rng } = await L('/src/core/util.js'), { Simulation } = await L('/src/physics/simulation.js'), { DriftBot } = await L('/src/physics/bot.js'), { Damage } = await L('/src/physics/damage.js'), { Scoring } = await L('/src/game/scoring.js'), { Comeback } = await L('/src/game/comeback.js');
const parts = [], put = (name, a) => { const n = Buffer.from(name), h = Buffer.alloc(8); h.writeUInt32LE(n.length, 0); h.writeUInt32LE(a.length, 4); parts.push(h, n, Buffer.from(Float64Array.from(a).buffer)); };
const GR = ['dry', 'wet', 'snow', 'mud'], MU = { dry: 1, wet: 0.84, mud: 0.56, snow: 0.46 };
// ── plac: wejścia i stan ──
const pad = (name, id, level, T, v0, script, ground = 'dry') => {
  const c = new CarPhysics(CARS[id], {}, LEVELS[level].assist), n = Math.round(T / DT), I = [], O = []; c.level = level; c.muTrack = MU[ground]; c.road = GROUND[ground]; c.reset(0, 0, 0, v0); const env = { gx: 0, gz: 0, surf: [0, 0, 0, 0] };
  for (let i = 0; i < n; i++) { const q = script(i * DT, c, i); I.push(q.throttle, q.brake, q.steer, q.handbrake); c.step(q, env); O.push(c.x, c.z, c.yaw, c.vx, c.vz, c.r, c.steer, c.rpm, c.gear, c.beta, c.speed); }
  put(`pad/${name}/${id}/${level}/${ground}/meta`, [CAR_IDS.indexOf(id), level, LEVELS[level].assist, MU[ground], GR.indexOf(ground), v0, n]); put(`pad/${name}/${id}/${level}/${ground}/in`, I); put(`pad/${name}/${id}/${level}/${ground}/out`, O);
};
for (const id of CAR_IDS) for (const L of [0, 1, 2]) {
  pad('0-100', id, L, 14, 0, () => ({ throttle: 1, brake: 0, steer: 0, handbrake: 0 })); pad('100-0', id, L, 6, 100 / 3.6, () => ({ throttle: 0, brake: 1, steer: 0, handbrake: 0 }));
  for (const v of [50, 80]) { const ks = new KeySteer(); pad(`turn${v}`, id, L, 9, v / 3.6, (t, c) => ({ throttle: clamp((v / 3.6 - c.speed) * 0.8 + 0.25, 0, 1), brake: 0, steer: ks.update(t > 0.3 ? 1 : 0, c.speed, DT), handbrake: 0 })); }
  for (const g of GR) { const ks = new KeySteer(), q = [], goal = 33; let thr = 1; pad('drift', id, L, 7, 17, (t, c, i) => { // ten sam kierowca co tests/keys.mjs: klawisze zero-jedynkowe, reakcja po 0,17 s
    q.push([c.beta * 57.3, c.r]); const [b, r] = q[Math.max(0, i - Math.round(0.17 / DT))]; let dir = 0, hb = 0, up = 1; if (t < 0.55) { dir = 1; hb = t > 0.12 ? 1 : 0; } else { const e = b + goal, k = e * 0.05 - (r - 0.75) * 0.85; dir = k > 0.22 ? 1 : k < -0.22 ? -1 : 0; up = Math.abs(b) < goal + 20 ? 1 : 0; }
    thr += clamp((up ? 1 : 0) - thr, -9 * DT, 7 * DT); return { throttle: thr, brake: 0, handbrake: hb, steer: ks.update(dir, c.speed, DT) }; }, g); }
}
// ── trasy ──
for (const id in H.TRACKS) if (!id.startsWith('endless_')) { const p = new H.TrackPath(H.TRACKS[id]); if (id === 'endless') p.extend(5000); for (const k of ['x', 'y', 'z', 'h', 'k', 'hw', 'g']) put(`track/${id}/${k}`, p[k]);
  const S = new Simulation(p, CARS.s13x, {}, 0, 1), still = { throttle: 0, brake: 0, steer: 0, handbrake: 0 }, P = []; for (let s = 20; s < (p.finishS ?? p.length) - 20; s += 20) for (const d of [0, 2.1, -2.1]) { S.pitch = -0.35; S.rollRoad = 0.3; S.car.yaw += 1; S.place(s, 0, d); const a = { ...S.update(0, still) }, b = S.update(1 / 60, still); P.push(a.x, a.y, a.z, a.yaw, a.pitch, a.rollRoad, b.yaw, b.pitch, b.rollRoad); } put(`place/${id}`, P); }
// ── teren i bariery ──
const TY = ['none', 'cones', 'plastic', 'tyres', 'blocks', 'metal', 'stone', 'jersey', 'wall', 'bridge', 'tunnel', 'bank', 'wood', 'hay'], worlds = {};
for (const id in H.TRACKS) if (!id.startsWith('endless')) { const w = (worlds[id] = H.world(id)); if (!w.th.night) { const E = []; for (let s = 0; s < w.path.length; s += 20) for (const side of [1, -1]) { const e = w.edge(s, side); E.push(TY.indexOf(e.t), e.dh, e.dl); } put(`edge/${id}`, E); } }
const grid = (w) => { w.scatter = function* () {}; w.tileAt = (x, z) => { const a = Math.floor(x / 48), b = Math.floor(z / 48), k = a + ',' + b; if (!w.tiles.has(k)) w.tiles.set(k, w.buildTile(a, b) ?? undefined); }; const g = w.groundAt.bind(w); w.groundAt = (x, z) => { w.tileAt(x, z); return g(x, z); }; return w; };
{ const w = grid(worlds.akiyama), r = rng(7), G = []; for (let i = 0; i < 3000; i++) { const f = w.path.at(20 + r() * (w.path.length - 40)), d = (r() - 0.5) * 90, x = f.cx + f.lx * d, z = f.cz + f.lz * d; G.push(x, z, w.groundAt(x, z)); } put('ground/akiyama', G); }
// ── przejazd całej trasy: bot, bariery, teren, punktacja ──
const lap = (id, level, withWorld, noise = 0) => {
  const nr = rng(noise);
  const w = grid(H.world('akiyama')), p = w.path, S = new Simulation(p, CARS[id], {}, LEVELS[level].assist, 1), bot = new DriftBot(S), O = [], sc = new Scoring([]); S.car.level = level; if (withWorld) { S.ground = (x, z) => w.groundAt(x, z); S.edge = (s, d) => w.edge(s, d); } sc.reset(45); let i = 0;
  const cb = new Comeback(); let was = false, backs = 0; while (S.s < p.finishS && i < 240 * 400) { // kolejność jak w src/game/race.js
    if (cb.update(DT) === 'move') { const at = clamp((S.off ? S.offS : S.s) - 4, 6, p.finishS - 6); S.place(at, 0, 0); S.update(0, bot.input); backs++; }
    if (cb.frozen) { bot.update(DT); bot.held = 0; } else { const q = bot.update(DT); if (cb.on) q.throttle = q.brake = q.handbrake = 0; if (noise) { S.car.x += (nr() - 0.5) * 2e-13; S.car.z += (nr() - 0.5) * 2e-13; } S.step(q); if (!S.off && !cb.on) sc.update(DT, S); if (S.off && !was) sc.fail('POZA TRASĄ'); was = S.off; if (i % 4 === 3) S.hits.length = 0; if (S.off && S.offT > 2.5 && cb.start()) sc.fail('RESET'); }
    if (i % 24 === 0) O.push(S.s, S.car.x, S.car.y, S.car.z, S.car.yaw, S.car.speed, S.car.beta, S.off ? 1 : 0); i++; } sc.bank(); return { O, i, sc, backs };
};
for (const [name, id, level, withWorld] of [['twarde', 's13x', 1, 0], ['swiat', 's13x', 1, 1], ['swiat', 's13x', 0, 1], ['swiat', 'hannya', 2, 1]]) {
  const { O, i, sc, backs } = lap(id, level, withWorld), C = []; // próba kontrolna: ten sam oryginał z szumem 1e-13 m w każdym kroku (tyle wynoszą zaokrąglenia na tej trasie), 8 losowań
  for (let q = 1; q <= 8; q++) { const K = lap(id, level, withWorld, q); let t = -1; for (let j = 0; j < Math.min(O.length, K.O.length); j += 8) if (Math.hypot(K.O[j + 1] - O[j + 1], K.O[j + 2] - O[j + 2], K.O[j + 3] - O[j + 3]) > 0.01) { t = (j / 8) * 24 * DT; break; } C.push(t, K.i * DT, K.sc.total, K.backs); }
  put(`lap/${name}/${id}/${level}/meta`, [CAR_IDS.indexOf(id), level, LEVELS[level].assist, withWorld, i, i * DT, sc.total, sc.best, backs]); put(`lap/${name}/${id}/${level}/out`, O); put(`lap/${name}/${id}/${level}/control`, C); const T = C.filter((_, k) => k % 4 === 0), D = C.filter((_, k) => k % 4 === 1);
  console.log(`okrążenie ${name} ${id} poziom ${level}: ${(i * DT).toFixed(2)} s, powroty: ${backs}; kontrola: rozjazd po [${T.map((t) => t.toFixed(0))}] s, czasy [${D.map((t) => t.toFixed(2))}]`);
}
// ── wypadnięcie z trasy i powrót klawiszem R ──
{ const w = grid(H.world('akiyama')), p = w.path, O = []; let outs = 0; for (let s0 = 100; s0 < 4200; s0 += 97) for (const da of [-0.75, 0.75]) {
  for (const e of w.edges?.values() || []) { e.dmg = 0; e.holes.length = 0; e.push = null; } const S = new Simulation(p, CARS.s13x, {}, 0, 1); S.car.level = 1; S.ground = (x, z) => w.groundAt(x, z); S.edge = (s, d) => w.edge(s, d); S.place(s0, 30); const c = S.car; c.yaw += da; c.vx = Math.sin(c.yaw) * 30; c.vz = Math.cos(c.yaw) * 30;
  const inp = { throttle: 0.6, brake: 0, steer: Math.sign(da), handbrake: 0 }; let was = 0; for (let i = 0; i < 480; i++) { S.step(inp); was ||= S.off ? 1 : 0; } outs += was; const at = clamp((S.off ? S.offS : S.s) - 4, 6, p.finishS - 6), b = [c.x, c.y, c.z, c.yaw, c.speed, was]; inp.steer = 0; S.place(at, 0, 0); const v = S.update(0, inp); O.push(s0, da, ...b, v.x, v.y, v.z, v.yaw, v.pitch, v.rollRoad); }
  put('off/akiyama', O); console.log(`wypadnięć: ${outs} z ${O.length / 14}`); }
// ── uszkodzenia ──
{ const r = rng(11), O = []; for (const id of CAR_IDS) { const D = new Damage(CARS[id], 0.8); for (let i = 0; i < 60; i++) { const v = r() * 18, a = r() * 6.283, x = (r() - 0.5) * 2, z = (r() - 0.5) * 4.4, thin = r() < 0.3; D.hit(v, x, z, Math.sin(a), Math.cos(a), thin); D.update(0.5, r(), r() * 40); O.push(CAR_IDS.indexOf(id), v, x, z, Math.sin(a), Math.cos(a), thin ? 1 : 0, D.front, D.rear, D.left, D.right, D.cool, D.heat, D.toe, D.drag, D.down, D.rub, D.power, ...D.grip, ...D.lamp, D.glass ? 1 : 0, +D.lost.wing, +D.lost.mirrorL, +D.lost.mirrorR); if (i % 20 === 19) D.reset(); } } put('damage', O); }
fs.writeFileSync(OUT, Buffer.concat(parts)); console.log('zapisano', OUT, (Buffer.concat(parts).length / 1e6).toFixed(1), 'MB'); await H.close(); process.exit(0);
