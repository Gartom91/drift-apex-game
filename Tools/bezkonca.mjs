// Trasa bez końca w każdym z 7 typów mapy. Oryginał ma jedną, stałą, w scenerii Akiyamy; gra w UE losuje typ i przy każdym starcie układa z odcinków nową drogę (DriftCore/Route.cpp).
// Tutaj powstaje bank odcinków jednego typu: te same klocki zakrętów, szerokości, nawierzchnia i reguły otoczenia co na zwykłej trasie. Zasady, dzięki którym odcinki pasują do siebie w dowolnej kolejności:
//  * każdy odcinek zaczyna się i kończy prostą dokładnie w kierunku −z, więc ułożenie drogi to samo przesuwanie, bez obrotów;
//  * łączenia leżą na granicy kwadratów terenu (z co 48 m) i na granicy odcinków drogi (s co 40 m), a w osi x na oczku siatki terenu (2/3 m);
//  * droga odcinka mieści się w swoim pasie z zapasem 42 m, więc żadna kolejność nie prowadzi do przecięcia;
//  * przy łączeniu teren, las, pobocze i spadek przechodzą we wspólny wzór, taki sam na każdym łączeniu.
import fs from 'node:fs';
export const SEEDS = { akiyama: 5, neon: 277, alpine: 235, canyon: 14, storm: 180, frost: 172, mud: 252 };
/** Opis trasy bez końca danego typu; „endless” z oryginału zostaje bez zmian i służy tylko do porównań fizyki. */
export const variants = (T) => { for (const [id, seed] of Object.entries(SEEDS)) { if (id === 'akiyama') continue; const { length, minCorners, ...d } = T[id], n = `endless_${id}`; T[n] ??= { ...d, id: n, name: T.endless.name, seed, endless: true, heading: Math.PI, grade: d.grade * 0.35 }; } return T; }; // łagodniejszy spadek, bo droga jest dużo dłuższa
export const isBank = (id) => id.startsWith('endless');
const HALF = 24, FLAT = 8, CLEAR = 42, SLAB = 48, CH = 40, WIN = 6, DEG = Math.PI / 180;
/** Poprawki kodu oryginału w pamięci, działają tylko podczas budowania świata: zaspy i mury nie falują na samym łączeniu, zaspa na obu końcach schodzi do ziemi (bez tego jest tam pusta w środku), a linia energetyczna się nie urywa. */
const EDITS = [['+ 0.16 * noise2(s * 0.8', '+ 0.16 * JF(s) * noise2(s * 0.8'], ['(0.86 + 0.34 * noise2(s / 4.5, side * 3, 71) + 0.2 * noise2(s * 0.9, j * 0.9, 72) + 0.09 * noise2(s * 2.9, j * 2.1, 73))', '(0.86 + JF(s) * (0.34 * noise2(s / 4.5, side * 3, 71) + 0.2 * noise2(s * 0.9, j * 0.9, 72) + 0.09 * noise2(s * 2.9, j * 2.1, 73))) * tip(s)'], ['const p = this.path, q = {}, W = [-0.5,', 'const same = (s) => s < 1 || s > this.path.length - 3 || this.edge(s, side).t === "bank", ta = same(s0 - 1) && JF(s0) > .01 ? -9 : s0, tb = same(s1 + 1) && JF(s1) > .01 ? 1e9 : s1, ease = (x) => { const t = Math.min(1, Math.max(0, x / 2.6)); return t * t * (3 - 2 * t); }, tip = (s) => ease(s - ta) * ease(tb - s); const p = this.path, q = {}, W = [-0.5,'], ['wob * noise2(s * 0.55', 'JF(s) * wob * noise2(s * 0.55'], ['wob * 1.3 * noise2(s * 0.7', 'JF(s) * wob * 1.3 * noise2(s * 0.7'], ['if (hash2(Math.floor(s0 / 480), 3, this.seed) < 0.3)', 'if (!globalThis.DAX_BANK && hash2(Math.floor(s0 / 480), 3, this.seed) < 0.3)']];
export const joints = { name: 'odcinki', transform(code, id) { const f = id.replaceAll('\\', '/').split('?')[0]; if (f.endsWith('/src/track/path.js')) return `${code}\nexport { MOTIFS };`; if (!f.endsWith('/src/world/world.js')) return; let c = code; for (const [a, b] of EDITS) { if (c.split(a).length !== 2) throw new Error(`world.js: brak miejsca ${a}`); c = c.replace(a, b); } return `${c}\nconst JF = (s) => globalThis.DAX_BANK?.fade(s) ?? 1;`; } };
const smooth = (a, b, x) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); }, lerp = (a, b, t) => a + (b - a) * t, clamp = (x, a, b) => Math.min(b, Math.max(a, x));

/** Jeden kandydat na odcinek albo null, gdy nie spełnia zasad. */
function candidate(def, M, r, lead) {
  const S = def.scale, P = [], range = (a, b) => a + (b - a) * r(), names = Object.keys(def.motifs), used = []; let rel = 0, sign = r() < 0.5 ? 1 : -1;
  const line = (n, w = 10) => P.push({ n, w }), arc = (deg, R, w) => P.push({ deg, R, w }); if (lead) line(60, 11); line(HALF);
  for (let i = 0, n = 1 + ((r() * 2.6) | 0); i < n; i++) {
    let t = r() * names.reduce((a, k) => a + def.motifs[k], 0), name = names[0]; for (const k of names) if ((t -= def.motifs[k]) <= 0) { name = k; break; }
    for (const q of M[name](r)) if (q[0] === 's') line(Math.round(q[1] * S), q[2]); else { arc(q[0] * sign, Math.min(65 * S, q[1] * S * (Math.abs(q[0]) > 160 ? 1.12 : def.rScale)), clamp(q[2] + def.widen, 8, 14)); rel += q[0] * sign; }
    used.push(name); line(Math.round(range(7, 18) * S)); sign = Math.abs(rel) > 35 ? -Math.sign(rel) : r() < 0.75 ? -sign : sign;
  }
  if (Math.abs(rel) > 150) return null; if (Math.abs(rel) > 28) arc(-rel, Math.min(65 * S, range(20, 44) * S * (Math.abs(rel) > 100 ? 1.1 : 1.25)), clamp(10.8 + def.widen, 8, 14)); else { const a = P.findLast((q) => q.deg); a.deg -= rel; if (Math.abs(a.deg) < 22 || Math.abs(a.deg) > 184) return null; P.pop(); }
  const K = [], W = []; for (const q of P) { const n = q.deg ? Math.max(4, Math.round(Math.abs(q.deg) * DEG * q.R)) : q.n, k = q.deg ? (q.deg * DEG) / n : 0; for (let i = 0; i < n; i++) { K.push(k); W.push(q.w); } }
  const more = HALF + ((CH - ((K.length + HALF) % CH)) % CH); if (more > HALF + 22) return null; for (let i = 0; i < more; i++) { K.push(0); W.push(10); } const n = K.length; if (n < 200 || n > 640) return null;
  // te same przejścia krzywizny i całkowanie co w path.js, na początku i końcu prosta
  const x = [0], z = [0]; let h = Math.PI, ks = 0; const k = (i) => { let a = 0; for (let j = -WIN; j <= WIN; j++) a += (K[i + j] ?? 0) * (WIN + 1 - Math.abs(j)); return a / 49; }; ks = k(0); for (let i = 1; i <= n; i++) { const m = h + ks * 0.5; x[i] = x[i - 1] + Math.sin(m); z[i] = z[i - 1] + Math.cos(m); h += ks; ks = k(i); }
  const T = -z[n], sl = Math.round(T / SLAB) * SLAB; if (sl < 144 || Math.abs(T - sl) > 0.9 || Math.abs(x[n]) > 190) return null;
  let a = 0, b = n; while (a < n && Math.abs(x[a]) <= 8) a++; while (b > 0 && Math.abs(x[b] - x[n]) <= 8) b--; for (let i = a; i <= b; i++) { const t = -z[i]; if ((!lead && t < CLEAR) || t > T - CLEAR || Math.abs(x[i]) > 240) return null; }
  for (let i = 0; i <= n; i += 2) for (let j = 0; j < i - 85 * S; j += 3) if (Math.hypot(x[i] - x[j], z[i] - z[j]) < def.clearance) return null;
  return { K, W, n, T: sl, dx: Math.round(x[n] * 1.5) / 1.5 - x[n], dz: -sl - z[n], used, turns: P.filter((q) => q.deg).length };
}
/** Droga banku: odcinek startowy, `count` odcinków do losowania i odcinek końcowy, jeden za drugim. */
export function bankPath({ TrackPath, MOTIFS, rng, noise2 }, def0, count) {
  const def = { ...def0, heading: Math.PI, endless: true }, r = rng(def.seed * 7349 + 11), L = [], seen = {}; let tries = 0; const want = count + 2;
  // każdy odcinek ma zawierać wylosowany klocek, dzięki temu trudne do zmieszczenia agrafki i serpentyny też trafiają do banku
  const names = Object.keys(def.motifs), sum = names.reduce((a, k) => a + def.motifs[k], 0); while (L.length < want) { let t = r() * sum, need = names[0]; for (const k of names) if ((t -= def.motifs[k]) <= 0) { need = k; break; } if ((seen[need] ?? 0) >= Math.ceil(want * def.motifs[need] / sum) + 1) continue; seen[need] = (seen[need] ?? 0) + 1; for (let i = 0; i < 60000; i++) { tries++; const c = candidate(def, MOTIFS, r, !L.length); if (c?.used.includes(need)) { L.push(c); break; } } }
  const p = new TrackPath(def); p.grid = new Map(); p.gridded = 0; p.rawK = L.flatMap((c) => c.K); p.rawW = L.flatMap((c) => c.W); p.integrate(0); p.motifLog = []; p.startS = 45;
  const J = []; let s = 0, ox = 0, oz = 0; const N = p.length; L.forEach((c, k) => { J.push({ s }); for (let i = 0; i < c.n; i++) { const u = smooth(HALF, c.n - HALF, i); p.x[s + i] += ox + c.dx * u; p.z[s + i] += oz + c.dz * u; } ox += c.dx; oz += c.dz; s += c.n; });
  // przy łączeniu stały spadek
  const cuts = J.slice(1).map((q) => q.s), T = (i) => { let m = 1e9; for (const c of cuts) m = Math.min(m, Math.abs(i - c)); return m; }, fade = (i) => smooth(FLAT, HALF, T(i)); p.y[0] = 0; for (let i = 0; i < N; i++) { p.g[i] = (def.grade + def.gradeVar * noise2(i / 130, 0.5, def.seed) * fade(i)) * smooth(20, 90, i); if (i) p.y[i] = p.y[i - 1] + p.g[i - 1]; } p.gridTo(N);
  for (const q of J) Object.assign(q, { x: p.x[q.s], y: p.y[q.s], z: p.z[q.s] }); for (const q of J.slice(1)) if (Math.abs(q.z / SLAB - Math.round(q.z / SLAB)) > 1e-6 || Math.abs(q.x * 1.5 - Math.round(q.x * 1.5)) > 1e-6 || q.s % CH) throw new Error(`łączenie poza siatką: ${JSON.stringify(q)}`);
  p.verge = [1, -1].map((side) => Float64Array.from({ length: N }, (_, i) => 0.35 * noise2(i / 40, side * 9, def.seed) * fade(i))); p.shoulder = function (s, side) { const i = clamp(Math.round(s), 0, N - 1), k = this.k[i] * side; return 1.5 + 0.9 * clamp(-k * 25 * this.S, 0, 1) + this.verge[side > 0 ? 0 : 1][i]; };
  p.joints = J; p.fade = fade; p.kinds = L.map((c) => c.used.join('+')); p.tries = tries; return p;
}
/** Świat, który widać przy każdym łączeniu: nieskończona prosta droga o średnim spadku. */
export function canon({ World, TrackPath }, w) {
  const n = 1200, p = Object.create(TrackPath.prototype), def = w.path.def; Object.assign(p, { def, S: def.scale ?? 1, x: [], y: [], z: [], h: [], k: [], hw: [], g: [], shoulder: () => 1.5 }); for (let i = 0; i <= 2 * n; i++) { p.x.push(0); p.y.push((i - n) * def.grade); p.z.push(n - i); p.h.push(Math.PI); p.k.push(0); p.hw.push(5); p.g.push(def.grade); }
  const c = Object.create(World.prototype); Object.assign(c, { path: p, th: w.th, seed: w.seed, bridges: [], tunnels: [], near: [] }); c.set = []; for (let i = n - 150; i <= n + 150; i++) if (i % 3 === 0) c.set.push(i); return c;
}
/** Teren i las przy łączeniach przechodzą we wspólny wzór; World::Terrain w C++ liczy to samo. */
export function seam(ctx, w) {
  const C = (w.canon = canon(ctx, w)), at = new Map(), P = ctx.World.prototype; for (const q of w.path.joints.slice(1)) at.set(Math.round(-q.z / SLAB), q); const near = (z) => at.get(Math.round(-z / SLAB)), o2 = {};
  w.terrain = function (x, z, cand, out) { P.terrain.call(this, x, z, cand, out); const q = near(z), t = q ? Math.abs(z - q.z) : 99; if (t < HALF) { const k = smooth(HALF, FLAT, t); C.terrain(x - q.x, z - q.z, C.set, o2); out.y = lerp(out.y, o2.y + q.y, k); out.e = lerp(out.e, o2.e, k); } return out; };
  w.forest = function (x, z) { const f = P.forest.call(this, x, z), q = near(z), t = q ? Math.abs(z - q.z) : 99; return t < HALF ? lerp(f, P.forest.call(this, x - q.x, z - q.z), smooth(HALF, FLAT, t)) : f; };
}
/** Co jest gdzie: mosty, tunele, zakręty, strefy, latarnie, zabudowa. Te same reguły co plan() i planHouses() w src/world/world.js, tylko liczone odcinkami. */
export function plan(ctx, w) {
  const p = w.path, th = w.th, J = p.joints, r = ctx.rng(w.seed * 7919 + 13), end = (k) => J[k + 1]?.s ?? p.length, secOf = (s) => { let k = J.length - 1; while (k && J[k].s > s) k--; return k; };
  w.extendPlan = () => {}; w.plan(); delete w.extendPlan;
  const cand = []; for (let k = 0; k < J.length; k++) for (let s = J[k].s + (k ? 58 : 130); s < end(k) - 104; s += 6) { let mk = 0; for (let i = s - 5; i < s + 50; i++) mk = Math.max(mk, Math.abs(p.k[i])); let clr = 1e9; for (let i = s; i < s + 46; i += 6) p.forNear(p.x[i], p.z[i], 48, (j, d2) => { if (Math.abs(j - i) > 90) clr = Math.min(clr, d2); }); cand.push({ s, k, mk, clr: Math.sqrt(clr) }); }
  const busy = new Set(), take = (n, len, out, need) => { for (const c of [...cand].sort((a, b) => a.mk - b.mk + (r() - 0.5) * 0.012)) { if (out.length >= n) break; if (c.clr < need || busy.has(c.k)) continue; busy.add(c.k); out.push({ s0: c.s, s1: c.s + len }); } }; take((th.bridges || 0) * 2, 38, w.bridges, 46); if (w.under) w.under(); else take((th.tunnels || 0) * 2, 46, w.tunnels, 26);
  w.th = { ...th, lampEvery: 0 }; w.extendPlan(); w.th = th; w.planned = p.length;
  // latarnie co równy odstęp w każdym odcinku i zawsze parzyście, żeby po obu stronach łączenia odstęp i strona się zgadzały
  if (th.lampEvery) for (let k = 0; k < J.length; k++) { const L = end(k) - J[k].s, n = 2 * Math.round(L / th.lampEvery / 2); for (let i = 0; i < n; i++) { const s = J[k].s + ((i + 0.5) * L) / n; if (!w.inRange(w.tunnels, s, 2)) w.lamps.push(w.lampAt(s, i % 2 ? 1 : -1)); } }
  if (th.night) {
    // zabudowa nie może przechodzić przez granicę pasa, bo po drugiej stronie stanie coś innego
    const keep = []; let moved = 0, gone = 0; for (const b of w.buildings) {
      const k = secOf(b.s), lo = k + 1 < J.length ? J[k + 1].z + 0.8 : -1e9, hi = k ? J[k].z - 0.8 : 1e9, c = Math.cos(b.h), s = Math.sin(b.h), e = Math.abs(s) * b.hx + Math.abs(c) * b.hz, by = b.z + e > hi ? hi - b.z - e : b.z - e < lo ? lo - b.z + e : 0; if (!by) { keep.push(b); continue; }
      const sg = b.sign === undefined ? -1 : w.lamps.findIndex((l) => l.I === 85 && Math.abs(l.x - (b.x + c * b.signO + s * (b.hz + 1.6))) < 1e-6 && Math.abs(l.z - (b.z - s * b.signO + c * (b.hz + 1.6))) < 1e-6), was = b.z; b.z += by; w.buildings = keep; const ok = Math.abs(by) < 10 && b.z + e <= hi + 1e-6 && b.z - e >= lo - 1e-6 && w.fits(b, 3.3); if (ok) { keep.push(b); moved++; if (sg >= 0) w.lamps[sg].z += by; } else { b.z = was; gone++; if (sg >= 0) w.lamps.splice(sg, 1); }
    }
    w.buildings = keep; if (w.over) w.over(); console.log(`zabudowa: ${keep.length} budynków i placów, przesuniętych ${moved}, usuniętych na granicach ${gone}`);
  } else if (th.houses !== false) for (let k = 0; k < J.length; k++) for (let n = 0, t = 0, most = r() < 0.3 ? 2 : r() < 0.75 ? 1 : 0; n < most && t < 14; t++) {
    const s = J[k].s + 58 + r() * (end(k) - J[k].s - 116), side = r() < 0.5 ? 1 : -1, q = p.at(s), hx = 3.6 + r() * 2, hz = 2.8 + r(), o = q.hw + 3.6 + hz + r() * 3, b = { s, side, x: q.cx + q.lx * side * o, z: q.cz + q.lz * side * o, h: q.h + (side > 0 ? -Math.PI / 2 : Math.PI / 2), hx, hz, H: th.trees === 'fir' && (q.lx + q.lz) * side < 0.2 ? 4.95 : 2.95, type: 'house', seed: r() * 50 };
    if (w.inRange(w.bridges, s, 25) || w.inRange(w.tunnels, s, 25) || w.buildings.some((a) => Math.abs(a.s - s) < 60) || !w.fits(b, 3.4)) continue; b.y = q.cy; w.buildings.push(b); n++;
  }
}
/** Daleki plan pasami: każdy odcinek ma swoje góry i las do ok. 1 km w obie strony, a na granicy pasa wspólny kształt. F: obiekt Far z oryginału. */
export function farSlabs({ THREE, rng, hash2, Color }, w, F) {
  const p = w.path, th = w.th, o = F.o, J = p.joints, C = w.canon, out = [], R = 1050, FT = 320; F.water = -1e9; F.woods = []; F.base = (z) => { let k = 0; while (k < J.length - 1 && z < J[k + 1].z) k++; const a = J[k], b = J[k + 1]; return b ? lerp(a.y, b.y, clamp((a.z - z) / (a.z - b.z), 0, 1)) : a.y; }; F.pts = []; for (let i = 0; i < p.length; i += 24) F.pts.push(p.x[i], p.y[i], p.z[i]);
  const G = Object.create(Object.getPrototypeOf(F)), mid = 1200; Object.assign(G, { w: C, o, pts: [], water: -1e9 }); for (let i = 0; i <= 2400; i += 24) G.pts.push(0, C.path.y[i], C.path.z[i]);
  for (let k = 0; k < J.length; k++) {
    const s0 = J[k].s, s1 = J[k + 1]?.s ?? p.length; let xa = 1e9, xb = -1e9; for (let i = s0; i < s1; i++) { xa = Math.min(xa, p.x[i]); xb = Math.max(xb, p.x[i]); } const ztop = k ? J[k].z : J[1].z + Math.ceil((J[0].z - J[1].z + R) / 288) * 288, zend = J[k + 1]?.z ?? J[k].z - Math.ceil((J[k].z - p.z[p.length - 1] + 300) / 288) * 288, parts = k && J[k + 1] ? 1 : Math.round((ztop - zend) / 288), T = (ztop - zend) / parts, BL = Math.min(100, (ztop - zend) / 2); let piece = 0;
    const joint = (z) => { const a = k ? Math.abs(z - J[k].z) : 1e9, b = J[k + 1] ? Math.abs(z - J[k + 1].z) : 1e9; return a < b ? [J[k], a] : [J[k + 1], b]; };
    for (let q = 0; q < parts; q++) for (let X = Math.floor((xa - R) / FT) * FT; X < xb + R; X += FT) {
      const Z0 = ztop - (q + 1) * T, D = Math.max(0, xa - X - FT, X - xb), N = (D < 330 ? 40 : D < 700 ? 32 : 20) * (o.mesa ? 4 : 1), S = FT / N, M = Math.max(2, Math.round(T / S)), Sz = T / M, KX = N + 3, KZ = M + 3, H = new Float32Array(KX * KZ), E = new Float32Array(KX * KZ), near = []; if (D < 420) p.forNear(X + FT / 2, Z0 + T / 2, Math.hypot(FT, T) / 2 + 125, (i) => { if (i % 5 === 0) near.push(i); });
      for (let j = 0; j < KZ; j++) { const z = Z0 + (j - 1) * Sz, row = near.length ? near.filter((i) => Math.abs(p.z[i] - z) < 135) : near, [q2, t] = joint(z), kf = smooth(BL, 0, t); for (let i = 0; i < KX; i++) { const x = X + (i - 1) * S; w.near = []; let y = F.land(x, z, row), e = row.length ? F.e : F.d; if (kf > 0) { const y2 = G.land(x - q2.x, z - q2.z, Math.abs(x - q2.x) < 420 ? C.set : null) + q2.y, e2 = Math.abs(x - q2.x) < 420 ? G.e : G.d; y = lerp(y, y2, kf); e = lerp(e, e2, kf); } H[j * KX + i] = y; E[j * KX + i] = e; } }
      const V = (N + 1) * (M + 1), sk = (N + M + 2) * 2, pos = new Float32Array((V + sk) * 3), nor = new Float32Array((V + sk) * 3), ed = new Float32Array(V + sk), fo = new Float32Array(V + sk), idx = []; let v = 0; const wood = (x, z, e) => { const [q2, t] = joint(z), kf = smooth(BL, 0, t), a = F.wood(x, z, e); return kf > 0 ? lerp(a, G.wood(x - q2.x, z - q2.z, e), kf) : a; };
      for (let j = 0; j <= M; j++) for (let i = 0; i <= N; i++, v++) { const a = (j + 1) * KX + i + 1, nx = (H[a - 1] - H[a + 1]) / (2 * S), nz = (H[a - KX] - H[a + KX]) / (2 * Sz), l = 1 / Math.hypot(nx, 1, nz), x = X + i * S, z = Z0 + j * Sz; pos.set([x, H[a], z], v * 3); nor.set([nx * l, l, nz * l], v * 3); ed[v] = E[a]; fo[v] = th.trees && o.trees ? wood(x, z, E[a]) : 0; }
      for (let j = 0; j < M; j++) for (let i = 0; i < N; i++) { const a = j * (N + 1) + i; idx.push(a, a + N + 1, a + 1, a + 1, a + N + 1, a + N + 2); }
      for (const [f, n, flip] of [[(i) => i, N, 0], [(i) => M * (N + 1) + i, N, 1], [(i) => i * (N + 1), M, 1], [(i) => i * (N + 1) + N, M, 0]]) for (let i = 0; i <= n; i++, v++) { const a = f(i); pos.set([pos[a * 3], pos[a * 3 + 1] - S * 0.7, pos[a * 3 + 2]], v * 3); nor.set(nor.subarray(a * 3, a * 3 + 3), v * 3); ed[v] = ed[a]; fo[v] = fo[a]; if (i < n) { const b = f(i + 1); if (flip) idx.push(a, v, b, b, v, v + 1); else idx.push(a, b, v, b, v + 1, v); } }
      const g = new THREE.BufferGeometry(); for (const [n, a, c] of [['position', pos, 3], ['normal', nor, 3], ['aEdge', ed, 1], ['aForest', fo, 1]]) g.setAttribute(n, new THREE.BufferAttribute(a, c)); g.setIndex(idx.filter((_, i) => { const a = i - (i % 3); return Math.max(ed[idx[a]], ed[idx[a + 1]], ed[idx[a + 2]]) >= 62; })); if (g.index.count) out.push({ name: `far_${k}_${piece++}`, g });
      if (th.trees && o.trees) woods(X, Z0, FT, T, S, Sz, KX, KZ, H, E, D, wood);
    }
  }
  /** Las dalekiego planu na prostokącie: przepisane z Far.forest, które zna tylko kwadraty 320 m. */
  function woods(X, Z, FX, FZ, S, Sz, KX, KZ, H, E, D, wood) {
    const q = w.q, L = [], col = new THREE.Color(), cell = (k) => F.cells[k], hy = (x, z) => { const u = (x - X) / S + 1, v = (z - Z) / Sz + 1, i = Math.min(KX - 2, u | 0), j = Math.min(KZ - 2, v | 0), a = j * KX + i, f = u - i, h = v - j; return lerp(lerp(H[a], H[a + 1], f), lerp(H[a + KX], H[a + KX + 1], f), h); }, he = (x, z) => { const u = clamp((x - X) / S + 1, 0, KX - 1.01), v = clamp((z - Z) / Sz + 1, 0, KZ - 1.01); return E[(v | 0) * KX + (u | 0)]; };
    const put = (x, y, z, s, sy, sp, seed, near) => { const c = cell(sp.k); if (!c) return; L.push(x, y, z, near ? -s : s, c.i + ((seed * c.n) | 0), col.r, col.g, col.b, sy, 1); };
    if (D < 420) for (let a = Math.floor(X / 48); a * 48 < X + FX; a++) for (let b = Math.floor(Z / 48); b * 48 < Z + FZ; b++) { if (he(a * 48 + 24, b * 48 + 24) > 100) continue; w.spots(a, b, (s) => { if (s.x < X || s.x >= X + FX || s.z < Z || s.z >= Z + FZ) return; col.copy(s.col); const n = cell(s.sp.k)?.n || 1; put(s.x, s.y - 0.12, s.z, s.s, s.sy, s.sp, ((s.vi % n) + 0.5) / n, true); }); }
    const dens = (d) => (d < 260 ? 0.026 : d < 560 ? 0.017 : 0.0085), top = dens(Math.max(60, D - FT * 0.6)), n = FX * FZ * top * (o.trees === true ? 1 : o.trees) * clamp(q.density / 1.6, 0.25, 1), r = rng((hash2(X / FT, Math.round(Z), w.seed + 71) * 4294967295) >>> 0);
    for (let i = 0; i < n; i++) { const x = X + r() * FX, z = Z + r() * FZ, d = he(x, z), a = r(), b = r(), c = r(), e = r(), g = r(); if (d < 61 || a > dens(d) / top || b > 0.03 + wood(x, z, d)) continue; const y = hy(x, z); if ((o.snow > 0 && y - F.base(z) > o.snow * (0.8 + g * 0.4)) || Math.hypot(hy(x + 3, z) - hy(x - 3, z), hy(x, z + 3) - hy(x, z - 3)) > 7.4) continue; const sp = w.pick(th.flora.trees, x, z, r); if (sp.k === 'sapling' || sp.k === 'dead') continue; col.set(sp.c[(hash2(Math.floor(x / 14), Math.floor(z / 14), 3) * sp.c.length * 0.6 + e * sp.c.length * 0.4) | 0]).multiplyScalar(0.78 + c * 0.45); const s = (0.8 + g * 0.6) * (d < 260 ? 1 : d < 560 ? 1.2 : 1.5); put(x, y - 0.3, z, s, s * (0.88 + c * 0.24), sp, e, false); }
    if (!L.length) return; const m = L.length / 10, A = new Float32Array(m * 4), B = new Float32Array(m * 4), Q = new Float32Array(m * 2); for (let i = 0; i < m; i++) { for (let c = 0; c < 4; c++) { A[i * 4 + c] = L[i * 10 + c]; B[i * 4 + c] = L[i * 10 + 4 + c]; } Q[i * 2] = L[i * 10 + 8]; Q[i * 2 + 1] = 1; } F.woods.push({ geometry: { attributes: { iP: { array: A }, iT: { array: B }, iH: { array: Q } } } });
  }
  return out;
}
/** Nocne miasto po horyzont, osobno dla każdego odcinka (Far.city). Oddaje [nr odcinka, iP, iB]. */
export function* citySlabs({ rng, noise2 }, w) {
  const p = w.path, J = p.joints, S = 46, R = 950, pts = []; for (let i = 0; i < p.length; i += 24) pts.push([p.x[i], p.z[i]]);
  for (let k = 0; k < J.length; k++) {
    const r = rng(w.seed + 811 + k * 97), s0 = J[k].s, s1 = J[k + 1]?.s ?? p.length, hi = k ? J[k].z : J[0].z + R, lo = J[k + 1]?.z ?? p.z[p.length - 1] - 300, L = []; let xa = 1e9, xb = -1e9; for (let i = s0; i < s1; i++) { xa = Math.min(xa, p.x[i]); xb = Math.max(xb, p.x[i]); } const rows = Math.max(1, Math.round((hi - lo) / S)), sz = (hi - lo) / rows;
    for (let x = xa - R; x < xb + R; x += S) for (let j = 0; j < rows; j++) {
      const a = r(), b = r(), c = r(), e = r(), hx = 9 + b * 9, hz = 9 + c * 9, X = x + (r() - 0.5) * 12, Z = clamp(lo + (j + 0.5) * sz + (r() - 0.5) * 12, lo + hz + 0.6, hi - hz - 0.6); let d = 1e9; for (const q of pts) d = Math.min(d, Math.hypot(q[0] - X, q[1] - Z)); if (d > R || d < 60) continue; if (d < 110) { let m = 1e9; p.forNear(X, Z, 112, (i, d2) => { m = Math.min(m, d2); }); if (m < 58 * 58) continue; }
      const f = smooth(70, 420, d), core = Math.max(0, noise2(X / 260, Z / 260, 4) + 0.2), H = 9 + a * 16 + f * (18 + 95 * core * b * b + 34 * a); L.push([X, -3, Z, H, hx, hz, e, a < 0.12 && H > 40 ? 1 : 0]);
    }
    yield [k, Float32Array.from(L.flatMap((q) => q.slice(0, 4))), Float32Array.from(L.flatMap((q) => q.slice(4)))];
  }
}
/** Zapis dla gry: droga banku i granice odcinków (czyta DriftCore/Route.cpp). Ten sam układ wpisów co w plikach .hit. */
export function writeBank(file, w) {
  const p = w.path, out = [Buffer.from('HIT1')], put = (n, a) => { const d = Float64Array.from(a), b = Buffer.from(n), h = Buffer.alloc(12); if (d.some((v) => !Number.isFinite(v))) throw new Error(`${n}: liczba nie jest skończona`); h.writeUInt32LE(b.length, 0); h.writeUInt32LE(8, 4); h.writeUInt32LE(d.length, 8); out.push(h, b, Buffer.from(d.buffer)); };
  for (const k of ['x', 'y', 'z', 'h', 'k', 'hw', 'g']) put(k, p[k]); put('left', p.verge[0]); put('right', p.verge[1]); put('joints', p.joints.flatMap((q) => [q.s, q.x, q.y, q.z])); put('bridges', w.bridges.flatMap((b) => [b.s0, b.s1])); put('tunnels', (w.covers ?? w.tunnels).flatMap((b) => [b.s0, b.s1])); put('dips', (w.dips ?? []).flatMap((d) => [d.s0, d.a, d.b, d.s1, d.depth])); put('houses', w.th.night ? [] : w.buildings.flatMap((b) => [b.x, b.z, b.y, b.h, b.hx, b.hz, b.H])); put('zones', w.zones.flatMap((z) => [z.s0, z.s1, z.side])); fs.writeFileSync(file, Buffer.concat(out));
}
