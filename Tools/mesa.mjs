// Kształt terenu daleko od drogi, tam gdzie zmienia go wersja UE. Zmienia się tylko to, co leży dalej niż 62 m od drogi, więc jazda i zderzenia zostają te same.
/** Oryginał liczy wysokość bliskiego terenu tylko z odcinków drogi w promieniu 116 m, więc tam, gdzie najbliższy robi się inny odcinek, powstawały pionowe ściany po 25–67 m.
 *  Tu bliski teren przechodzi między 62 a 100 m w ten sam kształt gór, z którego korzysta daleki plan: bez skoków i bez różnicy na brzegu kafli. */
export function slopes(World, Far, { smooth, lerp, noise2 }, w) {
  if (w.th.night || !w.th.far) return; const hills = (q) => { const f = Object.create(Far.prototype), p = q.path; Object.assign(f, { w: q, o: w.th.far, pts: [], water: -1e9 }); for (let i = 0; i < p.length; i += 24) f.pts.push(p.x[i], p.y[i], p.z[i]); return f; };
  const F = hills(w), C = w.canon, G = C && hills(C), J = w.path.joints; w.hill = (x, z, o) => { o.y = F.land(x, z, null); o.d = F.d; if (!G) return o; let q = null, t = 100; for (let k = 1; k < J.length; k++) { const a = Math.abs(z - J[k].z); if (a < t) { t = a; q = J[k]; } } if (q) { const k = smooth(100, 0, t); o.y = lerp(o.y, G.land(x - q.x, z - q.z, null) + q.y, k); o.d = lerp(o.d, G.d, k); } return o; };
  if (C) C.hill = (x, z, o) => { o.y = G.land(x, z, null); o.d = G.d; return o; };
  const was = World.prototype.terrain, o = {}; World.prototype.terrain = function (x, z, cand, out) {
    was.call(this, x, z, cand, out); if (!this.hill || out.e < 10) return out;
    const br = this.inRange(this.bridges, out.i); if (br) { // dolina pod mostem kończy się łagodnie tam, gdzie bliżej jest już inny odcinek trasy
      const p = this.path, i = out.i; let far = 1e9; for (const k of cand) if (k < br.s0 - 25 || k > br.s1 + 25) far = Math.min(far, (p.x[k] - x) ** 2 + (p.z[k] - z) ** 2);
      const f = 1 - smooth(0, 16, Math.sqrt(far) - Math.hypot(p.x[i] - x, p.z[i] - z)); if (f > 0) out.y += f * smooth(10, 20, out.e) * smooth(br.s0, br.s0 + 11, i) * smooth(br.s1, br.s1 - 11, i) * (13 + 3 * noise2(x / 6, z / 6, 3)) * (1 - 0.35 * smooth(10, 45, out.e)); }
    if (out.e < 48) return out; this.hill(x, z, o); let t = smooth(62, 100, o.d); if (!t) return out;
    for (const b of this.near || []) { const dx = x - b.x, dz = z - b.z, c = Math.cos(b.h), s = Math.sin(b.h); t *= 1 - smooth(4.5, 0.8, Math.max(Math.abs(dx * c - dz * s) - b.hx, Math.abs(dx * s + dz * c) - b.hz)); } out.y = lerp(out.y, o.y, t); return out;
  };
  const land = Far.prototype.land; Far.prototype.land = function (x, z, near) { const y = land.call(this, x, z, near); return near ? y - 0.8 * smooth(66, 100, this.d) * smooth(230, 170, this.d) : y; }; // daleka siatka leży pod bliską także dalej niż 100 m od drogi
}
// Ściany kanionu na dalekim planie. Oryginał ścina wzniesienia w równe stopnie co 30 m, co na gęstej siatce wygląda jak kopalnia odkrywkowa.
// Tu półki mają różną grubość, falują, miejscami zanikają, a ścianę przecinają żleby.
export function mesa(Far, { fbm, smooth, lerp, clamp }) {
  const was = Far.prototype.land, hash = (f) => { const s = Math.sin(f * 127.1 + 311.7) * 43758.5453; return s - Math.floor(s); };
  const level = (f, s) => (f + (hash(f) - 0.5) * 0.62) * s;
  const shape = (x, z, y, s, sd) => {
    const big = fbm(x / 230 + 7.7, z / 230, 3, sd + 51), mid = fbm(x / 62, z / 62, 4, sd + 52), fine = fbm(x / 17, z / 17, 3, sd + 53), gully = Math.max(0, 1 - Math.abs(mid) * 6.5), tilt = big * 26, c = (y + tilt - gully * 9 + fine * 3) / s;
    let f = Math.floor(c); while (level(f, s) > c * s) f--; while (level(f + 1, s) <= c * s) f++;
    const lo = level(f, s), hi = level(f + 1, s), r = (c * s - lo) / (hi - lo), a = 0.42 + 0.24 * hash(f + 40) + 0.25 * mid, b = a + 0.13 + 0.16 * Math.abs(fine) + 0.10 * hash(f + 80), step = 0.24 * r + 0.76 * smooth(a, b, r);
    const bare = smooth(0.02, 0.22, fbm(x / 170 + f * 5.3, z / 170 - f * 2.9, 2, sd + 54)); // tu półka zanika i zostaje jednolite zbocze
    return lo + (hi - lo) * lerp(step, lerp(r, step, 0.28), bare) - tilt * 0.85 + fine * 2.6 - gully * 2.5 + mid * 2;
  };
  Far.prototype.land = function (x, z, near) {
    const o = this.o, s = o.mesa; if (!s) return was.call(this, x, z, near); o.mesa = 0; const y = was.call(this, x, z, null), d = this.d; let n = y, e = d; if (near) { n = was.call(this, x, z, near); e = this.e; } o.mesa = s; if (near) this.e = e;
    return n + (near ? smooth(66, 100, d) : 1) * (lerp(y, shape(x, z, y, s, this.w.seed), smooth(55, 380, d) * 0.92) - y);
  };
}
