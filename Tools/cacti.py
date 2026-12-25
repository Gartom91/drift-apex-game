# Kaktusy i agawy kanionu: saguaro z żebrami, rzędami kolców i bliznami, opuncja z płatów z owocami, agawa z zębatymi liśćmi. Rozmiary, ramiona i układ płatów z oryginału (ten sam los), więc zderzenia pasują do obrazu.
# "C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" Tools/cacti.py     (układ roboczy jak w Tools/trees.py; UV0 = siła puchu kolców i jego brak, UV1 = rodzaj 0 skóra / 1 kolec / 2 suche, cień wgłębień)
import json, struct, time, numpy as np
from trees import Mesh, unit, UP
TAU = 2 * np.pi
def rng(seed):
    a = [seed & 0xffffffff]; M = 0xffffffff
    def f():
        a[0] = (a[0] + 0x6d2b79f5) & M; x = a[0]; t = ((x ^ (x >> 15)) * (1 | x)) & M; t = ((t + (((t ^ (t >> 7)) * (61 | t)) & M)) & M) ^ t; return ((t ^ (t >> 14)) & M) / 4294967296
    return f
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def grid(m, P, C, uv, w, wrap):
    """Siatka P[wiersz, kolumna, 3] z normalnymi z różnic; wrap: kolumny się zamykają (ostatnia = pierwsza)."""
    a, b = P.shape[:2]; dr = np.gradient(P, axis=0); dc = np.gradient(P, axis=1)
    if wrap: dc[:, 0] = dc[:, -1] = (P[:, 1] - P[:, -2]) / 2
    N = unit(np.cross(dc, dr)); g = np.arange(a * b).reshape(a, b); p, q, r, s = g[:-1, :-1], g[:-1, 1:], g[1:, 1:], g[1:, :-1]; F = np.stack([p, q, r, p, r, s], -1).reshape(-1, 3); m.add(P.reshape(-1, 3), N.reshape(-1, 3), uv.reshape(-1, 2), w.reshape(-1, 2), C.reshape(-1, 3), F); return N
def spines(m, at, d, L, w, col):
    """Kolce: pojedyncze trójkąty od at w kierunku d."""
    n = len(at); s = unit(np.cross(d, unit(np.random.default_rng(n).normal(0, 1, (n, 3))))) * (w / 2) ; P = np.stack([at - s, at + s, at + d * L[:, None]], 1).reshape(-1, 3); N = np.repeat(unit(np.cross(s, d)), 3, 0); C = np.stack([col * .62, col * .62, col * 1.15], 1).reshape(-1, 3); m.add(P, N, np.zeros((n * 3, 2)), (1, 1), C, np.arange(n * 3).reshape(-1, 3))
def cluster(m, r, at, out, up, k, lo, hi, w, col, tipc=None, flat=.75):
    """Po k kolców z każdej poduszki: gwiazda wokół normalnej, środkowy dłuższy."""
    n = len(at); a = r.uniform(0, TAU, (n, 1)) + np.arange(k)[None] / k * TAU + r.normal(0, .25, (n, k)); side = unit(np.cross(up, out)); u2 = np.cross(out, side); e = r.uniform(flat - .25, flat + .2, (n, k)); e[:, 0] = .25; d = out[:, None] * (1 - e)[..., None] + (side[:, None] * np.cos(a)[..., None] + u2[:, None] * np.sin(a)[..., None]) * e[..., None]; L = r.uniform(lo, hi, (n, k)); L[:, 0] *= 1.45; c = np.broadcast_to(np.asarray(col, float), (n, 3))[:, None] * np.exp(r.normal(0, .16, (n, k, 1))); spines(m, np.repeat(at, k, 0), unit(d.reshape(-1, 3)), L.ravel(), w, c.reshape(-1, 3))
def path(P, ds):
    P = np.asarray(P, float); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; n = max(6, int(L[-1] / ds)); s = np.linspace(0, L[-1], n); t = np.linspace(0, 1, len(P)); k = np.interp(s, L, t)
    # gładka krzywa przez punkty (Catmull–Rom), bo ramiona mają łagodny łuk
    i = np.clip((k * (len(P) - 1)).astype(int), 0, len(P) - 2); f = (k * (len(P) - 1) - i)[:, None]; Q = np.r_[2 * P[:1] - P[1:2], P, 2 * P[-1:] - P[-2:-1]]; a, b, c, d = Q[i], Q[i + 1], Q[i + 2], Q[i + 3]; return .5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f ** 2 + (3 * b - a - 3 * c + d) * f ** 3), s
def column(m, r, pts, R, ribs, arm):
    S, s = path(pts, .034); n = len(S); T = unit(np.gradient(S, axis=0)); a = unit(np.cross(T[0], [.13, .2, 1.] if abs(T[0][1]) > .5 else UP)); A = []
    for t in T: a = unit(a - t * (a @ t)); A.append(a)
    A = np.array(A); B = np.cross(T, A); L = s[-1]; dome = np.sqrt(np.clip(1 - np.clip((s - (L - R * 1.15)) / (R * 1.15), 0, 1) ** 2, 0, 1)); q = r.uniform(0, TAU, 5)
    k = R * dome * (1 + .035 * np.sin(s * 2.3 + q[0]) + .025 * np.sin(s * 5.9 + q[1])); k = k * (.62 + .38 * sm(0, .30, s)) if arm else k * (.86 + .14 * sm(.1, 1.3, s)); per = 6; c = ribs * per; th = np.arange(c + 1) / c * TAU; u = (np.arange(c + 1) % per) / per * 2 - 1; hump = 1 - np.abs(np.where(np.arange(c + 1) % per == 0, 1, u)) ** 1.5; wander = .10 * np.sin(s * 1.1 + q[2]) + .05 * np.sin(s * 3.7 + q[3]); TH = th[None] + wander[:, None]
    dep = .17 * (.55 + .45 * sm(0, .9, s)) * np.clip(dome, .35, 1); rad = k[:, None] * (1 + dep[:, None] * (hump[None] - .62) + .012 * np.sin(TH * 3 + s[:, None] * 7 + q[4]))
    # blizny: dziuple dzięcioła i zagojone rany
    col = np.array([.150, .196, .092]) * (.60 + .55 * hump)[None, :, None] * (1 + .10 * np.sin(s[:, None, None] * 1.7 + TH[..., None] * 2 + q[0])); young = sm(L - .5, L, s)[:, None, None]; col = col * (1 - young * .5) + np.array([.175, .225, .085]) * (.72 + .4 * hump)[None, :, None] * young * .5; ao = .42 + .58 * hump[None] * np.ones((n, 1)); kind = np.zeros((n, c + 1)); fuzz = np.ones((n, c + 1)) * (.55 + .45 * hump)[None]
    if not arm:
        z = 1 - sm(.35, 1.15, s[:, None] + .28 * np.sin(TH * 2 + q[1]) + .18 * np.sin(TH * 5 + q[2]) + .12 * np.sin(TH * 11 + s[:, None] * 9)); col = col * (1 - z[..., None]) + np.array([.150, .118, .082]) * (.55 + .6 * hump)[None, :, None] * z[..., None]; kind = np.maximum(kind, 2 * z); fuzz *= 1 - .8 * z
        for _ in range(int(r.integers(2, 5))):
            y0, t0, R0 = r.uniform(L * .5, L * .9), r.uniform(0, TAU), r.uniform(.030, .046); dd = np.hypot((s[:, None] - y0), ((TH - t0 + np.pi) % TAU - np.pi) * R) / R0; hole = 1 - sm(.55, .85, dd); lip = np.exp(-((dd - 1.12) / .30) ** 2); rad = rad - R0 * .85 * hole + R0 * .22 * lip; col = col * (1 - hole[..., None] * .92); col = col * (1 - lip[..., None] * .75) + np.array([.17, .135, .095]) * lip[..., None] * .75; kind = np.maximum(kind, 2 * np.maximum(hole, lip * .9)); fuzz *= 1 - np.maximum(hole, lip * .8)
    D = A[:, None] * np.cos(TH)[..., None] + B[:, None] * np.sin(TH)[..., None]; P = S[:, None] + D * rad[..., None]; rnd = r.random(); N = grid(m, P, np.clip(col, .004, 1), np.stack([fuzz, np.full_like(fuzz, rnd)], -1), np.stack([kind, ao], -1), True)
    # poduszki z kolcami co ok. 3,4 cm wzdłuż każdego żebra, na przemian
    i0 = np.arange(1, n - 1)[:, None] * np.ones((1, ribs), int); j0 = np.arange(ribs)[None] * per + per // 2; i0, j0 = i0.ravel(), (j0 * np.ones((n - 2, 1), int)).ravel(); ok = fuzz[i0, j0] > .5; i0, j0 = i0[ok], j0[ok]; at = P[i0, j0] - N[i0, j0] * .002; top = sm(L - .45, L, s[i0])[:, None]; cluster(m, r, at, N[i0, j0], T[i0], 6, .013, .030, .0021, np.array([.36, .30, .225]) * (1 - top) + np.array([.42, .30, .17]) * top)
def saguaro(seed):
    f = rng(seed); r = np.random.default_rng(900 + seed); m = Mesh(); H = 3.6 + f() * 2.4; t = np.linspace(0, 1, 9); column(m, r, np.c_[np.sin(t * 2) * .06, H * t - .2, 0 * t], .24, 19, False); n = 1 + int(f() * 3)
    for _ in range(n):
        a = f() * TAU; y = H * (.34 + f() * .22); L = .55 + f() * .3; up = H * (.22 + f() * .22); q = np.minimum(1, t * 2.6); e = np.maximum(0, (t - .2) / .8); o = .15 + L * np.sin(q * 1.57); column(m, r, np.c_[np.cos(a) * o, y + .12 * q + up * e * e + e * .15, np.sin(a) * o], .15, 13, True)
    return m
def pad(m, f, r, p, a, t, R, lv, top=2):
    v = .8 + f() * .35; ca, sa, ct, st = np.cos(a), np.sin(a), np.cos(t), np.sin(t); RY = np.array([[ca, 0, sa], [0, 1, 0], [-sa, 0, ca]]); M = RY @ np.array([[ct, -st, 0], [st, ct, 0], [0, 0, 1]]); S = 44; K = 15; ph = np.linspace(0, TAU, S + 1); rho = np.sin(np.linspace(0, 1, K) * np.pi / 2); q = r.uniform(0, TAU, 4); bend = r.normal(0, .16); wob = 1 + .025 * np.sin(ph * 3 + q[0]) + .02 * np.sin(ph * 5 + q[1]); wob[-1] = wob[0]; th = R * (.115 + .05 * (top - lv) / 2) * (1.35 if lv == top else 1)
    egg = np.stack([np.sin(ph) * .84 * R * wob * (1 + .16 * -np.cos(ph)), R * 1.06 - np.cos(ph) * R * 1.12 * wob], -1); mid = np.array([0, R * 1.06]); base = np.array([.165, .222, .088]) * v; corky = 1. if lv == top else 0.; where = []
    for sd in (1, -1):
        X = mid + (egg - mid) * rho[:, None, None]; z = sd * th * np.sqrt(np.clip(1 - rho ** 2.8, 0, 1))[:, None] * np.ones(S + 1); y = X[..., 1] / R; z = z * (.72 + .28 * sm(0, .9, y)) + bend * R * (y - .9) ** 2 * .35 + R * .012 * np.sin(X[..., 0] / R * 6 + q[2]) * np.sin(y * 5 + q[3]); L3 = np.concatenate([X, z[..., None]], -1); P = p + L3 @ M.T
        edge = sm(.86, 1, rho)[:, None] * np.ones(S + 1); c = base * (1 + .14 * np.sin(X[..., :1] / R * 3 + q[0]) * np.sin(y[..., None] * 3 + q[1])); c = c * (1 - edge[..., None] * .5) + np.array([.235, .215, .098]) * v * edge[..., None] * .5; z0 = np.clip(corky * (1 - sm(.35, 1.1, y + .2 * np.sin(ph * 4 + q[2]))) + (1 - sm(0, .16, y)) * .8, 0, 1); c = c * (1 - z0[..., None]) + np.array([.165, .125, .085]) * z0[..., None]
        if sd > 0: P, c, z0, edge = P[:, ::-1], c[:, ::-1], z0[:, ::-1], edge[:, ::-1]
        N = grid(m, P, np.clip(c, .004, 1), np.stack([.45 + 0 * z0, np.full_like(z0, v)], -1), np.stack([2 * z0, 1 - .25 * edge], -1), True); N = unit(N)
        # ukośna siatka poduszek
        g = .030; I, J = np.meshgrid(np.arange(-9, 10), np.arange(0, 19)); xy = np.stack([(I + .5 * (J % 2)) * g * 1.05, J * g * .86 + .02], -1).reshape(-1, 2); d = xy - mid; k = np.arctan2(d[:, 0], -d[:, 1]) % TAU; lim = np.array([np.interp(k, ph, egg[:, j]) for j in (0, 1)]).T; ro = np.linalg.norm(d, axis=1) / np.maximum(np.linalg.norm(lim - mid, axis=1), 1e-6); ok = ro < .965; ro, k = ro[ok], k[ok]
        ii = np.arcsin(np.clip(ro, 0, 1)) / (np.pi / 2) * (K - 1); jj = k / TAU * S; jj = S - jj if sd > 0 else jj; i, j = np.clip(ii.astype(int), 0, K - 2), np.clip(jj.astype(int), 0, S - 1); u, w = (ii - i)[:, None], (jj - j)[:, None]; at = (P[i, j] * (1 - u) + P[i + 1, j] * u) * (1 - w) + (P[i, j + 1] * (1 - u) + P[i + 1, j + 1] * u) * w; no = unit((N[i, j] * (1 - u) + N[i + 1, j] * u) * (1 - w) + (N[i, j + 1] * (1 - u) + N[i + 1, j + 1] * u) * w); keep = np.isfinite(at).all(1) & np.isfinite(no).all(1); at, no = at[keep], no[keep]
        # brodawka: niska piramidka z rdzawym meszkiem, z niej kolce
        s1 = unit(np.cross(no, M[:, 1])); s2 = np.cross(no, s1); an = np.arange(5) / 5 * TAU; ring = at[:, None] + (s1[:, None] * np.cos(an)[None, :, None] + s2[:, None] * np.sin(an)[None, :, None]) * .0042 - no[:, None] * .0006; V = np.concatenate([ring, (at + no * .0030)[:, None]], 1); n = len(at); F = np.concatenate([np.stack([np.arange(n) * 6 + e, np.arange(n) * 6 + (e + 1) % 5, np.arange(n) * 6 + 5], 1) for e in range(5)]); NN = np.concatenate([unit(ring - at[:, None] + no[:, None] * .004), no[:, None]], 1); m.add(V.reshape(-1, 3), NN.reshape(-1, 3), np.zeros((n * 6, 2)), (2, 1), np.array([.20, .115, .045]), F); cluster(m, r, at + no * .002, no, np.tile(M[:, 1], (n, 1)), 3, .012, .030, .0016, (.52, .46, .34), flat=.6)
    kids = []
    if lv > 0:
        for i in range(2):
            e = t + (.55 if i else -.5) + (f() - .5) * .4; ang = np.pi + (-.62 if i else .62) + r.normal(0, .10); o = np.array([np.sin(ang) * .84 * R * 1.10, R * 1.06 - np.cos(ang) * R * 1.06, 0]); na = a + (f() - .5) * 1.6; pad(m, f, r, p + M @ o, na, e, R * .82, lv - 1, top); kids.append(ang)
    else:
        for ang in np.pi + np.linspace(-.85, .85, 6)[r.random(6) < .42]:
            b = p + M @ np.array([np.sin(ang) * .84 * R * 1.14, R * 1.06 - np.cos(ang) * R * 1.10, 0]); d = unit(M @ np.array([np.sin(ang), -np.cos(ang), 0]) + r.normal(0, .12, 3)); ripe = r.random(); c = np.array([.24, .022, .040]) * ripe + np.array([.20, .20, .06]) * (1 - ripe); l = r.uniform(.036, .052); s = np.linspace(0, 1, 7); m.tube(b + d * (s * l)[:, None], np.array([.45, .8, 1, 1.04, 1, .86, .62]) * .0135, 9, (0, .9), c); m.tube(b + d * (l * np.array([.99, .955]))[:, None], np.array([.0085, .0015]), 9, (2, .5), (.12, .07, .04), cap=False)
def opuntia(seed):
    f = rng(seed); r = np.random.default_rng(70 + seed); m = Mesh()
    for _ in range(4): p = np.array([(f() - .5) * .5, -.04, 0]); p[2] = (f() - .5) * .5; a = f() * TAU; t = (f() - .5) * .5; pad(m, f, r, p, a, t, .17 + f() * .06, 2)
    return m
def leaf(m, r, az, e, L, w, v, dry):
    """Gruby rynnowaty liść: lico wklęsłe, spód wypukły, na brzegach haczyki, na końcu ciemny kolec."""
    n = 17; t = np.linspace(0, 1, n); el = e + (r.normal(-.05, .08) if not dry else -.35 * t) * 1 + np.where(t > .3, (t - .3) * (r.uniform(.05, .42) if not dry else -.5), 0); d = np.stack([np.cos(az) * np.cos(el), np.sin(el), np.sin(az) * np.cos(el)], -1); S = np.r_[[[0, 0, 0]], np.cumsum(d[:-1] * L / (n - 1), 0)] + np.array([np.cos(az) * .02, .035, np.sin(az) * .02]); 
    if dry: S[:, 1] = np.maximum(S[:, 1], .012)
    side = np.array([-np.sin(az), 0, np.cos(az)]); nrm = unit(np.cross(side, d)); nrm *= np.sign(nrm[:, 1:2] + 1e-6); W = w * np.interp(t, [0, .12, .42, .75, .93, 1], [.92, .74, 1.10, .74, .24, .03]); gut = W * (.42 if not dry else .8) * (1 - .3 * t); th = (.016 if not dry else .004) * (1 - t) ** .8 + .0018; x = np.linspace(-1, 1, 7); top = S[:, None] + side * (x[None] * W[:, None])[..., None] + nrm[:, None] * (gut[:, None] * (np.abs(x[None]) ** 1.7 - .45))[..., None]; xb = np.linspace(1, -1, 7)[1:-1]; bot = S[:, None] + side * (xb[None] * W[:, None])[..., None] + nrm[:, None] * (gut[:, None] * (np.abs(xb[None]) ** 1.7 - .45) - th[:, None] * (1 - xb[None] ** 2) ** .5 * 1.6)[..., None]; P = np.concatenate([top, bot, top[:, :1]], 1); X = np.r_[x, xb, x[:1]]; face = np.r_[np.ones(7), np.zeros(5), 1]
    g = np.array([.185, .238, .190]) * v if not dry else np.array([.30, .225, .135]) * v; c = g * (.80 + .34 * np.abs(X))[None, :, None] * np.ones((n, 1, 1)); mark = np.exp(-((np.abs(X)[None] - (.62 - .35 * t[:, None])) / .07) ** 2) * (t[:, None] > .15) * (t[:, None] < .85); c = c * (1 + .20 * mark[..., None] * (not dry)); tip = sm(.94, .99, t)[:, None, None]; c = c * (1 - tip) + np.array([.045, .028, .020]) * tip; base = (1 - sm(0, .22, t))[:, None, None]; c = c * (1 - .35 * base) + np.array([.24, .24, .17]) * .35 * base; N = grid(m, P, np.clip(c, .004, 1), np.stack([np.zeros((n, 13)), np.full((n, 13), v)], -1), np.stack([np.full((n, 13), 2. if dry else 0.), (.45 + .55 * t[:, None]) * np.where(face > 0, .82 + .18 * np.abs(X), .8)[None]], -1), True)
    k = np.linspace(.10, .92, int(L * .82 / .030)); 
    for sd in (0, 6):
        E = np.array([np.interp(k, t, top[:, sd, j]) for j in range(3)]).T; o = side * (-1 if sd == 0 else 1); dd = np.array([np.interp(k, t, d[:, j]) for j in range(3)]).T; spines(m, E - o * .002, unit(o * 1.0 - dd * .55 + r.normal(0, .12, E.shape)), r.uniform(.006, .011, len(E)), .0060, np.tile([.075, .045, .028], (len(E), 1)))
    spines(m, S[-1:], d[-1:], np.array([.030]), .0055, np.array([[.05, .03, .022]]))
def agave(seed):
    f = rng(seed); r = np.random.default_rng(40 + seed); m = Mesh()
    for i in range(26): L = .55 + f() * .2; v = .75 + f() * .4; leaf(m, r, i * 2.4, .25 + i / 26 * 1.1, L * r.uniform(.92, 1.08), .050, v, False)
    for i in range(9): leaf(m, r, i * 2.4 + 3, 1.38 + r.normal(0, .06), r.uniform(.34, .50), .034, r.uniform(.95, 1.15), False)
    for i in range(6): leaf(m, r, r.uniform(0, TAU), .10, r.uniform(.38, .55), .045, r.uniform(.8, 1.2), True)
    return m
def main():
    t0 = time.time(); blob, head, at = [], {'meshes': []}, 0
    def put(a): nonlocal at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
    g = lambda x: np.asarray(x).astype(np.float32); ue = lambda v: np.c_[v[:, 2], -v[:, 0], v[:, 1]]
    for name, m in [(f'saguaro{i}', saguaro(i + 1)) for i in range(3)] + [('opuntia0', opuntia(3)), ('opuntia1', opuntia(5)), ('agave0', agave(1)), ('agave1', agave(2))]:
        P, N, U, W, C, F = m.join(); F = F.reshape(-1, 3); a, b, c = P[F[:, 0]], P[F[:, 1]], P[F[:, 2]]; fl = np.sum(np.cross(b - a, c - a) * (N[F[:, 0]] + N[F[:, 1]] + N[F[:, 2]]), 1) < 0; ar = np.linalg.norm(np.cross(b - a, c - a), axis=1); F[fl] = F[fl][:, ::-1]; F = F[ar > 1e-11]; P, N = ue(P) * 100, unit(ue(N)); bad = ~np.isfinite(P).all(1) | ~np.isfinite(N).all(1); assert not bad.any(), (name, bad.sum())
        head['meshes'].append({'name': name, 'mat': 'cactus', 'v': len(P), 'i': int(F.size), 'pos': put(g(P)), 'nor': put(g(N)), 'uv': [put(g(U)), put(g(W))], 'col': put(np.c_[np.round(np.sqrt(np.clip(C, 0, 1)) * 255), np.full(len(C), 255)].astype(np.uint8)), 'idx': put(F.astype(np.uint32).ravel())}); print(f'{name}: {len(F)} trójkątów, odwróconych {fl.mean():.2f}, wymiary {np.ptp(P, 0).round()} cm')
    j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open('Intermediate/Export/cacti.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob)); print(f'{at / 1e6:.1f} MB, {time.time() - t0:.1f} s')
if __name__ == '__main__': main()
