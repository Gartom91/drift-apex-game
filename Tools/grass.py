# Trawy i opadłe liście: osobne źdźbła, miskant (susuki) z puszystymi wiechami, trzciny, dzikie astry i liście klonu na ziemi.
# "C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" Tools/grass.py     (układ i zapis jak w Tools/trees.py)
import json, struct, time, numpy as np
from trees import Mesh, unit, frame, leaf_maple, leaf_oval, stamp, UP
G = 1.32  # tyle wzmacnia materiał M_tree_needle
def blade(m, r, p, az, L, w, lean, bend, seg, c0, c1, tw=.5):
    """Źdźbło: łuk o stałej krzywiźnie, zwężony ku czubkowi, od c0 u nasady do c1 na końcu."""
    t = np.linspace(0, 1, seg + 1); a = lean + bend * t; d = np.array([np.cos(az), 0, np.sin(az)]); ds = L / seg; q = np.zeros((seg + 1, 3)); q[1:] = np.cumsum((np.sin((a[1:] + a[:-1]) / 2)[:, None] * d + np.cos((a[1:] + a[:-1]) / 2)[:, None] * UP) * ds, 0); T = np.sin(a)[:, None] * d + np.cos(a)[:, None] * UP; k = r.normal(0, tw); s = np.array([-np.sin(az), 0, np.cos(az)]); W = (w / 2 * (1 - t ** 2.6) * (.72 + .28 * np.minimum(1, t * 5)))[:, None]; n0 = np.cross(s, T); ang = k * t; sd = s * np.cos(ang)[:, None] + n0 * np.sin(ang)[:, None]; n = unit(np.cross(sd, T)); n *= np.sign(n[:, 1:2] + 1e-6); n = unit(n + UP * .55); q += p
    P = np.r_[q[:-1] - sd[:-1] * W[:-1], q[:-1] + sd[:-1] * W[:-1], q[-1:]]; N = np.r_[n[:-1], n[:-1], n[-1:]]; C = np.asarray(c0) + (np.asarray(c1) - c0) * (t ** .7)[:, None]; C = np.r_[C[:-1], C[:-1], C[-1:]]; F = []
    for j in range(seg - 1): F += [(j, seg + j, seg + j + 1), (j, seg + j + 1, j + 1)]
    F.append((seg - 1, 2 * seg - 1, 2 * seg)); m.add(P, N, np.tile([.5, .5], (len(P), 1)), (0, r.random()), C / G, F)
def rnd(r, c, v=.22, h=.07): return np.asarray(c, float) * np.exp(r.normal(0, v)) * np.exp(r.normal(0, h, 3))
def spray(m, r, a, b, n, ln, w, col, open_=.55):
    """Włoski wiechy wokół osi a→b."""
    d = unit(b - a); f = frame(d, np.array([0, .1, 1.])); t = r.random(n) ** .9; ph = r.uniform(0, 6.283, n); o = f[:, 0] * np.cos(ph)[:, None] + f[:, 2] * np.sin(ph)[:, None]; v = unit(d + o * open_ * r.uniform(.4, 1.3, n)[:, None]); p = a + (b - a) * t[:, None]; L = ln * r.uniform(.6, 1.25, n) * (1.1 - .45 * t); s = unit(np.cross(v, unit(r.normal(0, 1, (n, 3))))) * w; P = np.stack([p - s, p + s, p + v * L[:, None]], 1).reshape(-1, 3); N = np.repeat(unit(o + UP * .7), 3, 0); c = np.repeat(np.asarray(col)[None] * np.exp(r.normal(0, .14, n))[:, None], 3, 0) * np.tile([[.82], [.82], [1.12]], (n, 1)); m.add(P, N, np.tile([.5, .5], (n * 3, 1)), np.c_[np.zeros(n * 3), np.repeat(r.random(n), 3)], c / G, np.arange(n * 3))
def tuft(seed, n=74, R=.36, lo=.10, hi=.40):
    r = np.random.default_rng(seed); m = Mesh(); K = [(np.sqrt(r.random()) * R * .8, r.uniform(0, 6.28)) for _ in range(9)]
    for _ in range(n): q, a = K[int(r.integers(len(K)))]; p = np.array([np.cos(a) * q, -.02, np.sin(a) * q]) + r.normal(0, .035, 3) * [1, 0, 1]; dry = r.random() < .24; c = rnd(r, (.98, .84, .62) if dry else (.66, .70, .56)); blade(m, r, p, r.uniform(0, 6.28), r.uniform(lo, hi) * (1.05 - .5 * q / R), r.uniform(.0030, .0056), abs(r.normal(.12, .16)), r.uniform(.2, 1.5 if not dry else 2.1), 3, c * .38, c * 1.12)
    return m
def clump(m, r, n, R, lo, hi, w, green, straw, dry=.4, seg=6, cap=1.):
    for _ in range(n): q = np.sqrt(r.random()); a = r.uniform(0, 6.28); p = np.array([np.cos(a), 0, np.sin(a)]) * R * q - UP * .03; k = np.clip(r.normal(dry, .3), 0, 1); c = rnd(r, np.asarray(green) * (1 - k) + np.asarray(straw) * k); L = r.uniform(lo, hi) * cap; blade(m, r, p, a + r.normal(0, .6), L, r.uniform(*w), abs(r.normal(.06, .08)) + .20 * q, r.uniform(.5, 1.9), seg, c * .40, c * (1.05 + .25 * k), .8)
def tall(seed): r = np.random.default_rng(seed); m = Mesh(); clump(m, r, 105, .13, .45, 1.30, (.0050, .0092), (.64, .70, .52), (1.00, .84, .62), .42, 6, .95); return m
STRAW, GREEN, SILK = (.34, .255, .115), (.135, .150, .040), (.60, .52, .42)
def susuki(seed):
    r = np.random.default_rng(seed); m = Mesh(); clump(m, r, 74, .12, .5, 1.30, (.0050, .0095), GREEN, STRAW, .55, 6)
    for _ in range(int(r.integers(5, 8))):
        a = r.uniform(0, 6.28); H = r.uniform(1.12, 1.42); ln = r.uniform(.04, .22); t = np.linspace(0, 1, 7)[:, None]; d = np.array([np.cos(a), 0, np.sin(a)]); S = d * .06 + UP * H * t + d * (ln * H * t ** 2); m.tube(S, np.linspace(.0024, .0012, 7), 3, (0, .5), rnd(r, STRAW, .12) / G); top = S[-1]; b = a + r.normal(0, .5); side = np.array([np.cos(b), 0, np.sin(b)]); col = rnd(r, SILK, .10, .03)
        for j in range(int(r.integers(11, 16))):
            z = r.uniform(.955, 1.0); p = np.array([np.interp(z, t[:, 0], S[:, k]) for k in range(3)]); l = r.uniform(.15, .24); u = unit(UP * r.uniform(.8, 1.5) + side * r.uniform(.2, 1.0) + r.normal(0, .28, 3)); s = np.linspace(0, 1, 5)[:, None]; q = p + u * l * s + side * l * .45 * s ** 2 - UP * l * .38 * s ** 2; m.tube(q, np.linspace(.0009, .0004, 5), 3, (0, .5), np.array(STRAW) / G, cap=False)
            for e in range(4): spray(m, r, q[e], q[e + 1], 9, .017, .0011, col, .6)
    return m
def reed(seed):
    r = np.random.default_rng(seed); m = Mesh(); clump(m, r, 30, .10, .35, .8, (.006, .011), GREEN, STRAW, .5, 5)
    for _ in range(int(r.integers(7, 10))):
        a = r.uniform(0, 6.28); H = r.uniform(1.05, 1.42); t = np.linspace(0, 1, 8)[:, None]; d = np.array([np.cos(a), 0, np.sin(a)]); S = d * r.uniform(.02, .13) + UP * H * t + d * (r.uniform(.02, .20) * H * t ** 2); c = rnd(r, STRAW, .15); m.tube(S, np.linspace(.0036, .0018, 8), 4, (0, .5), c / G)
        for j in range(int(r.integers(4, 7))): z = r.uniform(.25, .92); p = np.array([np.interp(z, t[:, 0], S[:, k]) for k in range(3)]); g = np.clip(r.normal(.6, .3), 0, 1); cc = rnd(r, np.array(GREEN) * (1 - g) + np.array(STRAW) * g); blade(m, r, p, r.uniform(0, 6.28), r.uniform(.25, .48), r.uniform(.009, .017), r.uniform(.3, .7), r.uniform(.6, 1.7), 5, cc * .8, cc * 1.15)
        top = S[-1]; col = rnd(r, (.25, .165, .10), .12, .04)
        for j in range(12): z = r.random() * .17; u = unit(UP + d * .3 + r.normal(0, .33, 3)); p = top + unit(S[-1] - S[-2]) * z - UP * .03; l = r.uniform(.05, .10) * (1.15 - z * 3); spray(m, r, p, p + u * l, 20, .013, .0014, col, .7)
    return m
def aster(seed):
    r = np.random.default_rng(seed); m = Mesh(); clump(m, r, 34, .20, .10, .26, (.004, .008), (.075, .105, .028), (.22, .17, .07), .25, 3); O = leaf_oval(.30, .3, 3, .1)
    for _ in range(int(r.integers(4, 9))):
        a = r.uniform(0, 6.28); H = r.uniform(.20, .40); t = np.linspace(0, 1, 5)[:, None]; d = np.array([np.cos(a), 0, np.sin(a)]); S = d * r.uniform(.02, .16) + UP * H * t + d * (r.uniform(.1, .45) * H * t ** 2); m.tube(S, np.linspace(.0014, .0009, 5), 3, (0, .5), np.array([.085, .10, .035]) / G); u = unit(S[-1] - S[-2] + r.normal(0, .25, 3)); f = frame(u, np.array([1., 0, .3])); n = int(r.integers(13, 18)); R = r.uniform(.013, .019); X, Q, C = [], [], []; col = rnd(r, (.50, .47, .52) if r.random() < .5 else (.36, .27, .46), .08, .03)
        k = int(r.integers(3, 6)); z = r.uniform(.15, .85, k); X = np.stack([np.interp(z, t[:, 0], S[:, j]) for j in range(3)], 1); Q = [frame(unit(np.array([np.cos(b), .5, np.sin(b)])), UP) for b in r.uniform(0, 6.28, k)]; stamp(m, O, X, np.array(Q), r.uniform(.028, .045, k), np.array([rnd(r, (.07, .10, .026)) for _ in range(k)]) / G)
        for i in range(n): b = i / n * 6.283 + r.normal(0, .06); o = f[:, 0] * np.cos(b) + f[:, 2] * np.sin(b); s = np.cross(u, o) * R * .17; e = S[-1] + o * R * r.uniform(.88, 1.1) + u * R * r.uniform(-.05, .25); i0 = S[-1] + o * R * .2; g = (i0 + e) / 2 + u * R * .10; m.add([i0 - s * .5, i0 + s * .5, g - s, g + s, e], [u] * 5, [[.5, .5]] * 5, (0, r.random()), np.minimum(col / G, 1), [0, 1, 3, 0, 3, 2, 2, 3, 4])
        b = np.arange(7) / 7 * 6.283; ring = S[-1] + (f[:, 0] * np.cos(b)[:, None] + f[:, 2] * np.sin(b)[:, None]) * R * .30 + u * R * .06; m.add(np.r_[ring, [S[-1] + u * R * .26]], np.r_[unit(ring - S[-1] + u * R * .3), [u]], np.tile([.5, .5], (8, 1)), (0, .5), np.array([.62, .36, .03]) / G, [[i, 7, (i + 1) % 7] for i in range(7)])
    return m
BLOOMS = [((.78, .50, .02), 5, .40, .22, .30), ((.62, .045, .20), 5, .55, .20, .34), ((.86, .62, .05), 9, .24, .24, .30), ((.46, .07, .34), 5, .50, .22, .38), ((.80, .78, .70), 6, .36, .18, .28)]
def bloom(seed):
    """Polne kwiaty: kępka wąskich liści i cienkie łodygi z kielichami o kilku miękko wygiętych płatkach; odmiany żółte, różowe i białe."""
    r = np.random.default_rng(seed); col, petals, wide, lo, hi = BLOOMS[seed // 17 % len(BLOOMS)]; m = Mesh(); clump(m, r, 26, .13, .07, .20, (.0035, .0065), (.085, .115, .040), (.22, .18, .075), .3, 3)
    for _ in range(int(r.integers(7, 13))):
        a = r.uniform(0, 6.28); H = r.uniform(lo, hi); t = np.linspace(0, 1, 5)[:, None]; d = np.array([np.cos(a), 0, np.sin(a)]); S = d * r.uniform(.01, .12) + UP * H * t + d * (r.uniform(.05, .45) * H * t ** 2); m.tube(S, np.linspace(.0012, .0007, 5), 3, (0, .5), np.array([.09, .11, .04]) / G); u = unit(S[-1] - S[-2] + r.normal(0, .35, 3)); f = frame(u, np.array([1., 0, .3])); R = r.uniform(.011, .019); op = r.uniform(.15, .75); c0 = rnd(r, col, .10, .04)
        for i in range(petals):
            b = i / petals * 6.283 + r.normal(0, .08); o = f[:, 0] * np.cos(b) + f[:, 2] * np.sin(b); s = np.cross(u, o); q = lambda k, up, w: (S[-1] + o * R * k + u * R * up * op - s * R * w, S[-1] + o * R * k + u * R * up * op + s * R * w); p = [*q(.10, .15, .08), *q(.45, .55, wide * .8), *q(.82, .75, wide), S[-1] + o * R * 1.05 + u * R * .72 * op]; nn = unit(u - o * .55 * op); m.add(p, [nn] * 7, [[.5, .5]] * 7, (0, r.random()), np.clip(np.array([c0 * .55, c0 * .55, c0 * .95, c0 * .95, c0 * 1.1, c0 * 1.1, c0 * 1.15]) / G, 0, 1), [0, 1, 3, 0, 3, 2, 2, 3, 5, 2, 5, 4, 4, 5, 6])
        b = np.arange(6) / 6 * 6.283; ring = S[-1] + (f[:, 0] * np.cos(b)[:, None] + f[:, 2] * np.sin(b)[:, None]) * R * .17 + u * R * .12; m.add(np.r_[ring, [S[-1] + u * R * .34]], np.r_[unit(ring - S[-1]), [u]], np.tile([.5, .5], (7, 1)), (0, .5), np.array([.40, .24, .03]) / G, [[i, 6, (i + 1) % 6] for i in range(6)])
    return m
def fallen(seed, n=7, R=.34):
    """Kilka opadłych liści: jedne płasko, inne zwinięte na krawędziach."""
    r = np.random.default_rng(seed); m = Mesh(); P, F = leaf_maple()
    for i in range(n):
        q = P.copy(); k = r.uniform(.1, .9); q[:, 2] += k * (np.abs(q[:, 0]) ** 1.7) * r.choice([-.5, .8]) + k * .35 * (q[:, 1] - .4) ** 2 * r.choice([-1, 1]); a = r.uniform(0, 6.28); d = np.array([np.cos(a), r.normal(0, .10), np.sin(a)]); s = r.uniform(.038, .062); f = frame(d, UP * r.choice([1, 1, -1]) + r.normal(0, .16, 3)); w = q @ f.T * s; b = r.uniform(0, 6.28); e = R * np.sqrt(r.random()); x = np.array([np.cos(b) * e, .003 - w[:, 1].min() * .8, np.sin(b) * e]); z = w[:, 1].min(); stamp(m, (q, F), x[None], f[None], np.array([s]), np.array([rnd(r, np.array([.36, .36, .26]) * 1.9, .25, .12)]).clip(0, 1)); m.w[-1] = np.tile([0, r.random()], (len(P), 1)); p = x + f @ np.array([0, 0, 0]); t = np.stack([x, x - d * s * .5 + UP * .004, x - d * s * .95 + UP * .001]); m.tube(t, [.0009, .0008, .0007], 3, (1, 0), (.26, .13, .07))
    return m
# rodzaj z gry: (wysokość w oryginale, własne barwy zamiast odcienia z gry, zasięg w cm, funkcja, ile odmian, materiał, cień)
KINDS = {'grass': (.3728, 0, 9000, tuft, 5, 'tree_needle', 0), 'tallgrass': (.971, 0, 14000, tall, 3, 'tree_needle', 1), 'plume': (1.4684, 1, 16000, susuki, 4, 'tree_needle', 1), 'reed': (1.6157, 1, 16000, reed, 3, 'tree_needle', 1), 'daisy': (.4207, 1, 9000, aster, 3, 'tree_needle', 0), 'bloom': (.38, 1, 8000, bloom, 5, 'tree_needle', 0), 'leaf': (.022, 0, 7000, fallen, 5, 'tree_leaf', 0)}
def main():
    t0 = time.time(); blob, head, at, out = [], {'meshes': [], 'trees': []}, 0, {}; C = np.array([[0, 0, 1.], [-1, 0, 0], [0, 1, 0]])
    def put(a): nonlocal at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
    for k, (h, own, end, f, n, mat, sh) in KINDS.items():
        L = []
        for i in range(n):
            p, nr, uv, w, c, I = f(900 + 17 * i + len(k)).join(); name = f'{k}_{chr(97 + i)}'; g = lambda x: x.astype(np.float32); L.append(name); head['meshes'].append({'name': name, 'mat': mat, 'v': len(p), 'i': len(I), 'pos': put(g(p @ C.T * 100)), 'nor': put(g(nr @ C.T)), 'uv': [put(g(uv)), put(g(w))], 'col': put(np.c_[np.round(np.sqrt(np.clip(c, 0, 1)) * 255), np.full(len(c), 255)].astype(np.uint8)), 'idx': put(I.astype(np.uint32))}); print(f'{name:12} {len(I) // 3:6} trójkątów, wysokość {p[:, 1].max():.2f} m, barwa {(c.mean(0) * G).round(3)}')
        out[k] = {'h': h, 'own': own, 'end': end, 'shadow': sh, 'list': L}
    j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open('Intermediate/Export/grass.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob)); json.dump(out, open('Content/Drift/grass.json', 'w'), indent=1); print(f'{at / 1e6:.1f} MB, {time.time() - t0:.1f} s')
if __name__ == '__main__': main()
