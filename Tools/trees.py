# Drzewa do próbki jakości: konary rosną metodą kolonizacji przestrzeni w koronie o wymiarach z oryginalnej gry, a gałązki z prawdziwymi liśćmi i igłami są wspólnymi częściami, które silnik składa (Nanite Assembly).
# "C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" Tools/trees.py [wzorzec nazwy]
# Układ roboczy jak w oryginale (Y do góry, metry); zapis w układzie UE (cm): X = z, Y = -x, Z = y.
import json, sys, struct, time, os, fnmatch, numpy as np
from concurrent.futures import ProcessPoolExecutor
UP = np.array([0., 1, 0]); unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
def rot(axis, a): a = np.asarray(a, float); k = unit(np.asarray(axis, float)); K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]]); return np.eye(3) + np.sin(a) * K + (1 - np.cos(a)) * K @ K
def frame(u, n):  # kolumny: x, wzrost (y), lico (z)
    u = unit(np.asarray(u, float)); n = n - u * (n @ u); n = unit(n) if np.linalg.norm(n) > 1e-4 else unit(np.cross(u, [1, .3, .2])); return np.stack([np.cross(u, n), u, n], 1)
class Mesh:
    def __init__(s): s.p, s.n, s.u, s.w, s.c, s.i, s.k = [], [], [], [], [], [], 0
    def add(s, p, n, uv, w, c, i): m = len(p); s.p.append(np.asarray(p, float)); s.n.append(np.asarray(n, float)); s.u.append(np.asarray(uv, float)); s.w.append(np.broadcast_to(np.asarray(w, float), (m, 2))); s.c.append(np.broadcast_to(np.asarray(c, float), (m, 3))); s.i.append(np.asarray(i, int).ravel() + s.k); s.k += m
    def tube(s, P, R, seg, wood=(1, 0), col=(1, 1, 1), tile=.55, rough=0, flare=0, rng=None, cap=True):
        P = np.asarray(P, float); R = np.asarray(R, float); n = len(P)
        if n < 2: return
        T = unit(np.gradient(P, axis=0)); a = unit(np.cross(T[0], [.13, .2, 1.] if abs(T[0][1]) > .5 else UP)); A = []
        for t in T: a = unit(a - t * (a @ t)); A.append(a)
        A = np.array(A); B = np.cross(T, A); th = np.arange(seg + 1) / seg * 2 * np.pi; d = A[:, None] * np.cos(th)[None, :, None] + B[:, None] * np.sin(th)[None, :, None]; L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; r = np.repeat(R[:, None], seg + 1, 1)
        if flare: f = np.exp(-L / (R[0] * 2.2))[:, None]; q = rng.uniform(0, 6.28, 3); lob = .5 + .5 * np.cos(th * 5 + q[0]) * .6 + .5 * np.cos(th * 3 + q[1]) * .4; r = r * (1 + flare * f * np.clip(lob, .05, 1.3)[None])
        if rough: q = rng.uniform(0, 6.28, 4); r = r * (1 + rough * (np.sin(L[:, None] * 5.1 + q[0] + 2 * np.sin(th + q[1])) * .5 + np.sin(th * 3 + L[:, None] * 2.3 + q[2]) * .5 + np.sin(th * 7 + L[:, None] * 1.1 + q[3]) * .3))
        p = P[:, None] + d * r[..., None]; dr = np.gradient(R, np.maximum(L, np.arange(n) * 1e-4)); nn = unit(d - T[:, None] * dr[:, None, None]); rep = max(1, round(2 * np.pi * R[0] / tile)); uv = np.stack(np.broadcast_arrays(th / (2 * np.pi) * rep, (L / tile)[:, None]), -1); g = np.arange(n * (seg + 1)).reshape(n, seg + 1); a, b, c2, d2 = g[:-1, :-1], g[:-1, 1:], g[1:, 1:], g[1:, :-1]
        s.add(p.reshape(-1, 3), nn.reshape(-1, 3), uv.reshape(-1, 2), wood, col, np.stack([a, b, c2, a, c2, d2], -1))
    def join(s): return [np.concatenate(x) for x in (s.p, s.n, s.u, s.w, s.c, s.i)]
# ── LIŚCIE ── punkty (x, y) od ogonka w górę i trójkąty; z to wygięcie blaszki
def leaf_maple():
    T = [(-112, .40), (-76, .74), (-38, .94), (0, 1.), (38, .94), (76, .74), (112, .40)]; P = [(0, 0)]
    for k, (a, r) in enumerate(T):
        for da, q in ((-9, .60), (0, 1.), (9, .60)): t = np.radians(a + da); P.append((np.sin(t) * r * q, .16 + np.cos(t) * r * q * .86))
        if k < 6: t = np.radians((a + T[k + 1][0]) / 2); P.append((np.sin(t) * .33, .16 + np.cos(t) * .33 * .86))
    P = np.array(P + [(0, .17)]); n = len(P); c = n - 1; F = []; ring = list(range(1, n - 1)); F += [(c, 0, 0)] * 0
    for a, b in zip(ring[:-1], ring[1:]): F.append((c, b, a))
    F += [(c, ring[0], 0), (c, 0, ring[-1])]; r = np.hypot(P[:, 0], P[:, 1] - .16); z = -.20 * r ** 2 + .05 * np.abs(np.sin(np.arctan2(P[:, 0], P[:, 1] - .16) * 4.7)) * r; return np.c_[P, z], np.array(F)
def leaf_oval(w=.31, k=.42, seg=4, tip=.12):
    t = np.linspace(0, 1, seg + 1); W = w * np.sin(np.pi * t ** (1 / (1 + k * .6))) ** .85; W[0] = W[-1] = 0; P = [(0, y, -tip * y * y) for y in t]; F = []; L = {}
    for s in (-1, 1):
        for j in range(1, seg): L[s, j] = len(P); P.append((s * W[j], t[j] + .03, .16 * W[j] - tip * t[j] ** 2))
        F.append((0, L[s, 1], 1) if s > 0 else (0, 1, L[s, 1]))
        for j in range(1, seg - 1): a, b, c, d = j, L[s, j], L[s, j + 1], j + 1; F += [(a, b, c), (a, c, d)] if s > 0 else [(a, c, b), (a, d, c)]
        F.append((seg - 1, L[s, seg - 1], seg) if s > 0 else (seg - 1, seg, L[s, seg - 1]))
    return np.array(P), np.array(F)
def stamp(m, shape, X, R, S, C, wood=0):
    """Wiele kopii jednego liścia: położenia X, obroty R (n,3,3), wielkości S, barwy C; druga współrzędna UV1 to losowa liczba liścia."""
    P, F = shape; n, k = len(X), len(P); nr = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); N = np.zeros_like(P); [np.add.at(N, F[:, q], nr) for q in range(3)]; N = unit(N); p = np.einsum('nij,kj->nki', R, P) * S[:, None, None] + X[:, None]; nn = np.einsum('nij,kj->nki', R, N); uv = np.c_[P[:, 0] * .5 + .5, P[:, 1]]; rnd = np.random.default_rng(n).random(n)
    m.add(p.reshape(-1, 3), nn.reshape(-1, 3), np.tile(uv, (n, 1)), np.c_[np.full(n * k, wood), np.repeat(rnd, k)], np.repeat(C, k, 0), (F[None] + np.arange(n)[:, None, None] * k))
# średnia barwa liści i igieł w teksturach oryginału razem z cieniowaniem wierzchołków; odcień gatunku dokłada gra
LEAF, NEEDLE = np.array([.36, .36, .26]), np.array([.29, .31, .16])
def tint(r, n, v=.28, hue=.16): g = np.exp(r.normal(0, v * .5, n)); h = r.normal(0, hue, n); return np.stack([g * (1 + h * .3), g * (1 + h), g * (1 + h * .4)], 1) * LEAF
def twig(seed, kind, L=.9, node=.075, sub=.36, size=.085, plane=.35, droop=.45, dens=1.):
    """Gałązka: oś w górę (+Y), liście licem do +Z. Boczne pędy parami (klon) albo na przemian, liście na ogonkach lekko zwisają."""
    r = np.random.default_rng(seed); m = Mesh(); shape = {'maple': leaf_maple, 'birch': lambda: leaf_oval(.40, 1.2, 3, .10), 'oak': lambda: leaf_oval(.30, .1, 4, .16), 'bush': lambda: leaf_oval(.27, .3, 3, .14)}[kind](); X, R, S = [], [], []; brown = (.30, .21, .16)
    t = np.linspace(0, 1, 9); bend = r.normal(0, .06, 2); ax = np.stack([np.cumsum(r.normal(0, .010, 9)) + bend[0] * t ** 2, L * t, -.10 * L * t ** 2 + np.cumsum(r.normal(0, .006, 9))], 1); m.tube(ax, .0055 * (1 - t * .75), 4, (1, 0), brown, .1); at = lambda q: np.array([np.interp(q, t, ax[:, k]) for k in range(3)])
    def leaf(p, d, side):
        d = unit(d + np.array([0, 0, -droop]) * r.uniform(.4, 1.5)); f = frame(d, np.array([side * .25 + r.normal(0, .30), r.normal(0, .25), 1.])); pe = .4 * size * r.uniform(.7, 1.3); X.append(p + d * pe); R.append(f); S.append(size * r.uniform(.68, 1.22)); q = p + d * pe; w = np.cross(d, [0, 0, 1.]); w = unit(w) * .0011; m.add([p - w, p + w, q], [[0, 0, 1.]] * 3, [[.5, .5]] * 3, (1, 0), brown, [0, 1, 2])
    n = int(L / node); pair = kind == 'maple'
    for j in range(1, n + 1):
        q = (j - .3) / n; p = at(q); d0 = unit(at(min(1, q + .05)) - at(q - .05))
        for s in ((-1, 1) if pair else ((-1,) if j % 2 else (1,))):
            ln = sub * (1.05 - q) ** .75 * r.uniform(.7, 1.15); out = unit(d0 * r.uniform(.55, .95) + np.array([s, 0, r.normal(0, plane)])); k = max(1, int(ln / (size * .62) * dens)); e = p + out * ln + np.array([0, .10 * ln, -.10 * ln]); m.tube(np.array([p, (p + e) / 2 + [0, 0, .02 * ln], e]), [.0026, .002, .0010], 3, (1, 0), brown, .1)
            for i in range(k):
                z = (i + .6) / k; b = p + (e - p) * z
                for s2 in ((-1, 1) if pair else ((-1,) if i % 2 else (1,))): leaf(b, unit(out * .5 + s2 * np.cross(np.array([0, 0, 1.]), out) * r.uniform(.6, 1.1)), s2)
            leaf(e, out, s)
    leaf(at(1), unit(ax[-1] - ax[-2]), 0); X, R, S = np.array(X), np.array(R), np.array(S); stamp(m, shape, X, R, S, tint(r, len(X)) * (1.45 if kind == 'bush' else 1)); return m
def needles(m, r, a, b, n, ln, w, flat, col, spread=1.):
    """Igły wokół pędu a→b; flat: jodłowy grzebień na boki, inaczej dookoła."""
    d = unit(b - a); f = frame(d, np.array([0, 0, 1.])); t = r.random(n); ph = r.uniform(0, 2 * np.pi, n) if not flat else np.where(r.random(n) < .5, 0, np.pi) + r.normal(0, .55, n); o = f[:, 0][None] * np.cos(ph)[:, None] + f[:, 2][None] * np.sin(ph)[:, None]; v = unit(o * spread + d[None] * r.uniform(.45, 1.1, n)[:, None]); p = a[None] + (b - a)[None] * t[:, None]; L = ln * r.uniform(.7, 1.2, n); s = unit(np.cross(v, unit(f[:, 2][None] + r.normal(0, .5, (n, 3))))) * w
    P = np.stack([p - s, p + s, p + v * L[:, None]], 1); N = unit(np.cross(s, v)); N *= np.sign(N @ np.array([0, .1, 1.]) + 1e-6)[:, None]; m.add(P.reshape(-1, 3), np.repeat(N, 3, 0), np.tile([[.45, .1], [.55, .1], [.5, 1.]], (n, 1)), np.c_[np.zeros(n * 3), np.repeat(r.random(n), 3)], np.repeat(NEEDLE * col[None] * np.exp(r.normal(0, .16, n))[:, None], 3, 0), np.arange(n * 3))
def fir_branch(seed, L, gap=.085, ln=.027, w=.0031, dens=520):
    """Gałąź świerka lub cedru: oś z bocznymi pędami w jednej płaszczyźnie, końcówki lekko zwisają."""
    r = np.random.default_rng(seed); m = Mesh(); t = np.linspace(0, 1, 12); ax = np.stack([np.cumsum(r.normal(0, .010 * L, 12)), L * t, -.16 * L * np.sin(t * 2.6) * t + .05 * L * t ** 3], 1); m.tube(ax, .011 * L ** .8 * (1 - t * .85) + .0015, 5, (1, 0), (.26, .19, .14), .1); at = lambda q: np.array([np.interp(q, t, ax[:, k]) for k in range(3)]); g = np.array([1., 1, 1])
    needles(m, r, at(.35), at(1), int(L * dens * .7), ln, w, False, g); n = int(L / gap)
    for j in range(1, n):
        q = j / n; s = -1 if j % 2 else 1; k = L * .42 * np.sin(np.pi * (.12 + .82 * q)) ** .8 * (1.05 - .35 * q) * r.uniform(.75, 1.15); p = at(q); d = unit(np.array([s * 1., r.uniform(.75, 1.15), r.normal(-.08, .12)])); e = p + d * k + np.array([0, .06 * k, -.20 * k * k / max(L * .4, .1) - .03]); mid = (p + e) / 2 + np.array([0, 0, .03 * k]); m.tube(np.array([p, mid, e]), [.0035 * L ** .5, .0025, .0012], 3, (1, 0), (.28, .20, .14), .1)
        fresh = np.array([1.05, 1.1, .95]) * r.uniform(.85, 1.15); needles(m, r, p, mid, int(k * dens * .5), ln, w, True, g); needles(m, r, mid, e, int(k * dens * .55), ln, w, True, fresh); c = int(k / .11)
        for i in range(1, c):
            z = i / c; b = p + (mid - p) * z * 2 if z < .5 else mid + (e - mid) * (z * 2 - 1); s2 = -1 if i % 2 else 1; dd = unit(unit(e - p) + s2 * s * .95 * np.cross(np.array([0, 0, 1.]), unit(e - p)) + np.array([0, 0, r.normal(-.15, .12)])); l2 = k * .42 * (1.1 - z) * r.uniform(.6, 1.2) + .03; needles(m, r, b, b + dd * l2, int(l2 * dens * 1.2), ln, w, True, fresh * r.uniform(.9, 1.1))
    return m
def pine_branch(seed, L, tufts=30, per=128, ln=.092, w=.0028):
    """Gałąź sosny: rozwidlenia ku końcowi, a na nich pęki długich igieł skierowanych do góry."""
    r = np.random.default_rng(seed); m = Mesh(); t = np.linspace(0, 1, 10); ax = np.stack([np.cumsum(r.normal(0, .035 * L, 10)), L * t, .16 * L * t ** 2 + np.cumsum(r.normal(0, .014 * L, 10))], 1); m.tube(ax, .016 * L ** .8 * (1 - t * .8) + .002, 6, (1, 0), (.40, .24, .15), .1); at = lambda q: np.array([np.interp(q, t, ax[:, k]) for k in range(3)]); E = [(at(1), unit(ax[-1] - ax[-2]))]
    for j in range(tufts):
        q = .30 + .70 * (j + r.random()) / tufts; s = 1 if j % 2 else -1; p = at(q); d = unit(np.array([s * r.uniform(.6, 1.2), r.uniform(.5, 1.1), r.uniform(.0, .55)])); k = L * .34 * (1.25 - q) * r.uniform(.5, 1.2) + .06; e = p + d * k + np.array([0, 0, .10 * k]); m.tube(np.array([p, (p + e) / 2 - [0, 0, .02], e]), [.005, .0038, .0028], 4, (1, 0), (.40, .25, .16), .1); E.append((e, unit(d + [0, 0, .5]))); E.append((p + (e - p) * .55, unit(d + [0, 0, .9])))
    for e, d in E: needles(m, r, e - d * .07, e + d * .015, per, ln, w, False, np.array([1., 1, 1]) * r.uniform(.85, 1.15), .85)
    return m
# ── WZROST ──
def grow(seed, H, W, base, stems=1, lean=.05, n=900, step=.24, shape=1., top=.55, tiers=0, shell=.6, up=.10):
    """Kolonizacja przestrzeni (Runions i in., 2007): pędy rosną ku wolnym punktom w koronie i gubią te, do których dotarły."""
    r = np.random.default_rng(seed); A = []
    while len(A) < n:
        q = r.uniform(-1, 1, 3); h = (q[1] + 1) / 2; w = (np.sin(np.pi * np.clip(h, 0, 1) ** (np.log(.5) / np.log(1 - top) if top != .5 else 1)) ** (.62 * shape)); e = np.hypot(q[0], q[2])
        if e > w or (e < w * .55 and r.random() < shell): continue
        y = base * H + h * H * (1 - base); y = y if not tiers else y + (np.round(y / tiers) * tiers - y) * .55; A.append((q[0] * W / 2 * (1 + .18 * np.sin(np.arctan2(q[2], q[0]) * 2 + seed)), y, q[2] * W / 2))
    A = np.array(A); P, Q, D = [], [], []
    for s in range(stems):
        a = s * 2.4 + r.uniform(0, 6.28); d = unit(np.array([np.cos(a) * lean * (3 if stems > 1 else 1), 1, np.sin(a) * lean * (3 if stems > 1 else 1)])); p = np.array([np.cos(a), 0, np.sin(a)]) * (.05 * stems if stems > 1 else 0); par = -1; k = max(2, int(base * H * (1.08 if stems == 1 else .8) / step))
        for i in range(k + 1): P.append(p.copy()); Q.append(par); D.append(d.copy()); par = len(P) - 1; d = unit(d + r.normal(0, .05, 3) * [1, 0, 1] + UP * .05); p = p + d * step
    di, dk = step * 9, step * 2.0
    for it in range(160):
        X = np.array(P); d2 = ((A[:, None] - X[None]) ** 2).sum(-1); near = d2.argmin(1); m = np.sqrt(d2[np.arange(len(A)), near]); live = m > dk; A, near, m = A[live], near[live], m[live]
        if not len(A): break
        ok = m < (di if it > 4 else di * 2); c = len(P)
        if not ok.any(): di *= 1.4; continue
        for j in np.unique(near[ok]):
            v = unit(A[ok & (near == j)] - X[j]).sum(0); v = unit(unit(v) + D[j] * .45 + UP * up + r.normal(0, .10, 3)); q = X[j] + v * step
            if ((q - X) ** 2).sum(1).min() > (step * .45) ** 2: P.append(q); Q.append(int(j)); D.append(v)
        if len(P) == c or len(P) > 6000: break
    return np.array(P), np.array(Q)
def limbs(P, Q, tip=.0034, e=2.35, rmax=None):
    """Grubości z zasady Leonarda (suma przekrojów), a z drzewa węzłów gałęzie: dalej idzie zawsze najgrubsze dziecko."""
    n = len(P); K = [[] for _ in range(n)]; roots = []
    for i, q in enumerate(Q): (K[q] if q >= 0 else roots).append(i)
    a = np.zeros(n)
    for i in range(n - 1, -1, -1): a[i] = sum(a[k] for k in K[i]) + (tip ** e if not K[i] else (tip * .30) ** e)
    r = a ** (1 / e)
    if rmax: r = np.where(r > tip * 2, r * (1 + (rmax / r[roots].max() - 1) * np.clip((r - tip * 2) / (r[roots].max() - tip * 2), 0, 1)), r)
    X = P.copy()
    for _ in range(3): Y = X.copy(); [Y.__setitem__(i, X[i] * .5 + X[Q[i]] * .25 + X[max(K[i], key=lambda k: r[k])] * .25) for i in range(n) if K[i] and Q[i] >= 0]; X = Y
    B, S = [], [(i, -1) for i in roots]
    while S:
        i, par = S.pop(); c = [i]
        while K[c[-1]]: q = sorted(K[c[-1]], key=lambda k: -r[k]); [S.append((k, c[-1])) for k in q[1:]]; c.append(q[0])
        B.append((par, c))
    return X, r, B, K
def broad(name, seed, H, W, base, parts, rmax, tw=.95, thin=.0125, gap=.30, bark='maple', flat=1., **kw):
    """Drzewo liściaste: pień i konary jako jedna siatka, na cienkich pędach gałązki co „gap” metrów."""
    r = np.random.default_rng(seed + 5); P, Q = grow(seed, H, W, base, **kw); X, R, B, K = limbs(P, Q, rmax=rmax); X[:, 1] *= H / max(X[:, 1].max() + tw * .55, .1); m = Mesh(); I = []; tot = X[:, 1].max()
    for par, c in B:
        pts = X[c]; rr = R[c]
        if par >= 0: pts = np.r_[X[par][None], pts]; rr = np.r_[min(R[par] * .8, rr[0] * 1.25), rr]
        big = rr[0]
        if len(pts) > 3 and big > .02: t = np.arange(len(pts)); f = np.linspace(0, len(pts) - 1, len(pts) * 2 - 1); pts = np.stack([np.interp(f, t, pts[:, k]) for k in range(3)], 1); pts[1:-1] = pts[1:-1] * .5 + (pts[:-2] + pts[2:]) * .25; rr = np.interp(f, t, rr)
        root = par < 0; m.tube(pts, rr, 28 if big > .11 else 16 if big > .045 else 9 if big > .016 else 5, (1, 0), (1, 1, 1), .62, .05 if big > .05 else .02, .85 if root and rmax > .05 else 0, r)
        T = unit(np.gradient(pts, axis=0)); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]; z = L[-1]; side = 1
        while z > .02 and parts:
            q = [np.interp(z, L, pts[:, k]) for k in range(3)]; d = np.array([np.interp(z, L, T[:, k]) for k in range(3)]); g = np.interp(z, L, rr)
            if g > thin: break
            end = z >= L[-1] - 1e-6; q = np.array(q); out = unit(q * [1, 0, 1] + 1e-3); h = np.cross(d, UP); h = unit(h) if np.linalg.norm(h) > .05 else unit(r.normal(0, 1, 3) * [1, 0, 1]); u = unit(d + (0 if end else 1) * (h * side * r.uniform(.8, 1.3) + UP * r.uniform(-.1, .4)) + out * .3 - UP * .12 * flat); f = frame(u, UP * flat + out * .35 + r.normal(0, .22, 3)); I.append((int(r.integers(len(parts))), q, f, tw * r.uniform(.72, 1.15))); side = -side; z -= gap * r.uniform(.75, 1.3)
    return m, I, bark
def cedar(name, seed, H, W, r0, bare=.14, whorl=.30, per=7.6, parts=('fir_l0', 'fir_l1', 'fir_m0', 'fir_m1', 'fir_s0'), size=(2.6, 2.6, 1.4, 1.4, .7), power=.80, droop=.30, bark='cedar'):
    r = np.random.default_rng(seed); n = int(H / .35) + 2; t = np.linspace(0, 1, n); sway = np.cumsum(r.normal(0, .012, (n, 2)), 0); sway -= np.outer(t, sway[-1]) * .5; T = np.stack([sway[:, 0], H * t, sway[:, 1]], 1); rad = r0 * (1 - t) ** .85 + .008; m = Mesh(); m.tube(T, rad, 26, (1, 0), (1, 1, 1), .62, .04, .9, r); I = []; h = bare * H; a = r.uniform(0, 6.28); at = lambda y: np.array([np.interp(y, T[:, 1], T[:, k]) for k in range(3)])
    while h < H * .985:
        q = h / H; f = (1 - q) / (1 - bare); L = W / 2 * f ** power * (.55 + .45 * min(1, (q - bare) / .12)) * r.uniform(.72, 1.12) + .10; a += 2.399 + r.normal(0, .2); el = .42 * q ** 2.2 - droop * (1 - q) + r.normal(0, .09); d = np.array([np.cos(a) * np.cos(el), np.sin(el), np.sin(a) * np.cos(el)]); k = min(range(len(size)), key=lambda i: abs(np.log(L / size[i])) + r.random() * .25); I.append((k, at(h) + d * np.interp(h, T[:, 1], rad) * .6, frame(d, UP + r.normal(0, .12, 3)), L / size[k])); h += whorl / per * (.55 + .75 * f) * r.uniform(.6, 1.4) * 1.0
    for _ in range(int(bare * H / .16)): y = r.uniform(.05, bare * 1.5) * H; b = r.uniform(0, 6.28); d = np.array([np.cos(b), r.uniform(-.35, .15), np.sin(b)]); p = at(y); l = r.uniform(.25, 1.) * W * .2; m.tube(np.array([p, p + d * l * .6, p + d * l + [0, -.1 * l, 0]]), [.012, .008, .003], 5, (1, 0), (.8, .8, .8), .62)
    return m, I, bark
def pine(name, seed, H, W, r0, bare=.42, parts=('pine_l0', 'pine_l1', 'pine_m0', 'pine_m1'), size=(2.2, 2.2, 1.2, 1.2), bark='pine'):
    r = np.random.default_rng(seed); n = 34; t = np.linspace(0, 1, n); b = r.uniform(0, 6.28); c = .045 * H * np.sin(t * np.pi * r.uniform(1., 1.7) + .2); T = np.stack([np.cos(b) * c + np.cumsum(r.normal(0, .02, n)), H * .97 * t, np.sin(b) * c + np.cumsum(r.normal(0, .02, n))], 1); T -= T[0]; rad = r0 * (1 - t) ** .7 + .018; m = Mesh(); m.tube(T, rad, 26, (1, 0), (1, 1, 1), .62, .06, .7, r); I = []; at = lambda y: np.array([np.interp(y, T[:, 1], T[:, k]) for k in range(3)]); h = bare * H; a = r.uniform(0, 6.28)
    while h < H * .96:
        q = (h / H - bare) / (1 - bare); L0 = W / 2 * (1.05 - q ** 2.2 * .72) * (.62 + .38 * min(1, q * 4))
        for _ in range(int(r.integers(3, 6))):
            a += 2.1 + r.normal(0, .5); L = L0 * r.uniform(.62, 1.15); el = .10 + .55 * q ** 2 + r.normal(0, .12); d = np.array([np.cos(a) * np.cos(el), np.sin(el), np.sin(a) * np.cos(el)]); p = at(h + r.normal(0, .12)); s = np.linspace(0, 1, 8); lim = p + d * L * s[:, None] + UP * (.10 * L * s ** 2)[:, None] + np.cumsum(r.normal(0, .03 * L ** .5, (8, 3)), 0) * s[:, None]; g = .020 * L + .012; m.tube(lim, g * (1 - s * .72), 8, (1, 0), (1.05, .95, .85), .62, .04, 0, r); dd = unit(np.gradient(lim, axis=0))
            for z in np.arange(1., .22, -.30 / max(L, .8)): sd = 1 if r.random() < .5 else -1; e = np.array([np.interp(z, s, lim[:, k]) for k in range(3)]); u = np.array([np.interp(z, s, dd[:, k]) for k in range(3)]); u = unit(u + (0 if z > .99 else 1) * sd * unit(np.cross(u, UP)) * r.uniform(.6, 1.2) + UP * .18); k = int(r.integers(2)) + (0 if L > 2.4 and z > .7 else 2); I.append((k, e, frame(u, UP + r.normal(0, .15, 3)), r.uniform(.72, 1.1) * (1.15 - .35 * (1 - z))))
        h += r.uniform(.45, .85) * (1.05 - q * .35)
    I.append((2, T[-1], frame(UP, np.array([1., 0, 0])), .8)); return m, I, bark
def low(name, seed, W, n):
    r = np.random.default_rng(seed); I = []; m = Mesh()
    for i in range(n): a = i * 2.399 + r.normal(0, .3); q = (i / n); el = .16 + .85 * q ** 1.3; d = np.array([np.cos(a) * np.cos(el), np.sin(el), np.sin(a) * np.cos(el)]); L = W / 2 * (1 - .45 * q) * r.uniform(.75, 1.1); k = int(r.integers(2)) + 2; p = d * .08 + UP * .02; I.append((k, p, frame(d, UP + r.normal(0, .15, 3)), L / 1.4)); m.tube(np.array([[0, -.05, 0], p, p + d * L * .3]), [.018, .012, .005], 5, (1, 0), (1, 1, 1), .62)
    return m, I, 'cedar'
def fallen(name, seed, L, R, bark='dead'):
    """Powalony pień: leży wzdłuż osi x, z jednej strony ucięty, z drugiej odłamany, z resztkami konarów."""
    r = np.random.default_rng(seed); m = Mesh(); t = np.linspace(0, 1, 26); y = R * .72; P = np.stack([(t - .5) * L, y + np.cumsum(r.normal(0, .006, 26)), .10 * np.sin(t * 2.6 + seed) + np.cumsum(r.normal(0, .006, 26))], 1); g = R * (1 - t * .24) * (1 + .05 * np.sin(t * 19 + seed)); m.tube(P, g, 26, (1, 0), (.86, .84, .80), .62, .09, .28, r)
    for e, k in ((0, 26), (-1, 26)):  # przekroje: rdzeń jaśniejszy, brzeg postrzępiony po odłamanej stronie
        c, q, s = P[e], g[e], -1 if e == 0 else 1; th = np.arange(k) / k * 2 * np.pi; a = np.array([0, 1., 0]); b = np.array([0, 0, 1.]); V = [c + [s * .012, 0, 0]]; [V.append(c + (a * np.cos(x) + b * np.sin(x)) * q * f + [s * (r.uniform(.0, .16) if e else .004) * (1 - abs(f - .6)), 0, 0]) for f in (.35, .7, .99) for x in th]; F = [(0, 1 + (i + 1) % k, 1 + i) for i in range(k)]
        for j in range(2): F += [x for i in range(k) for x in ((1 + j * k + i, 1 + j * k + (i + 1) % k, 1 + (j + 1) * k + i), (1 + j * k + (i + 1) % k, 1 + (j + 1) * k + (i + 1) % k, 1 + (j + 1) * k + i))]
        F = np.array(F); F = F if s < 0 else F[:, ::-1]; V = np.array(V); m.add(V, np.repeat([[s, 0, 0]], len(V), 0), np.c_[V[:, 1], V[:, 2]] / .62, (1, 0), (1, .95, .82), F)
    for _ in range(int(r.integers(4, 7))):
        x = r.uniform(.12, .9); p = np.array([np.interp(x, t, P[:, k]) for k in range(3)]); q = r.uniform(.15, 2.9); d = unit(np.array([r.uniform(-.2, .6), np.sin(q), np.cos(q)])); l = r.uniform(.12, .48); w = r.uniform(.018, .045); e = p + d * (R * .8 + l); m.tube(np.stack([p, p + d * R * .8, (p + d * R * .8 + e) / 2 + r.normal(0, .015, 3), e]), [w * 1.3, w, w * .8, w * .55], 9, (1, 0), (.86, .84, .80), .62, .05, 0, r)
    return m, [], bark
# ── LISTA ──
TW = {'maple': lambda: {f'maple_t{i}': (twig, (11 + i, 'maple', .92, .085, .34, .082, .22, .40)) for i in range(4)}, 'birch': lambda: {f'birch_t{i}': (twig, (31 + i, 'birch', .85, .060, .30, .058, .55, .95)) for i in range(3)}, 'oak': lambda: {f'oak_t{i}': (twig, (51 + i, 'oak', .92, .055, .34, .098, .32, .35)) for i in range(3)}, 'bush': lambda: {f'bush_t{i}': (twig, (71 + i, 'bush', .62, .050, .22, .062, .55, .30)) for i in range(3)}}
PARTS = {k: v for f in TW.values() for k, v in f().items()}
PARTS |= {'fir_l0': (fir_branch, (91, 2.6)), 'fir_l1': (fir_branch, (92, 2.6)), 'fir_m0': (fir_branch, (93, 1.4)), 'fir_m1': (fir_branch, (94, 1.4)), 'fir_s0': (fir_branch, (95, .7, .06)), 'pine_l0': (pine_branch, (96, 2.2, 34)), 'pine_l1': (pine_branch, (97, 2.2, 34)), 'pine_m0': (pine_branch, (98, 1.2, 18)), 'pine_m1': (pine_branch, (99, 1.2, 18))}
def names(k): return [p for p in PARTS if p.startswith(k + '_t')]
M4, B3, O3, S3 = names('maple'), names('birch'), names('oak'), names('bush'); FIR = ['fir_l0', 'fir_l1', 'fir_m0', 'fir_m1', 'fir_s0']; PIN = ['pine_l0', 'pine_l1', 'pine_m0', 'pine_m1']
# nazwa: (gatunek z gry, funkcja, części, argumenty)
TREES = {
    'maple_a': ('maple', broad, M4, dict(seed=101, H=8.6, W=7.6, base=.24, rmax=.17, tiers=1.15, n=850, top=.52)), 'maple_b': ('maple', broad, M4, dict(seed=102, H=8.2, W=8.2, base=.20, rmax=.18, stems=2, tiers=1.1, n=900, top=.50)), 'maple_c': ('maple', broad, M4, dict(seed=103, H=11.8, W=8.4, base=.28, rmax=.23, tiers=1.3, n=1150, step=.27, top=.55)), 'maple_d': ('maple', broad, M4, dict(seed=104, H=5.0, W=4.6, base=.22, rmax=.085, tiers=.9, n=480, step=.20, tw=.8, gap=.26)),
    'birch_a': ('birch', broad, B3, dict(seed=111, H=9.8, W=4.8, base=.24, rmax=.115, n=1150, gap=.20, up=.30, lean=.03, bark='birch', flat=.45, top=.42)), 'birch_b': ('birch', broad, B3, dict(seed=112, H=12.6, W=5.4, base=.30, rmax=.14, n=1350, gap=.21, up=.32, lean=.05, bark='birch', flat=.45, top=.45)), 'birch_c': ('birch', broad, B3, dict(seed=113, H=6.2, W=3.2, base=.20, rmax=.065, n=640, gap=.17, step=.20, up=.30, tw=.75, bark='birch', flat=.45, top=.42)),
    'oak_a': ('oak', broad, O3, dict(seed=121, H=11., W=9.6, base=.24, rmax=.26, n=1100, step=.27, bark='oak', top=.52)), 'oak_b': ('oak', broad, O3, dict(seed=122, H=8.4, W=7.0, base=.26, rmax=.17, n=760, bark='oak')),
    'sapling_a': ('sapling', broad, M4, dict(seed=131, H=3.9, W=2.6, base=.24, rmax=.038, n=230, step=.17, tw=.62, gap=.20, thin=.010, tiers=.6)), 'sapling_b': ('sapling', broad, M4, dict(seed=132, H=3.2, W=2.6, base=.16, rmax=.032, stems=2, n=220, step=.16, tw=.58, gap=.20, thin=.010)), 'sapling_c': ('sapling', broad, M4, dict(seed=133, H=2.0, W=1.6, base=.14, rmax=.018, stems=2, n=120, step=.13, tw=.45, gap=.17, thin=.009)),
    'bush_a': ('bush', broad, S3, dict(seed=141, H=1.8, W=2.6, base=.08, rmax=.020, stems=6, lean=.24, n=460, step=.14, tw=.62, gap=.115, thin=.009, bark='oak', shape=.6, top=.45)), 'bush_b': ('bush', broad, S3, dict(seed=142, H=1.5, W=2.2, base=.08, rmax=.018, stems=5, lean=.28, n=400, step=.13, tw=.58, gap=.110, thin=.009, bark='oak', shape=.6, top=.42)), 'tall_a': ('tall', broad, S3, dict(seed=143, H=2.8, W=2.2, base=.10, rmax=.026, stems=5, lean=.16, n=520, step=.16, tw=.66, gap=.125, thin=.010, bark='oak', shape=.7, up=.25)), 'tall_b': ('tall', broad, S3, dict(seed=144, H=2.4, W=2.4, base=.10, rmax=.024, stems=6, lean=.2, n=500, step=.15, tw=.64, gap=.125, thin=.010, bark='oak', shape=.7, up=.2)),
    'cedar_a': ('cedar', cedar, FIR, dict(seed=151, H=12.6, W=4.4, r0=.17)), 'cedar_b': ('cedar', cedar, FIR, dict(seed=152, H=15.5, W=4.8, r0=.21, bare=.20)), 'cedar_c': ('cedar', cedar, FIR, dict(seed=153, H=19.5, W=5.4, r0=.27, bare=.26)), 'cedar_d': ('cedar', cedar, FIR, dict(seed=154, H=6.0, W=3.0, r0=.075, bare=.06, whorl=.24)),
    'pine_a': ('pine', pine, PIN, dict(seed=161, H=11.8, W=6.6, r0=.19)), 'pine_b': ('pine', pine, PIN, dict(seed=162, H=14.5, W=7.4, r0=.23, bare=.50)), 'pine_c': ('pine', pine, PIN, dict(seed=163, H=7.2, W=5.4, r0=.13, bare=.30)),
    # świerk z gór, zimy i błotnego lasu: gałęzie od samej ziemi, na dole ciężko zwisają; dwa najmniejsze to młode drzewka, które ugina auto
    'fir_a': ('fir', cedar, FIR, dict(seed=181, H=11.6, W=4.7, r0=.17, bare=.05, whorl=.27, per=8.2, power=.86, droop=.40, bark='fir')), 'fir_b': ('fir', cedar, FIR, dict(seed=182, H=15.6, W=5.4, r0=.22, bare=.08, whorl=.28, per=8., power=.84, droop=.42, bark='fir')), 'fir_c': ('fir', cedar, FIR, dict(seed=183, H=8.2, W=3.9, r0=.12, bare=.04, whorl=.25, per=7.8, power=.88, droop=.34, bark='fir')), 'fir_d': ('fir', cedar, FIR, dict(seed=184, H=5.2, W=2.9, r0=.075, bare=.04, whorl=.23, per=7.2, power=.90, droop=.26, bark='fir')), 'fir_e': ('fir', cedar, FIR, dict(seed=185, H=2.6, W=1.8, r0=.036, bare=.04, whorl=.17, per=6.4, power=.92, droop=.14, bark='fir')), 'fir_f': ('fir', cedar, FIR, dict(seed=186, H=3.4, W=2.0, r0=.045, bare=.05, whorl=.19, per=6.2, power=.90, droop=.18, bark='fir')),
    'poplar_a': ('poplar', broad, B3, dict(seed=191, H=11.8, W=2.7, base=.10, rmax=.17, n=1250, gap=.17, up=.62, lean=.02, flat=.35, top=.40, shape=.7, shell=.5)), 'poplar_b': ('poplar', broad, B3, dict(seed=192, H=13.6, W=2.9, base=.12, rmax=.19, n=1350, gap=.18, up=.62, lean=.02, flat=.35, top=.42, shape=.7, shell=.5)),
    # uschnięte: bez liści, z cienkimi gałązkami; małe łamią się pod autem
    'dead_a': ('dead', broad, [], dict(seed=201, H=5.6, W=3.8, base=.26, rmax=.125, n=230, step=.22, tw=0, bark='dead', shell=.3)), 'dead_b': ('dead', broad, [], dict(seed=202, H=6.8, W=3.4, base=.34, rmax=.14, n=210, step=.25, tw=0, bark='dead', shell=.3, lean=.10)), 'dead_c': ('dead', broad, [], dict(seed=203, H=3.6, W=2.6, base=.22, rmax=.070, n=170, step=.17, tw=0, bark='dead', shell=.3)), 'dead_d': ('dead', broad, [], dict(seed=204, H=1.6, W=1.3, base=.12, rmax=.020, stems=3, lean=.16, n=120, step=.10, tw=0, bark='dead', shell=.3)),
    'log_a': ('log', fallen, [], dict(seed=211, L=3.1, R=.21)), 'log_b': ('log', fallen, [], dict(seed=212, L=2.5, R=.25)), 'log_c': ('log', fallen, [], dict(seed=213, L=3.7, R=.18)),
    'low_a': ('low', low, FIR, dict(seed=171, W=2.2, n=22)), 'low_b': ('low', low, FIR, dict(seed=172, W=1.8, n=18)),
}
def make(job):
    k, n = job
    if k == 'part': f, a = PARTS[n]; return k, n, f(*a).join(), None, None
    sp, f, parts, a = TREES[n]; m, I, bark = f(n, parts=parts, **a) if f not in (low, fallen) else f(n, **a); return k, n, m.join(), I, bark
def main():
    t0 = time.time(); want = sys.argv[1] if len(sys.argv) > 1 else '*'; jobs = [('part', p) for p in PARTS] + [('tree', t) for t in TREES if fnmatch.fnmatch(t, want)]; blob, head, at = [], {'meshes': [], 'trees': []}, 0; HULL = {}; C = np.array([[0, 0, 1.], [-1, 0, 0], [0, 1, 0]])
    def put(a): nonlocal at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
    with ProcessPoolExecutor(max(2, min(8, (os.cpu_count() or 4) // 2))) as ex:
        # kolory bez mnożnika w alfie: silnik gubi alfę, gdy zamienia gałązki na woksele
        for k, n, (p, nr, uv, w, c, i), I, bark in ex.map(make, jobs):
            col = np.c_[np.round(np.sqrt(np.clip(c, 0, 1)) * 255), np.full(len(c), 255)].astype(np.uint8); f = lambda x: x.astype(np.float32)
            head['meshes'].append({'name': n, 'mat': 'tree_bark_' + bark if bark else 'tree_leaf' if '_t' in n else 'tree_needle', 'v': len(p), 'i': len(i), 'pos': put(f(p @ C.T * 100)), 'nor': put(f(nr @ C.T)), 'uv': [put(f(uv)), put(f(w))], 'col': put(col), 'idx': put(i.astype(np.uint32))})
            if I is None: HULL[n] = p[::7]; continue
            sp, _, parts, _ = TREES[n]; L = [[] for _ in parts]; [L[j].append(np.r_[(C @ R @ C.T * s).T.ravel(), C @ x * 100]) for j, x, R, s in I]; head['trees'].append({'name': n, 'kind': sp, 'h': round(float(max(p[:, 1].max(), max((x + (HULL[parts[j]] * s2) @ R.T)[:, 1].max() for j, x, R, s2 in I) if I else 0)), 3), 'parts': [{'mesh': parts[j], 'n': len(l), 'o': put(f(np.array(l)))} for j, l in enumerate(L) if l]}); tri = {m['name']: m['i'] // 3 for m in head['meshes']}; print(f"{n:10} pień {len(i) // 3:6} trójkątów, części {len(I):4}, razem {(len(i) // 3 + sum(len(l) * tri[parts[j]] for j, l in enumerate(L))) / 1e6:5.2f} mln")
    j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); os.makedirs('Intermediate/Export', exist_ok=True); open('Intermediate/Export/trees.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob))
    if want == '*': json.dump({'kinds': {s: [[t['name'], t['h']] for t in head['trees'] if t['kind'] == s] for s in dict.fromkeys(v[0] for v in TREES.values())}}, open('Content/Drift/trees.json', 'w'), indent=1)
    print({m['name']: m['i'] // 3 for m in head['meshes'] if m['name'] in PARTS}); print(f'{at / 1e6:.1f} MB, {time.time() - t0:.1f} s')
if __name__ == '__main__': main()
