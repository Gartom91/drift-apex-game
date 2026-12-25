# Dokładny model auta do próbki jakości: bierze powłokę nadwozia z gry i zamienia szczegóły malowane w shaderze na prawdziwą geometrię
# (szczeliny paneli, wnęki lamp, lampy, atrapa, dyfuzor, spojler). Obrys, rozstaw kół i wnętrze zostają bez zmian.
# "C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" Tools/car.py [auto]; wszystkie naraz: Tools/cars.sh
# Układ roboczy jak w oryginale (metry, X w bok, Y do góry, Z do przodu); zapis w układzie UE (cm): X = z, Y = -x, Z = y.
import json, os, struct, sys, time, numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); T0 = time.time()
ID = sys.argv[1] if len(sys.argv) > 1 and __name__ == '__main__' else 's13x'; RAW = open(ROOT + f'/Intermediate/Export/car_{ID}.dax', 'rb').read(); _n = struct.unpack('<I', RAW[4:8])[0]; HEAD = json.loads(RAW[8:8 + _n]); BASE = 8 + _n; CAR = HEAD['car']; S = CAR['shape']; K_ = .895 if ID == 'kumo' else 1; [S.__setitem__(k, [[x * K_, y] for x, y in S[k]]) for k in ('head', 'tailL', 'grille', 'vent')] # wąskie auto ma w oryginale obrysy lamp z szerszego, więc zachodziły na boki
ZO = -CAR['zo'] / 100
UP = np.array([0., 1, 0]); unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)
def step(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def source(name):
    m = next(m for m in HEAD['meshes'] if m['name'] == name); p = np.frombuffer(RAW, np.float32, m['v'] * 3, BASE + m['pos']).reshape(-1, 3).astype(float); n = np.frombuffer(RAW, np.float32, m['v'] * 3, BASE + m['nor']).reshape(-1, 3).astype(float); f = np.frombuffer(RAW, np.uint32, m['i'], BASE + m['idx']).reshape(-1, 3).astype(np.int64)
    return np.stack([-p[:, 1] / 100, p[:, 2] / 100, p[:, 0] / 100 + ZO], 1), unit(np.stack([-n[:, 1], n[:, 2], n[:, 0]], 1)), f
# ── POLA ── odległości ze znakiem od krawędzi, ujemne w środku
def inset(poly, r):
    v = np.array(poly, float); a = .5 * np.sum(v[:, 0] * np.roll(v[:, 1], -1) - np.roll(v[:, 0], -1) * v[:, 1]); v = v if a > 0 else v[::-1]; out = []
    for i in range(len(v)):
        p, q, n = v[i - 1], v[i], v[(i + 1) % len(v)]; d0, d1 = unit(q - p), unit(n - q); n0, n1 = np.array([-d0[1], d0[0]]), np.array([-d1[1], d1[0]]); A = np.array([n0, n1]); out.append(np.linalg.solve(A, [n0 @ (q + n0 * r), n1 @ (q + n1 * r)]))
    return np.array(out)
def sdp(poly, x, y, r=0., mirror=False):
    v = inset([(-.25 if mirror and a == 0 else a, b) for a, b in poly], r); d = np.full(len(x), 1e9); s = np.ones(len(x))
    for i in range(len(v)):
        ex, ey = v[i - 1] - v[i]; wx, wy = x - v[i][0], y - v[i][1]; t = np.clip((wx * ex + wy * ey) / (ex * ex + ey * ey), 0, 1); d = np.minimum(d, (wx - ex * t) ** 2 + (wy - ey * t) ** 2); c1, c2, c3 = y >= v[i][1], y < v[i - 1][1], ex * wy > ey * wx; s = np.where((c1 & c2 & c3) | ~(c1 | c2 | c3), -s, s)
    return s * np.sqrt(d) - r
def sdbox(x, y, a, b, r=0.): u, v = np.abs(x) - a + r, np.abs(y) - b + r; return np.hypot(np.maximum(u, 0), np.maximum(v, 0)) + np.minimum(np.maximum(u, v), 0) - r
BELT = lambda z: np.interp(z, *zip(*S['belt'])); SEAMR = min(q[1] for q in S['tailL']) - .045; SEAMF = min(q[1] for q in S['head']) - .035; AR = S['arch']; WF, WR = S['wheelF'], S['wheelR']; HZ = max(S['door'][2][0], S['door'][3][0]) + .18; HANDLE = np.interp(HZ, *zip(*S['belt'])) - .072; YB = lambda z: np.interp(z, *zip(*S['yb'])); LAMP = S['lampStyle']; ZF, ZR = S['zf'], S['zr']; DT = YB(ZR) + .085; REFL = YB(ZR) + .152; MF, MR_ = WF + AR + .19, WR - AR - .20; GY = min(min(q[1] for p in S['side'] for q in p), BELT(S['ws'][0][1]) + .0) - .035; PIPES = [e[0] for e in CAR['exhaust']]
TX = min(q[0] for q in S['tailL']) + .06 # pionowe szczeliny klapy przy lampach
def quad(z0, z1, y0, y1, lean): return [(z0 + lean, y0), (z1 + lean, y0 + .012), (z1, y1), (z0, y1 - .008)]
_hx = lambda z: np.interp(z, *zip(*sorted((b, a) for a, b in S['hood'][1:3]))); _hz0, _hz1 = S['hood'][3][1], S['hood'][0][1]; HX = lambda z: _hx(z) * np.interp(z, [_hz0, _hz1], [.62, .42]) # przetłoczenie maski: zbiega się od podszybia do nosa
LZ = _hz0 + (_hz1 - _hz0) * .30; LOUVRE = [(3., 3.), (3.1, 3.), (3.1, 3.1), (3., 3.1)] if S['scoop'] else [(.115, LZ + .20), (HX(LZ + .23) - .055, LZ + .23), (HX(LZ) - .055, LZ), (.150, LZ - .03)]; _dz = (WR + AR + min(S['door'][2][0], S['door'][3][0])) / 2; _dy = S['belt'][2][1] - .30; DUCT = quad(_dz - .105, _dz + .075, _dy - .065, _dy + .065, .035)
def creases(A, f=None):
    """Linie przetłoczeń: (odległość ze znakiem, waga). Z nich liczy się i wygięcie blachy, i zagęszczenie siatki."""
    q, n = A[:, 6:9], A[:, 9:12]; x, y, z = q.T; ax = np.abs(x); nx, ny, nz = np.abs(n[:, 0]), n[:, 1], n[:, 2]; side = step(.45, .75, nx); f = f or fields(A, ('arch', 'grille')); zf, zr = S['zf'], S['zr']; low = np.interp(z, [WR + AR, WF - AR], [.475, .365])
    return {'arch': f['arch'], 'mouth': f['grille'], 'bok': (y - BELT(z) + .112, side * step(zr + .03, zr + .32, z) * step(zf - .20, zf - .55, z)), 'dol': (y - low, side * step(WF - AR - .01, WF - AR - .20, z) * step(WR + AR + .01, WR + AR + .16, z)),
        'maska': (ax - HX(z), step(.45, .75, ny) * step(_hz0 - .02, _hz0 + .14, z) * step(_hz1 + .02, _hz1 - .16, z)), 'przod': (y - SEAMF + .012, step(WF + AR + .03, WF + AR + .15, z) * step(.75, .45, ny) * step(-.6, -.2, ny)), 'tyl': (y - SEAMR + .083, step(WR - AR - .03, WR - AR - .15, z) * step(.75, .45, ny) * step(-.6, -.2, ny)),
        'rynna': (ax - np.interp(z, *zip(*S['cr'])) + .080, step(.70, .85, ny) * step(S['rw'][2][1] + .06, S['rw'][2][1] + .16, z) * step(S['ws'][2][1] - .06, S['ws'][2][1] - .16, z) * (y > BELT(z) + .2)), 'kaczy': (z - zr - .070, step(.15, .45, ny) * (z < zr + .35) * step(.74, .60, ax))}
def sculpt(A, F):
    """Wygina blachę: ostra linia pod oknami, podcięcie drzwi, poszerzone nadkola, garb maski, krawędzie zderzaków, rynny dachu i podwinięta klapa."""
    c = creases(A); d = np.zeros(len(A)); t = lambda u, a, p=1.5: np.clip(1 - np.maximum(u, 0) / a, 0, 1) ** p
    u, w = c['bok']; d += .0105 * w * np.where(u > 0, t(u, .045), t(-u, .150, 1.7)); u, w = c['dol']; d -= .0145 * w * step(0, .020, -u) * (1 - step(.055, .185, -u)); u, w = c['maska']; d += .0130 * w * np.where(u > 0, t(u, .050), 1 - .30 * step(0, .30, -u))
    for k, a in (('przod', .0085), ('tyl', .0095)): u, w = c[k]; d += a * w * np.where(u > 0, t(u, .030), t(-u, .090, 1.7))
    u, w = c['rynna']; d -= .0045 * w * np.exp(-(u / .0062) ** 2); da = c['arch']; side = step(.25, .6, np.abs(A[:, 9])) * (np.abs(A[:, 6]) > .5); d += side * (da < 1) * (.0150 * (1 - step(0, .115, da)) + .0060 * (1 - step(.0245, .0290, da))); dg = c['mouth']; d += .0052 * (dg < 1) * (1 - step(.0125, .0190, dg))
    P = A[:, :3] + A[:, 3:6] * d[:, None]; u, w = c['kaczy']; P[:, 1] += .021 * w * np.where(u > 0, t(u, .150, 1.8), t(-u, .035, 1.2)); x = A[:, 6]; roof = step(.75, .9, A[:, 10]) * (A[:, 7] > BELT(A[:, 8]) + .25); P[:, 1] -= .007 * roof * np.exp(-(x / .13) ** 2) * step(S['rw'][2][1] + .02, S['rw'][2][1] + .25, A[:, 8]) * step(S['ws'][2][1] - .02, S['ws'][2][1] - .25, A[:, 8])
    m = np.linalg.norm(P - A[:, :3], axis=1) > 1e-6; N = normals(P, F); touch = np.zeros(len(P), bool); touch[F[m[F].any(1)]] = True; A = A.copy(); A[:, :3] = P; A[touch, 3:6] = N[touch]; return A
def fields(A, want=None):
    """Pola wybranych szczegółów (want: nazwa albo wszystkie). Każde liczy się tylko dla wierzchołków, których może dotyczyć."""
    q, n = A[:, 6:9], A[:, 9:12]; x, y, z = q.T; ax = np.abs(x); nx, ny, nz = np.abs(n[:, 0]), n[:, 1], n[:, 2]; want = (want,) if isinstance(want, str) else want; need = lambda *k: want is None or any(q in k for q in want); F = {}
    def on(c, f): v = np.full(len(q), 9.); i = np.flatnonzero(c); v[i] = f(ax[i], y[i], z[i]) if len(i) else 9.; return v
    rear, front = (z < S['zr'] + .35) & (ny < .75), z > S['zf'] - .45
    if need('glass', 'gap'): F['glass'] = np.minimum(np.maximum(on((ax > .42) & (nx >= .1) & (y > GY), lambda x, y, z: np.minimum(sdp(S['side'][0], z, y, .018), sdp(S['side'][1], z, y, .018))), (.38 - nx) * .15), # próg nachylenia blachy jako łagodne przejście, skok dawał ząbki na listwie
             on((ny >= .12) & (y > GY - .02), lambda x, y, z: np.minimum(sdp(S['ws'], x, z, .045, True), sdp(S['rw'], x, z, .045, True))))
    if need('arch'): F['arch'] = on(ax > .5, lambda x, y, z: np.minimum(np.hypot(z - WF, y - .32), np.hypot(z - WR, y - .32)) - AR)
    if need('tail', 'gap'): F['tail'] = on(rear, lambda x, y, z: sdp(S['tailL'], x, y, .020))
    if need('head', 'gap'): F['head'] = on(front, lambda x, y, z: sdp(S['head'], x, y, .016))
    if need('grille'): F['grille'] = on(front & (ny < .8), lambda x, y, z: np.minimum(sdp(S['grille'], x, y, .012, True), np.minimum(sdp(S['intake'], x, y, .030, True), sdp(S['vent'], x, y, .020))))
    if need('diff'): F['diff'] = np.maximum(sdbox(ax, y - (DT - .2925), .600, .2925, .035), z - ZR - .28)
    if need('plate'): F['plate'] = on(rear & (nz < -.3), lambda x, y, z: sdbox(x, y - S['plateY'], .222, .094, .022))
    if need('pocket'): F['pocket'] = on((ax > .6) & (y < .9), lambda x, y, z: (np.hypot((z - HZ) / .100, (y - HANDLE) / .030) - 1) * .03)
    if need('duct'): F['duct'] = on((ax > .5) & (nx > .5) & (np.abs(z - _dz) < .3), lambda x, y, z: sdp(DUCT, z, y, .010))
    if need('louvre'): F['louvre'] = on((ny > .5) & (z > _hz0 - .15), lambda x, y, z: sdp(LOUVRE, x, z, .012))
    if need('refl'): F['refl'] = on(rear, lambda x, y, z: sdbox(x - .60, y - REFL, .078, .013, .006))
    if need('mark'): F['mark'] = on((ax > .5) & (nx > .35), lambda x, y, z: np.minimum(sdbox(z - MF, y - .490, .054, .0135, .008), sdbox(z - MR_, y - .545, .054, .0135, .008)))
    if need('gap'):  # szczeliny: |odległość| od linii podziału blach
        zr0, zf0 = WR - AR - .03, WF + AR + .03; lf = z - zf0 + (y - .5) * .25; lr = z - zr0 - (y - .5) * .2; fy = np.interp(-1.2, *zip(*S['belt'])) - .13
        F['gap'] = np.where((F['tail'] < .006) | (F['head'] < .006) | (F['glass'] < .02), 9., np.minimum.reduce([
            on((ax > .55) & (nx > .35) & (y < S['side'][0][0][1] + .01), lambda x, y, z: np.abs(sdp(S['door'], z, y, .022))), on((ny > .4) & (z > _hz0 - .15), lambda x, y, z: np.abs(sdp(S['hood'], x, z, .05, True))), on((ny > .4) & (z < S['trunk'][3][1] + .2), lambda x, y, z: np.abs(sdp(S['trunk'], x, z, .045, True))),
            on((ax > .5) & (z > 0) & (y < SEAMF + .002), lambda x, y, z: np.abs(z - zf0 + (y - .5) * .25)), on((ax > .5) & (z < 0) & (y < SEAMR + .002), lambda x, y, z: np.abs(z - zr0 - (y - .5) * .2)), on((z < 0) & (ny < .7) & (lr < 0), lambda x, y, z: np.abs(y - SEAMR - .002)), on((z > 0) & (ny < .7) & (lf > 0), lambda x, y, z: np.abs(y - SEAMF - .002)),
            on((z < S['trunk'][1][1] + .004) & (z < ZR + .18) & (y > SEAMR) & (ny < .8), lambda x, y, z: np.abs(x - TX)), on((x < 0) & (z < 0) & (nx > .5), lambda x, y, z: np.abs(np.hypot(z - WR - .12, y - fy) - .075))]))
    return F
# ── SIATKA ── A: położenie, normalna, położenie i normalna sprzed odkształceń (z nich liczą się pola)
def weld(P, N, F):
    k = np.round(P * 2e4).astype(np.int64); _, i, inv = np.unique(k, axis=0, return_index=True, return_inverse=True); inv = inv.ravel(); n = np.zeros((len(i), 3)); np.add.at(n, inv, N); F = inv[F]; F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]; P = P[i]; n = unit(n); return np.c_[P, n, P, n], F
def edges(F): e = np.sort(F[:, [[0, 1], [1, 2], [2, 0]]].reshape(-1, 2), 1); m = F.max() + 1; k, i, inv = np.unique(e[:, 0] * m + e[:, 1], return_index=True, return_inverse=True); return e[i], inv.reshape(-1, 3)
def refine(A, F, size, rounds=5):
    """Zagęszcza siatkę tam, gdzie zaraz będzie krawędź. Środek boku leży na łuku wyznaczonym przez normalne (PN), więc krzywizna się nie łamie."""
    for _ in range(rounds):
        E, I = edges(F); a, b = A[E[:, 0]], A[E[:, 1]]; d = b[:, :3] - a[:, :3]; L = np.linalg.norm(d, axis=1); s = size(A); hot = L > np.minimum(s[E[:, 0]], s[E[:, 1]]) + L * .12
        if not hot.any(): break
        w1, w2 = (d * a[:, 3:6]).sum(1), -(d * b[:, 3:6]).sum(1); w1, w2 = np.clip(w1, -L * .3, L * .3), np.clip(w2, -L * .3, L * .3); m = (a + b) / 2; m[:, :3] -= (w1[:, None] * a[:, 3:6] + w2[:, None] * b[:, 3:6]) / 8; m[:, 3:6] = unit(m[:, 3:6]); m[:, 6:9] = m[:, :3]; m[:, 9:12] = m[:, 3:6]
        new = np.full(len(E), -1); new[hot] = len(A) + np.arange(hot.sum()); A = np.r_[A, m[hot]]; M = new[I]; k = (M >= 0).sum(1); out = [F[k == 0]]; f, g = F[k == 3], M[k == 3]; out += [np.stack(q, 1) for q in ((f[:, 0], g[:, 0], g[:, 2]), (g[:, 0], f[:, 1], g[:, 1]), (g[:, 2], g[:, 1], f[:, 2]), (g[:, 0], g[:, 1], g[:, 2]))]
        def turn(sel, first): f, g = F[sel], M[sel]; r = first(g >= 0); j = (r[:, None] + np.arange(3)) % 3; q = np.arange(len(f))[:, None]; return f[q, j], g[q, j]
        f, g = turn(k == 1, lambda h: h.argmax(1)); out += [np.stack(q, 1) for q in ((f[:, 0], g[:, 0], f[:, 2]), (g[:, 0], f[:, 1], f[:, 2]))]; f, g = turn(k == 2, lambda h: ((~h).argmax(1) + 1) % 3); out += [np.stack(q, 1) for q in ((f[:, 0], g[:, 0], f[:, 2]), (g[:, 0], f[:, 1], g[:, 1]), (g[:, 0], g[:, 1], f[:, 2]))]; F = np.concatenate(out)
    return A, F
def clip(A, F, f):
    """Tnie siatkę wzdłuż f = 0. Zwraca wierzchołki, trójkąty po obu stronach i brzegi cięcia (skierowane tak jak ich trójkąty)."""
    f = np.where(np.abs(f) < 1e-7, 1e-7, f); s = f[F] < 0; k = s.sum(1); neg, pos, bn, bp = [F[k == 3]], [F[k == 0]], [], []; T, side = [], []
    for lone in (True, False): c = k == (1 if lone else 2); t = F[c]; i = (s[c] == lone).argmax(1); T.append(t[np.arange(len(t))[:, None], (i[:, None] + np.arange(3)) % 3]); side += [lone] * len(t)
    T = np.concatenate(T); side = np.array(side, bool)
    if len(T):
        e = np.sort(np.r_[T[:, [0, 1]], T[:, [0, 2]]], 1); m = len(A) + 1; u, i, inv = np.unique(e[:, 0] * m + e[:, 1], return_index=True, return_inverse=True); a, b = e[i].T; t = (f[a] / (f[a] - f[b]))[:, None]; V = A[a] * (1 - t) + A[b] * t; V[:, 3:6] = unit(V[:, 3:6]); V[:, 9:12] = unit(V[:, 9:12]); inv = inv.ravel() + len(A); A = np.r_[A, V]; e1, e2 = inv[:len(T)], inv[len(T):]
        for l, tri, quad, b1, b2 in ((True, neg, pos, bn, bp), (False, pos, neg, bp, bn)): c = side == l; v0, v1, v2, p, q = T[c, 0], T[c, 1], T[c, 2], e1[c], e2[c]; tri.append(np.stack([v0, p, q], 1)); quad += [np.stack([p, v1, v2], 1), np.stack([p, v2, q], 1)]; b1.append(np.stack([p, q], 1)); b2.append(np.stack([q, p], 1))
    z = np.zeros((0, 2), int); return A, np.concatenate(neg), np.concatenate(pos), np.concatenate(bn or [z]), np.concatenate(bp or [z])
def lip(A, B, r, depth, dir=None, steps=3):
    """Zawija brzeg blachy: łuk o promieniu r, a potem ścianka w głąb. Zwraca (P, N, F)."""
    i, inv = np.unique(B, return_inverse=True); b = inv.reshape(-1, 2); P, N = A[i, :3], A[i, 3:6]; d = unit(P[b[:, 1]] - P[b[:, 0]]); T = np.zeros_like(P); t = np.cross(d, N[b[:, 0]] + N[b[:, 1]]); [np.add.at(T, b[:, k], t) for k in (0, 1)]; T = unit(T - N * (T * N).sum(1, keepdims=True)); rows = [(P, N)]
    for a in np.linspace(0, np.pi / 2, steps + 1)[1:]: rows.append((P + T * r * np.sin(a) - N * r * (1 - np.cos(a)), N * np.cos(a) + T * np.sin(a)))
    w = -N if dir is None else unit(np.asarray(dir(P) if callable(dir) else dir, float)) * np.ones_like(P); wn = unit(T - w * (T * w).sum(1, keepdims=True)); rows += [(rows[-1][0], wn), (rows[-1][0] + w * depth, wn)]; n = len(P); F = []
    for k in range(len(rows) - 1):
        if k == steps: continue
        a, c = b[:, 0] + k * n, b[:, 1] + k * n; F += [np.stack([c, a, a + n], 1), np.stack([c, a + n, c + n], 1)]
    return np.concatenate([q[0] for q in rows]), np.concatenate([q[1] for q in rows]), np.concatenate(F)
def normals(P, F): f = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); n = np.zeros_like(P); [np.add.at(n, F[:, k], f) for k in range(3)]; return unit(n)
# ── CZĘŚCI ── UV1 = (rodzaj powierzchni, chropowatość; dla lakieru wysokość nad ziemią, bo położenie z bufora głębi myli się na skraju sylwetki). Rodzaj czyta shader (Shaders/Car.ush): 0 lakier, 1 tworzywo, 2 metal, 3 tablica, 4 klosz czerwony, 5 klosz cofania, 6 klosz pomarańczowy, 7 karbon, 8 żarnik, 9 odblask, 10 klosz przezroczysty
OUT = {'shell': [], 'lens': [], 'glass': [], 'gt': [], 'lip': [], 'duck': []}; TO = ['shell'] # wing: spojler jest osobną siatką, bo może się urwać
def put(M, kind, col=(1, 1, 1), rough=.4, uv=None, to=None, mirror=False):
    to = to or TO[0]
    P, N, F = M; n = len(P); uv = np.zeros((n, 2)) if uv is None else uv; one = lambda P, N, F: OUT[to].append((P, N, uv, np.c_[np.full(n, float(kind)), P[:, 1] if kind == 0 else np.full(n, float(rough))], np.broadcast_to(np.asarray(col, float), (n, 3)), F)); one(P, N, F)
    if mirror: m = np.array([-1, 1, 1]); one(P * m, N * m, F[:, ::-1])
def part(A, F, off=0., dir=None): i, inv = np.unique(F, return_inverse=True); P, N = A[i, :3], A[i, 3:6]; return P + (N if dir is None else np.asarray(dir, float)) * off, N, inv.reshape(-1, 3)
def grid(P, flip=False, loop=False):
    """Siatka z tablicy punktów (n, m, 3)."""
    n, m = P.shape[:2]; g = np.arange(n * m).reshape(n, m); g = np.c_[g, g[:, :1]] if loop else g; a, b, c, d = g[:-1, :-1].ravel(), g[:-1, 1:].ravel(), g[1:, 1:].ravel(), g[1:, :-1].ravel(); F = np.r_[np.stack([a, b, c], 1), np.stack([a, c, d], 1)]; F = F[:, ::-1] if flip else F; P = P.reshape(-1, 3); return P, normals(P, F), F
def lathe(prof, c, axis, seg=72, up=UP):
    """Bryła obrotowa: profil (promień, wysokość wzdłuż osi) od środka na zewnątrz, lico jest wtedy zwrócone w stronę osi. UV: promień względny i kąt."""
    w = unit(np.asarray(axis, float)); u = unit(np.cross(up, w)); v = np.cross(w, u); q = np.array(prof, float); a = np.arange(seg + 1) / seg * 2 * np.pi; d = u[None] * np.cos(a)[:, None] + v[None] * np.sin(a)[:, None]; P = np.asarray(c) + q[:, 0, None, None] * d[None] + q[:, 1, None, None] * w; M = grid(P, flip=True); R = q[:, 0].max(); P2, N, F = M; N = N.reshape(len(q), seg + 1, 3); N[:, 0] = N[:, -1] = unit(N[:, 0] + N[:, -1]); N[q[:, 0] < 1e-6] = w * np.sign((N[q[:, 0] < 1e-6] @ w).mean() or 1) if (q[:, 0] < 1e-6).any() else 0; return P2, N.reshape(-1, 3), F, np.stack(np.broadcast_arrays(q[:, 0, None] / R, (a / 2 / np.pi)[None]), -1).reshape(-1, 2)
def rbox(c, h, r, R=np.eye(3), k=5):
    """Prostopadłościan z zaokrąglonymi krawędziami."""
    P, N, F = [], [], []; h = np.asarray(h, float); r = min(r, h.min() * .999); t = np.r_[[-1.] * 0, np.linspace(-1, 1, 2 * k + 2)]
    for ax in range(3):
        for s in (1, -1):
            u, v = (ax + 1) % 3, (ax + 2) % 3; g = np.stack(np.meshgrid(t, t, indexing='ij'), -1).reshape(-1, 2); q = np.zeros((len(g), 3)); q[:, ax] = s; q[:, u], q[:, v] = g[:, 0], g[:, 1]; e = np.tan(q * np.pi / 4); e[:, ax] = s; inner = np.where(np.abs(q) >= 1 / (2 * k + 1) - 1e-9, np.sign(q), 0) * (h - r); n = unit(e); P.append(inner + n * r); N.append(n); m = len(t); i = np.arange(m * m).reshape(m, m); a, b, c2, d = i[:-1, :-1].ravel(), i[1:, :-1].ravel(), i[1:, 1:].ravel(), i[:-1, 1:].ravel(); f = np.r_[np.stack([a, b, c2], 1), np.stack([a, c2, d], 1)] + sum(len(x) for x in P[:-1]); F.append(f if s > 0 else f[:, ::-1])
    return np.asarray(c) + np.concatenate(P) @ R.T, np.concatenate(N) @ R.T, np.concatenate(F)
def rounded(poly, r, k=6):
    """Wielokąt z zaokrąglonymi narożami, przeciwnie do wskazówek zegara."""
    v = np.array(poly, float); a = np.sum(v[:, 0] * np.roll(v[:, 1], -1) - np.roll(v[:, 0], -1) * v[:, 1]); v = v if a > 0 else v[::-1]; out = []
    for i in range(len(v)):
        p, q, n = v[i - 1], v[i], v[(i + 1) % len(v)]; l0, l1 = np.linalg.norm(p - q), np.linalg.norm(n - q); s = min(r, l0 * .48, l1 * .48); A, B = q + (p - q) / l0 * s, q + (n - q) / l1 * s
        for t in np.linspace(0, 1, k): out.append((1 - t) ** 2 * A + 2 * t * (1 - t) * q + t * t * B)
    return np.array(out)
def slab(poly, c, e1, e2, t, bevel=.001):
    """Płytka o grubości t z fazą; poly w osiach e1, e2, normalna e1×e2."""
    v = np.array(poly, float); n = len(v); e1, e2 = np.asarray(e1, float), np.asarray(e2, float); w = np.cross(e1, e2); d = unit(np.roll(v, -1, 0) - np.roll(v, 1, 0)); o = np.stack([d[:, 1], -d[:, 0]], 1); at = lambda q, z: np.asarray(c) + q[:, :1] * e1 + q[:, 1:] * e2 + w * z; O = o[:, :1] * e1 + o[:, 1:] * e2; P, N, F = [], [], []; k = 0
    for s in (1, -1): q = np.r_[at(v - o * bevel, s * t / 2), at(v.mean(0)[None], s * t / 2)]; P.append(q); N.append(np.tile(w * s, (n + 1, 1))); i = np.arange(n); f = np.stack([np.full(n, n), i, (i + 1) % n], 1) + k; F.append(f if s > 0 else f[:, ::-1]); k += n + 1
    rows = [(at(v - o * bevel, t / 2), unit(w + O * .3)), (at(v, t / 2 - bevel), unit(O + w * .3)), (at(v, -t / 2 + bevel), unit(O - w * .3)), (at(v - o * bevel, -t / 2), unit(O * .3 - w))]
    for a, b in zip(rows[:-1], rows[1:]): i = np.arange(n); j = (i + 1) % n; P += [a[0], b[0]]; N += [a[1], b[1]]; F.append(np.r_[np.stack([i, i + n, j + n], 1), np.stack([i, j + n, j], 1)] + k); k += 2 * n
    return np.concatenate(P), np.concatenate(N), np.concatenate(F)
def near(A, mask, axes, q, k=4):
    """Średnia ważona najbliższych wierzchołków powłoki: do stawiania części na blasze."""
    V = A[mask]; q = np.atleast_2d(np.asarray(q, float)); out = np.zeros((len(q), 6))
    for s in range(0, len(q), 256): d = ((q[s:s + 256, None] - V[None][:, :, axes]) ** 2).sum(-1); i = np.argpartition(d, k, 1)[:, :k]; w = 1 / (np.take_along_axis(d, i, 1) + 1e-8); out[s:s + 256] = (V[i][:, :, :6] * w[..., None]).sum(1) / w.sum(1)[:, None]
    return out
def main():
    A, F = weld(*source('body_paint')); n0 = len(F)
    def size(A):
        f = fields(A); d = np.minimum.reduce([np.abs(f[k]) for k in ('glass', 'tail', 'head', 'grille', 'diff', 'plate', 'refl', 'mark', 'duct', 'louvre')] + [np.abs(f['arch']) * 1.5, np.abs(f['gap']) * .9, np.maximum(f['pocket'], 0) * .6]); c = creases(A, f); d = np.minimum.reduce([d, np.abs(f['arch'] - .0268)] + [np.where(w > .01, np.abs(u) * .8, 9.) for u, w in (c[k] for k in ('bok', 'dol', 'maska', 'przod', 'tyl', 'rynna', 'kaczy'))]); return .0036 + 1.05 * np.maximum(d - .0040, 0)
    A, F = refine(A, F, size); print(f'zagęszczanie {n0} → {len(F)} trójkątów, {time.time() - T0:.1f} s')
    A = sculpt(A, F); print(f'przetłoczenia {time.time() - T0:.1f} s')
    # ── wgłębienia ── wnęka tablicy i kieszeń klamki
    f = fields(A); q = A[:, 6:9]; h = .010 * step(.028, -.004, f['pocket'] + .004); P = A[:, :3] - A[:, 3:6] * h[:, None]; P[:, 2] += .021 * step(.0030, -.0040, f['plate']); moved = np.linalg.norm(P - A[:, :3], axis=1) > 1e-6; N = normals(P, F); touch = np.zeros(len(P), bool); touch[F[moved[F].any(1)]] = True; A[:, :3] = P; A[touch, 3:6] = N[touch]
    BLACK, SOFT = (.010, .0105, .011), (.016, .0165, .017)
    # ── cięcia ──
    A, g, F, _, B = clip(A, F, fields(A, 'glass')['glass']); put(part(A, g, -.0035), 1, to='glass'); put(lip(A, B, .0015, .012), 1, BLACK, .45)
    A, band, F, _, _ = clip(A, F, fields(A, 'glass')['glass'] - .021); put(part(A, band), 1, (.008, .008, .0085), .32)
    A, _, F, _, B = clip(A, F, fields(A, 'arch')['arch']); put(lip(A, B, .0045, .042, dir=lambda P: np.c_[-np.sign(P[:, 0]), np.zeros((len(P), 2))]), 0) # zawinięty rant poszerzenia
    A, tail, F, _, B = clip(A, F, fields(A, 'tail')['tail']); put(lip(A, B, .0025, .110, dir=lambda P: np.c_[-np.sign(P[:, 0]) * .12, np.zeros(len(P)), np.ones(len(P))]), 1, BLACK, .28)
    A, head, F, _, B = clip(A, F, fields(A, 'head')['head']); put(lip(A, B, .0025, .060, dir=(0, 0, -1)), 1, BLACK, .28)
    A, gr, F, _, B = clip(A, F, fields(A, 'grille')['grille']); put(lip(A, B, .0040, .045, dir=(0, 0, -1)), 1, BLACK, .42)
    A, diff, F, _, B = clip(A, F, fields(A, 'diff')['diff']); put(lip(A, B, .0050, .028), 0)
    for name, off, kind, col, ro in (('refl', -.0035, 9, (.36, .010, .008), .12), ('mark', -.0015, 9, None, .12)):
        A, m, F, _, B = clip(A, F, fields(A, name)[name]); put(lip(A, B, .0012, .008), 1, BLACK, .4); M = part(A, m, off); put(M, kind, col or np.where(M[0][:, 2:] > 0, [[.62, .20, .012]], [[.38, .012, .010]]), ro)
    A, duct, F, _, B = clip(A, F, fields(A, 'duct')['duct']); put(lip(A, B, .0050, .075, dir=lambda P: np.c_[-np.sign(P[:, 0]) * .92, np.zeros(len(P)), np.full(len(P), -.38)]), 0); put(part(A, duct, -.070), 1, (.004, .004, .0045), .9)
    A, louv, F, _, B = clip(A, F, fields(A, 'louvre')['louvre']); put(lip(A, B, .0035, .034, dir=(0, -1, 0)), 0); put(part(A, louv, -.034), 1, (.004, .004, .0045), .9)
    HALF = .0030; A, gap, F, _, B = clip(A, F, fields(A, 'gap')['gap'] - HALF); put(lip(A, B, .0013, .013), 0); put(part(A, gap, -.012), 1, (.003, .003, .003), .9); put(part(A, F), 0); print(f'cięcia {time.time() - T0:.1f} s, lakier {len(F)} trójkątów')
    # podsufitka i słupki: wewnętrzna strona blachy powyżej linii okien
    # niżej to samo robi wnętrze drzwi i podszybie, żeby z kabiny nie było widać drogi przez blachę
    c = A[F, 1].min(1) > S['side'][0][3][1] - .02; zc = A[F, 2]; c |= (A[F, 1].min(1) > .34) & (zc.max(1) < S['ws'][0][1] + .34) & (zc.min(1) > S['rw'][0][1] - .10); yb = A[band, 1].min(1); P, N, G = part(A, np.r_[F[c], band[yb > S['side'][0][3][1] - .02]], -.018); put((P, -N, G[:, ::-1]), 1, (.070, .071, .074), .95) # czarna obwódka szyb też ma spód: w Vento słupek to prawie sama obwódka i było przez niego widać drogę
    back = A[:, 9:12][:, 2] < -.25; back &= A[:, 8] < ZR + .38; frontm = (A[:, 11] > .25) & (A[:, 8] > ZF - .52); topm = A[:, 10] > .4; rz = lambda x, y: near(A, back, [0, 1], np.stack(np.broadcast_arrays(x, y), -1).reshape(-1, 2))[:, 2]; fz = lambda x, y: near(A, frontm, [0, 1], np.stack(np.broadcast_arrays(x, y), -1).reshape(-1, 2))[:, 2]; ty = lambda x, z: near(A, topm, [0, 2], np.stack(np.broadcast_arrays(x, z), -1).reshape(-1, 2))[:, 1]
    sidem = (A[:, 9] > .35) & (A[:, 6] > .4); sx = lambda z, y: near(A, sidem, [1, 2], np.stack(np.broadcast_arrays(y, z), -1).reshape(-1, 2))
    # ── wlot w błotniku ── trzy poziome kierownice
    for k in range(3): yy = _dy - .040 + .040 * k; zz = np.array([_dz - .085, _dz + .085]) + .035 * (1 - (yy - _dy + .065) / .13); q = sx(zz, np.full(2, yy)); c0 = (q[0, :3] + q[1, :3]) / 2; h = q[1, :3] - q[0, :3]; e = unit(h); R = np.stack([np.cross(UP, e), UP, e], 1); put(rbox(c0 - R[:, 0] * .024, (.020, .0022, np.linalg.norm(h) / 2), .002, R), 1, (.016, .0165, .017), .38, mirror=True)
    # ── żaluzje w masce ── pochylone listwy, pod nimi ciemno
    for zz in np.arange(LZ + .005, LZ + .205, .036) if not S['scoop'] else (): a0 = np.interp(zz, [LZ - .03, LZ + .20], [.150, .115]) + .004; a1 = np.interp(zz, [LZ, LZ + .23], [HX(LZ), HX(LZ + .23)]) - .059; y0_, y1_ = ty(np.array([a0, a1]), np.array([zz, zz])); e = unit(np.array([a1 - a0, y1_ - y0_, 0])); w = unit(np.cross(np.array([0, 0, 1.]), e)); up = unit(w * .80 + np.array([0, 0, -.60])); R = np.stack([e, up, np.cross(e, up)], 1); put(rbox(((a0 + a1) / 2, (y0_ + y1_) / 2 - .0085, zz), ((a1 - a0) / 2 / e[0], .0011, .0165), .001, R), 1, (.016, .0165, .017), .38, mirror=True)
    # ── śruby poszerzeń ── po trzynaście na nadkole, łeb w podkładce
    for W0 in (WF, WR):
        a = np.radians(np.linspace(4, 176, 13)); q = sx(W0 + np.cos(a) * (AR + .0135), .32 + np.sin(a) * (AR + .0135))
        for p in q: put(lathe([(0, .0034), (.0022, .0034), (.0031, .0026), (.0034, .0010), (.0058, .0009), (.0062, 0)], p[:3], p[3:6], 20)[:3], 2, (.36, .37, .39), .30, mirror=True)
    # ── drobiazgi ── zamek w drzwiach, taśma do holowania, kierunkowskazy w błotnikach
    p = sx(np.array([HZ - .135]), np.array([HANDLE]))[0]; put(lathe([(0, .0012), (.0072, .0012), (.0080, 0)], p[:3], p[3:6], 32)[:3], 2, (.45, .46, .48), .25, mirror=True); put(lathe([(0, .0014), (.0032, .0014)], p[:3], p[3:6], 16)[:3], 1, (.004, .004, .004), .6, mirror=True)
    zt = float(fz(.40, .245)[0]); th = np.linspace(0, np.pi, 18); loop = np.stack([.262 + .052 * np.sin(th) * 0 - .030 * np.sin(th) + .0, zt - .012 + .070 * np.sin(th) ** .8], 1); put(grid(np.stack([np.stack([np.full(18, .40 + o), .268 - .046 * (1 - np.cos(th)) / 2, loop[:, 1]], 1) for o in (-.019, .019)]), flip=True), 1, (.42, .010, .008), .75); put(grid(np.stack([np.stack([np.full(18, .40 + o), .268 - .046 * (1 - np.cos(th)) / 2, loop[:, 1] - .0015], 1) for o in (-.019, .019)]), flip=False), 1, (.30, .008, .006), .8)
    # ── lampy tylne ── styl 0: trzy okrągłe klosze, 1: wąska listwa LED, 2: trzy pionowe pola
    ring = np.linspace(0, 2 * np.pi, 24, endpoint=False); depth = .046 if LAMP == 0 else .034; P, N, G = part(A, tail, depth, dir=(0, 0, 1)); P[:, 2] += (.060 * step(.585, .625, np.abs(P[:, 0])) if LAMP == 0 else .030 * step(.62, .74, np.abs(P[:, 0]))); put((P, normals(P, G), G), 1, (.007, .007, .0075), .22); a2, inner, _, _, _ = clip(A, tail, fields(A, 'tail')['tail'] + .0028); put(part(a2, inner, -.0012), 10, to='lens'); tx0, tx1 = min(q[0] for q in S['tailL']), max(q[0] for q in S['tailL']); ty0, ty1 = min(q[1] for q in S['tailL']), max(q[1] for q in S['tailL']); tyc = (ty0 + ty1) / 2
    if LAMP == 0:
        R = .0535; cy = .7175
        for cx in (.3875, .5425, .6965):
            z0 = rz(cx + np.cos(ring) * (R + .006), cy + np.sin(ring) * (R + .006)).max() + .013; c = (cx, cy, z0); ax = (0, 0, -1)
            t = np.linspace(-.5, np.pi, 14); put(lathe([(R + .0030 - np.cos(a) * -.0036, np.sin(a) * .0036) for a in t][::-1], c, ax, 96)[:3], 2, (.50, .51, .53), .16, mirror=True); put(lathe([(R - .0012, .0015), (R - .0012, -.010)][::-1], c, ax, 96)[:3], 1, BLACK, .3, mirror=True); put(lathe([(R + .0066, .000), (R + .0066, -.090)], c, ax, 96)[:3], 1, BLACK, .3, mirror=True)
            r = np.r_[np.linspace(0, .93, 16), .965, .985, .997, 1.] * (R - .0015); w = .011 * (1 - (r / R) ** 2) - .004 * step(.93, 1., r / (R - .0015)); P, N, G, uv = lathe(np.c_[r, w], c, ax, 96); put((P, N, G), 4, (.40, .006, .004), .10, uv, mirror=True)
        for x0, x1, kind, col in ((.318, .462, 5, (.62, .62, .60)), (.472, .612, 9, (.36, .010, .008)), (.622, .755, 9, (.36, .010, .008))): z0 = max(rz(x0, .641).max(), rz(x1, .641).max(), rz((x0 + x1) / 2, .641).max()) + .010; put(rbox(((x0 + x1) / 2, .641, z0 + .012), ((x1 - x0) / 2, .0115, .012), .004), kind, col, .10, mirror=True)
    else:
        n = 34; X = np.linspace(tx0 + .012, tx1 - (.030 if LAMP == 1 else .022), n); Zt = np.array([max(rz(x, tyc + d)[0] for d in (-.028, 0, .028)) for x in X]) + .010
        if LAMP == 1: # świetlówka LED na całej długości, w niej segmenty stopu, pod spodem cofanie i kierunkowskaz
            def bar(y0, y1, i0, i1, kind, col, off=0., bulge=.006):
                q = np.linspace(-1, 1, 9); xs = X[i0:i1]; G_ = np.stack([np.stack([xs, np.full(len(xs), (y0 + y1) / 2 + t * (y1 - y0) / 2), Zt[i0:i1] + off + bulge * abs(t) ** 2.5], 1) for t in q]); M = grid(G_, flip=True); M = M if M[1][:, 2].mean() < 0 else (M[0], -M[1], M[2][:, ::-1]); put(M, kind, col, .12, np.stack([np.tile(xs, 9), np.repeat(q, len(xs))], 1), mirror=True); w = np.r_[G_[0], G_[-1][::-1]]; d = w.copy(); d[:, 2] += .02; put(grid(np.stack([w, d]), loop=True), 1, BLACK, .3, mirror=True)
            bar(tyc + .004, ty1 - .013, 0, n, 11, (.30, .006, .005)); bar(ty0 + .016, tyc - .003, 0, n // 2, 11, (.30, .006, .005)); bar(ty0 + .016, tyc - .003, n // 2 + 1, n * 3 // 4, 5, (.62, .62, .60)); bar(ty0 + .016, tyc - .003, n * 3 // 4 + 1, n, 6, (.75, .24, .012))
        else: # trzy pola w chromowanych ramkach, szkło wypukłe
            w = (tx1 - tx0 - .024) / 3
            for k in range(3): x0 = tx0 + .012 + w * k; xc = x0 + w / 2; z0 = max(rz(x0 + .012, tyc)[0], rz(x0 + w - .012, tyc)[0], rz(xc, tyc)[0]) + .012; hw, hh = w / 2 - .010, (ty1 - ty0) / 2 - .015; u, v = np.meshgrid(np.linspace(-1, 1, 25), np.linspace(-1, 1, 17), indexing='ij'); q = np.stack([xc + u * hw, tyc + v * hh, z0 - .013 * (1 - np.abs(u) ** 4) * (1 - np.abs(v) ** 4)], -1); M = grid(q); M = M if M[1][:, 2].mean() < 0 else (M[0], -M[1], M[2][:, ::-1]); put(M, 5 if k == 0 and False else 12, (.36, .008, .005), .12, np.stack([u.ravel(), v.ravel()], 1), mirror=True); fr = rounded([(xc - hw - .004, tyc - hh - .004), (xc + hw + .004, tyc - hh - .004), (xc + hw + .004, tyc + hh + .004), (xc - hw - .004, tyc + hh + .004)], .010); n2 = len(fr); pr = [(0, .001), (.0012, -.0030), (.0044, -.0036), (.0058, .0), (.0058, .024)]; ce = np.array([xc, tyc]); d = unit(fr - ce); put(grid(np.stack([np.c_[fr + d * o_, np.full(n2, z0 + h_)] for o_, h_ in pr]), loop=True, flip=False), 2, (.62, .63, .65), .14, mirror=True)
            put(rbox((.36, REFL + .0, rz(.36, REFL).max() - .004), (.05, .0125, .010), .004), 5, (.62, .62, .60), .10, mirror=True)
    # ── reflektory ── styl 0: dwa okrągłe odbłyśniki, 1: dwie soczewki i świetlówka dzienna, 2: jeden duży okrągły
    put(part(A, head, -.052, dir=(0, 0, 1)), 1, (.012, .012, .013), .3); a2, inner, _, _, _ = clip(A, head, fields(A, 'head')['head'] + .0028); put(part(a2, inner, -.0012), 10, to='lens')
    for cx, cy, R in {0: ((.475, .619, .0415), (.640, .619, .0415)), 1: ((.555, .600, .0225), (.690, .629, .0225)), 2: ((.660 * K_, .730, .0560),)}[LAMP]:
        z0 = fz(cx + np.cos(ring) * R, cy + np.sin(ring) * R).min() - .008; c = (cx, cy, z0); ax = (0, 0, 1); r = np.linspace(.009, R, 22); t = np.linspace(-.4, np.pi, 12); w = .0045 if LAMP == 2 else .003; put(lathe([(R + w - .001 + np.cos(a) * w, np.sin(a) * w) for a in t][::-1], c, ax, 96)[:3], *((14, (1, .62, .30), .2) if LAMP == 2 else (2, (.60, .61, .63), .14)), mirror=True); put(lathe([(R + .0045, 0), (R + .0045, -.05)], c, ax, 96)[:3], 1, BLACK, .3, mirror=True)
        if LAMP == 1: a = np.linspace(0, np.pi * .46, 14); put(lathe(np.c_[np.sin(a) * R, np.cos(a) * R * .55 - .012], c, ax, 64)[:3], 13, (.020, .022, .030), .05, mirror=True); continue # soczewka projektora
        put(lathe(np.c_[r, -R * 1.06 + R * 1.06 * (r / R) ** 2], c, ax, 96)[:3], 15, (.86, .87, .88), .06, mirror=True); a = np.linspace(0, np.pi * .62, 10); put(lathe(np.c_[np.sin(a) * .0085, np.cos(a) * .0085 - R * .58], c, ax, 32)[:3], 8, (1, .93, .80), .1, mirror=True)
    if LAMP == 0: z0 = fz(np.array([.700, .728]), .62).min() - .010; put(rbox((.7125, .620, z0 - .010), (.0145, .040, .010), .004), 6, (.75, .24, .012), .1, mirror=True)
    if LAMP == 1: # światło dzienne: rurka wzdłuż dolnej krawędzi lampy
        h = S['head']; pa = np.array([h[4], h[0], h[1], h[2]], float); pa = inset(h, .013); pa = pa[[4, 0, 1, 2]] if abs(pa[0][0] - h[0][0]) < .05 else pa[::-1][[4, 0, 1, 2]]; t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pa, axis=0), axis=1))]; tt = np.linspace(0, t[-1], 60); q = np.stack([np.interp(tt, t, pa[:, k]) for k in (0, 1)], 1)
        for _ in range(3): q[1:-1] = (q[:-2] + 2 * q[1:-1] + q[2:]) / 4
        z = fz(q[:, 0], q[:, 1]) - .010; C3 = np.c_[q, z]; T_ = unit(np.gradient(C3, axis=0)); S_ = unit(np.cross(T_, [0, 0, 1.])); a = np.linspace(0, 2 * np.pi, 11); put(grid(np.stack([C3 + S_ * np.cos(b) * .0042 + np.array([0, 0, 1.]) * np.sin(b) * .0042 for b in a])), 14, (.72, .74, .78), .2, mirror=True)
    # ── atrapa i wloty ── prawdziwy plaster miodu, za nim ciemna chłodnica
    put(part(A, gr, -.065, dir=(0, 0, 1)), 1, (.0035, .0035, .0038), .9); a, bar, dep = .0125, .0016, .010; dx, dy = a * 1.5, a * np.sqrt(3); hx = np.array([[np.cos(t), np.sin(t)] for t in np.arange(6) * np.pi / 3]); C = np.array([(i * dx, .235 + (j + .5 * (i % 2)) * dy) for i in range(-52, 53) for j in range(-3, 32)])
    ok = np.minimum(sdp(S['grille'], abs(C[:, 0]), C[:, 1], 0, True), np.minimum(sdp(S['intake'], abs(C[:, 0]), C[:, 1], 0, True), sdp(S['vent'], abs(C[:, 0]), C[:, 1]))) < a; C = C[ok]; z = fz(C[:, 0], C[:, 1]) - .020; o, i = hx * a, hx * (a - bar); n = len(C); P, N, G = [], [], []; k = 0
    def strip(p, q, zp, zq, nn):
        nonlocal k
        for e in range(6): j = (e + 1) % 6; quad = np.stack([np.c_[C + p[e], z + zp], np.c_[C + p[j], z + zp], np.c_[C + q[j], z + zq], np.c_[C + q[e], z + zq]], 1); P.append(quad.reshape(-1, 3)); N.append(np.tile(nn(e), (4 * n, 1))); b = np.arange(n)[:, None] * 4 + k; G.append(np.r_[b + [0, 1, 2], b + [0, 2, 3]]); k += 4 * n
    strip(o, i, 0, -.0012, lambda e: unit(np.r_[-(hx[e] + hx[(e + 1) % 6]) * .25, 1])); strip(i, i, -.0012, -dep, lambda e: np.r_[-unit(hx[e] + hx[(e + 1) % 6]), 0]); P, N, G = np.concatenate(P), np.concatenate(N), np.concatenate(G); M = np.c_[P, N, P, np.tile([0, 0, 1.], (len(P), 1))]; x, y = np.abs(P[:, 0]), P[:, 1]; d = np.minimum(sdp(S['grille'], x, y, .012, True), np.minimum(sdp(S['intake'], x, y, .030, True), sdp(S['vent'], x, y, .020))); M, G, _, _, _ = clip(M, G, d + .001); put(part(M, G), 1, (.020, .0205, .022), .38)
    # ── dyfuzor ── rampa pod zderzakiem z pionowymi płetwami
    yb = lambda z: np.interp(z, *zip(*S['yb'])); y0 = yb(ZR + .28) + .004; ramp = lambda t: np.stack([y0 + (DT - .013 - y0) * t ** 1.5, ZR + .285 - .372 * t], -1); t = np.linspace(0, 1, 40); X = np.linspace(-.598, .598, 49); r = ramp(t); put(grid(np.stack([np.stack([np.full(40, x), r[:, 0], r[:, 1]], 1) for x in X]), flip=False), 7, (.018, .0185, .020), .34, np.stack([np.repeat(X, 40), np.tile(r[:, 1], 49)], 1))
    for s in (1, -1): w = np.stack([np.stack([np.full(40, s * .597), r[:, 0] + .002, r[:, 1]], 1), np.stack([np.full(40, s * .597), np.minimum(yb(r[:, 1]) - .004, r[:, 0]), r[:, 1]], 1)]); put(grid(w, flip=s > 0), 1, SOFT, .5)
    for x in (-.50, -.30, -.10, .10, .30, .50):
        if min(abs(x - e) for e in PIPES) < .075: continue
        yz = YB(ZR); u = np.linspace(.10, 1, 14); q = ramp(u); low = [(ZR + .230, y0 - .010), (ZR - .055, yz - .074), (ZR - .108, yz - .060), (ZR - .116, yz + .030)]; poly = np.r_[np.stack([q[:, 1], q[:, 0] + .004], 1), rounded(low, .02)[::-1] if False else np.array(low[::-1])]; put(slab(poly, (x, 0, 0), (0, 0, 1), (0, 1, 0), .006, .0012), 7, (.018, .0185, .020), .34, np.zeros((len(slab(poly, (x, 0, 0), (0, 0, 1), (0, 1, 0), .006, .0012)[0]), 2)))
    # ── spojler ── profil lotniczy ze skręceniem, płytki końcowe, wsporniki ze śrubami
    TO[0] = 'gt'; dz = S['zr'] + .30; dy = float(ty(0., dz)[0]); wy, wz = dy + .275, dz + .075; m = 30; c = (1 - np.cos(np.linspace(0, np.pi, m))) / 2; th = .11 * 5 * (.2969 * np.sqrt(c) - .126 * c - .3516 * c ** 2 + .2843 * c ** 3 - .1036 * c ** 4); cam = -.055 * np.sin(np.pi * c ** .8); up = np.stack([c, cam + th], 1); dn = np.stack([c, cam - th], 1); prof = np.r_[up[::-1], dn[1:-1]]; X = np.linspace(-.762, .762, 81); P = []
    for x in X: e = step(.20, .40, abs(x)); an = np.radians(3 + 9 * e); ch = .270 + .020 * e; a, b = prof[:, 0] * ch, prof[:, 1] * ch + .018 * (1 - e); P.append(np.stack([np.full(len(prof), x), wy + b * np.cos(an) + a * np.sin(an), wz - a * np.cos(an) + b * np.sin(an)], 1))
    P = np.array(P); uv = np.stack([np.repeat(X, len(prof)), np.tile(prof[:, 0] * .28, len(X))], 1); put(grid(P, flip=True, loop=True), 7, (.018, .0185, .020), .30, uv); te = P[:, 0]; put(grid(np.stack([te + [0, -.002, .002], te + [0, .013, -.0005], te + [0, .013, -.0028], te + [0, -.004, -.0024]], 1), flip=True), 1, BLACK, .4)
    ep = rounded([(wz + .030, wy + .070), (wz + .012, wy - .085), (wz - .235, wy - .075), (wz - .315, wy + .020), (wz - .315, wy + .105), (wz - .060, wy + .095)], .022)
    for s in (1, -1):
        put(slab(ep, (s * .766, 0, 0), (0, 0, 1), (0, 1, 0), .007, .0015), 1, BLACK, .30); x = s * .44; yt = float(ty(x, dz)[0]); post = rounded([(dz + .055, yt + .004), (dz - .080, yt + .002), (dz - .110, wy - .030), (dz - .075, wy + .006), (dz + .020, wy + .000), (dz + .028, wy - .040)], .016); put(slab(post, (x, 0, 0), (0, 0, 1), (0, 1, 0), .010, .0015), 1, (.020, .0205, .022), .34); hole = lambda z, y, r: put(lathe([(0, 0), (r, 0)], (x + s * .0056, y, z), (s, 0, 0), 28)[:3], 1, (.002, .002, .002), .9)
        put(rbox((x, yt + .0035, dz - .012), (.024, .0035, .082), .003), 1, SOFT, .42)
        for z in (dz + .045, dz - .070): yy = float(ty(x + s * .015, z)[0]); put(lathe([(0, .0105), (.0045, .0105), (.0058, .0092), (.0062, .004), (.0085, .0036), (.0088, 0)], (x + s * .0155, yt + .0062, z), UP, 20, up=np.array([1., 0, 0]))[:3], 2, (.42, .43, .45), .28)
    # lotka i kaczy kuper: pełny przekrój z zaokrągloną krawędzią spływu, przyklejony do klapy
    for kind, h, wk in (('lip', .060, .88), ('duck', .078, .86)):
        w = float(np.interp(dz, *zip(*S['W']))) * wk; n = 73; u = np.linspace(-1, 1, n); f = 1 - np.abs(u) ** 6; z0, z1 = dz - .02, dz - .29; ym = lambda z: ty(u * w, np.full(n, z)); zc = np.linspace(z0, z1, 9); base = np.stack([ym(z) for z in zc]); rows = []
        for i, z in enumerate(zc): t = i / 8; rows.append(np.stack([u * w, base[i] - .0015 + (h * t ** (1.6 if kind == 'duck' else 1.2) + .004 * t) * f, np.full(n, z)], 1))
        top_, e = rows[-1], .0045; rows += [top_ + [0, -.0012, -e * .7], top_ + [0, -e, -e]]; under = base[-1] - .006; rows += [np.stack([u * w, top_[:, 1] * (1 - k) + under * k - .004, np.full(n, z1 + .022 * k ** .7 - e * (1 - k))], 1) for k in (.35, .7, 1)]; put(grid(np.array(rows), flip=(normals_up := grid(np.array(rows))[1][n * 4:n * 5, 1].mean()) < 0), 0, to=kind)
    # ── tablica ── osobna blaszka w ramce, w głębi wnęki
    TO[0] = 'shell'
    z = float(near(A, back & (np.abs(fields(A, 'plate')['plate'] + .03) < .02), [0, 1], [(0, S['plateY'])], 12)[0, 2]); put(rbox((0, S['plateY'], z - .0045), (.176, .0625, .0045), .004), 1, BLACK, .4); M = rbox((0, S['plateY'], z - .0098), (.1685, .0555, .0012), .0010); put(M, 3, (1, 1, 1), .35)
    for s in (1, -1): put(rbox((s * .075, S['plateY'] + .083, z - .004), (.020, .006, .010), .003), 1, SOFT, .4); put(rbox((s * .075, S['plateY'] + .0785, z - .006), (.014, .0020, .007), .0015), 5, (.8, .8, .78), .2)
    wheels(); save()
# ── KOŁA ── UV1.x: 0 bieżnik, 1 bok opony (UV0: kąt, wysokość), 2 tarcza (UV0: położenie w metrach), 3 stal, 4 lakier zacisku (UV0: napis), 5 ciemna guma w rowkach
WHEEL = {}
def wheels(): # felgi zostają z oryginału, po cztery wzory na koło
    pos = lambda n: source(n)[0] - [0, 0, ZO]
    for w in range(4):
        P = pos(f'wheel{w}_rubber'); R = np.abs(P[:, 1:]).max(); H = np.abs(P[:, 0]).max(); rim = pos(f'wheel{w}_rim0'); Rr = np.abs(rim[:, 1:]).max(); s = -1. if w % 2 else 1.; D = pos(f'wheel{w}_disc'); Rd = np.abs(D[:, 1:]).max(); xd = float(D[0, 0]) * s; L, K = [], []
        def add(Q, M, kind, col, uv): P, N, F = M; n = len(P); m = np.array([s, 1, 1]); uv = uv * [s, 1] if kind == 1 else uv; Q.append((P * m, N * m, uv, np.c_[np.full(n, float(kind)), np.full(n, Rd)], np.broadcast_to(np.asarray(col, float), (n, 3)), F if s > 0 else F[:, ::-1]))
        ring = lambda prof, seg: (lambda a, q: grid(np.stack([np.stack([np.full(seg + 1, x), r * np.cos(a), r * np.sin(a)], 1) for x, r in q])))(np.arange(seg + 1) / seg * 2 * np.pi, np.array(prof, float))
        def fix(M, n, m): P, N, F = M; N = N.reshape(n, m, 3).copy(); N[:, 0] = N[:, -1] = unit(N[:, 0] + N[:, -1]); return P, N.reshape(-1, 3), F
        # bieżnik: pięć żeber rozdzielonych rowkami, każde nacięte ukośnie; krawędzie klocków sfazowane
        T = H * .80; gw, gd = .0042, .0068; cuts = np.array([-1, -.60, -.21, .21, .60, 1]) * T; crown = lambda x: R - .0060 * (x / T) ** 2; pitch = 64
        for i in range(5):
            a0, a1 = cuts[i] + (gw if i else 0), cuts[i + 1] - (gw if i < 4 else 0); xs = np.r_[a0, a0 + .0012, np.linspace(a0 + .004, a1 - .004, 5), a1 - .0012, a1]; mid = i == 2; g = .10 if mid else .16; slant = (0 if mid else (1 if i > 2 else -1)) * 5.5 * (1 + .6 * (i in (0, 4))); loc = np.r_[0, .030, .5, .97 - g, 1 - g, 1 - g + .015, 1 - .015]; dep = np.r_[-.0008, 0, 0, 0, -.0008, -1, -1]; al = np.r_[(np.arange(pitch)[:, None] + loc).ravel(), pitch] / pitch * 2 * np.pi; dp = np.r_[np.tile(dep, pitch), dep[0]]; part_ = np.clip((np.abs(xs - (a0 + a1) / 2) - (a1 - a0) * (.18 if mid else -1)) / .003, 0, 1) if mid else np.ones(len(xs)); ro = []
            for j, x in enumerate(xs): e = -.0012 if j in (0, len(xs) - 1) else 0; dd = np.where(dp < -.5, -.0052 * part_[j], dp); r_ = crown(x) + dd + e; aa = al + slant * (x - (a0 + a1) / 2) + i * .021; ro.append(np.stack([np.full(len(aa), x), r_ * np.cos(aa), r_ * np.sin(aa)], 1))
            M = fix(grid(np.array(ro)), len(xs), len(al)); add(L, M, 0, (1, 1, 1), np.stack([np.tile(al / 2 / np.pi, len(xs)), np.repeat(xs, len(al))], 1))
            for x, sg in ((a0, -1), (a1, 1)): rr = np.linspace(0, 1, 2)[:, None]; aa = al + slant * (x - (a0 + a1) / 2) + i * .021; top = crown(x) - .0012 + np.where(dp < -.5, -.0052 * (part_[0]), dp); q = top * (1 - rr) + (R - gd - .004) * rr; W_ = np.stack([np.full(q.shape, x), q * np.cos(aa), q * np.sin(aa)], -1); P_, N_, F_ = grid(W_, flip=sg < 0); add(L, (P_, N_, F_), 5, (1, 1, 1), np.zeros((len(P_), 2)))
        q = ring([(-T, R - gd - .002), (T, R - gd - .002)], 256); add(L, fix(q, 2, 257), 5, (1, 1, 1), np.zeros((len(q[0]), 2)))
        for o in (1, -1): # bok: bark, pas z napisami, rant ochronny, stopka przy feldze
            pr = np.array([(T, crown(T) - .0015), (T + .010, crown(T) - .0062), (H * .965, R - .021), (H, R - .040), (H * 1.012, R - .058), (H * .995, Rr + .020), (H * .985, Rr + .0125), (H * 1.012, Rr + .0095), (H * 1.008, Rr + .0050), (H * .955, Rr + .0010), (H * .90, Rr - .0045)]); t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pr, axis=0), axis=1))]; tt = np.linspace(0, t[-1], 60); c2 = np.stack([np.interp(tt, t, pr[:, k]) for k in (0, 1)], 1)
            for _ in range(2): c2[1:-1] = (c2[:-2] + 2 * c2[1:-1] + c2[2:]) / 4
            sg = 288; a = np.arange(sg + 1) / sg * 2 * np.pi; G = np.stack([np.stack([np.full(sg + 1, x * o), r_ * np.cos(a), r_ * np.sin(a)], 1) for x, r_ in c2]); M = fix(grid(G, flip=o < 0), 60, sg + 1); v = 1 - np.clip((c2[:, 1] - Rr) / (R - .012 - Rr), 0, 1); add(L, M, 1, (1, 1, 1), np.stack([np.tile(a / 2 / np.pi * -o, 60), np.repeat(v, sg + 1)], 1))
        # tarcza: dwie powierzchnie cierne z łopatkami między nimi, dzwon i śruby
        ax = (1., 0, 0); up = np.array([0, 1., 0]); xo = xd + .004; Ri = Rd * .56
        def disc(prof, kind, col, uvk=None): P_, N_, F_, uv = lathe(prof, (0, 0, 0), ax, 128, up=up); add(L, (P_, N_, F_), kind, col, P_[:, 1:] if kind == 2 else uv)
        disc([(Ri, xo), (Rd - .0012, xo), (Rd, xo - .0012), (Rd, xo - .0075)], 2, (1, 1, 1)); disc([(Rd, xo - .0205), (Rd, xo - .0275), (Rd - .0012, xo - .0287), (Ri, xo - .0287)], 2, (1, 1, 1)); disc([(Ri + .004, xo - .014), (Rd - .010, xo - .014)], 3, (.05, .048, .046)); disc([(0, xo + .020), (Ri * .80, xo + .020), (Ri * .86, xo + .0165), (Ri * .88, xo + .002), (Ri + .006, xo + .0012), (Ri + .006, xo - .002)], 3, (.10, .10, .105))
        for a in np.arange(48) / 48 * 2 * np.pi: d = np.array([0, np.cos(a), np.sin(a)]); tn = np.array([0, -np.sin(a), np.cos(a)]); add(L, rbox(d * (Rd + Ri) / 2 + [xo - .014, 0, 0], (.0065, (Rd - Ri) / 2 - .003, .0016), .0012, np.stack([[1., 0, 0], d, tn], 1), k=1), 3, (.16, .155, .15), np.zeros((len(rbox((0, 0, 0), (1, 1, 1), .1, k=1)[0]), 2)))
        for a in np.arange(10) / 10 * 2 * np.pi: P_, N_, F_, uv = lathe([(0, .0048), (.0042, .0048), (.0050, .0040), (.0052, 0)], (xo + .0012, np.cos(a) * (Ri - .004), np.sin(a) * (Ri - .004)), ax, 14, up=up); add(L, (P_, N_, F_), 3, (.42, .40, .36), uv)
        # zacisk: dwie połówki z zaokrąglonymi krawędziami, mostki, śruby, klocki i przewód
        C = pos(f'wheel{w}_caliper'); mid = C.mean(0); th0 = np.arctan2(mid[2], mid[1]); er, et = np.array([0, np.cos(th0), np.sin(th0)]), np.array([0, -np.sin(th0), np.cos(th0)]); ex = np.array([1., 0, 0]); span = .92; na, nb = 34, 30
        def shell(x0, x1, r0, r1, sp, kind, col, bev=.35, uvs=False):
            G = []
            for i in range(na + 1):
                t = i / na * 2 - 1; a = t * sp / 2; k = max(0, 1 - abs(t) ** 9) ** .5; row = []
                for j in range(nb + 1): b = j / nb * 2 * np.pi; c_, s_ = np.cos(b), np.sin(b); X = (x0 + x1) / 2 + np.sign(c_) * abs(c_) ** bev * (x1 - x0) / 2 * k; rr = (r0 + r1) / 2 + np.sign(s_) * abs(s_) ** bev * (r1 - r0) / 2 * k; row.append(ex * X + (er * np.cos(a) + et * np.sin(a)) * rr)
                G.append(row)
            G = np.array(G); P_, N_, F_ = grid(G); c0 = G.mean((0, 1)); flip = ((P_ - c0) * N_).sum() < 0; N_ = -N_ if flip else N_; F_ = F_[:, ::-1] if flip else F_; q = P_ - c0; add(K, (P_, N_, F_), kind, col, np.stack([.5 - (q @ et) / (sp * (r0 + r1) / 2) * 1.02, .5 + (q @ er) / (r1 - r0) * .82], 1))
        rc0, rc1 = Rd * .60, Rd * 1.045; shell(xo + .006, xo + .036, rc0, rc1, span, 4, (1, 1, 1)); shell(xo - .066, xo - .034, rc0, rc1, span, 4, (1, 1, 1)); shell(xo + .0008, xo + .0070, rc0 + .010, Rd - .003, span * .72, 3, (.045, .043, .042)); shell(xo - .0350, xo - .0290, rc0 + .010, Rd - .003, span * .72, 3, (.045, .043, .042))
        for t in (-.80, -.27, .27, .80): a = t * span / 2; d = er * np.cos(a) + et * np.sin(a); tn = np.cross(ex, d); add(K, rbox(d * (Rd + .0075) + ex * (xo - .015), (.026, .0055, .0095), .003, np.stack([ex, d, tn], 1)), 4, (1, 1, 1), np.full((len(rbox((0, 0, 0), (1, 1, 1), .1)[0]), 2), -1.))
        for t in (-.86, -.86, .86, .86): a = t * span / 2 * .98; d = er * np.cos(a) + et * np.sin(a); P_, N_, F_, uv = lathe([(0, .0040), (.0034, .0040), (.0060, .0066), (.0068, .0058), (.0072, 0)], d * (rc0 + rc1) / 2 + ex * (xo + .0345), ax, 18, up=up); add(K, (P_, N_, F_), 3, (.34, .33, .31), uv)
        WHEEL[f'wheel{w}_rubber'] = (L, 'spin', w); WHEEL[f'wheel{w}_caliper'] = (K, 'hub', w)
def save():
    blob, at, L = [], 0, []; C = np.array([[0, 0, 1.], [-1, 0, 0], [0, 1, 0]])
    def push(a): nonlocal at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
    def emit(name, Q, mat, part_, off_=ZO, **kw):
        if not Q: return
        off = np.cumsum([0] + [len(q[0]) for q in Q]); P, N, U, K, c = [np.concatenate([q[j] for q in Q]) for j in range(5)]; F = np.concatenate([q[5] + o for q, o in zip(Q, off)]); e = np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1); F = F[e > 1e-11]; a = np.clip(np.ceil(np.sqrt(np.clip(c.max(1), 1e-4, 16) / 16) * 255), 1, 255); q = (a / 255) ** 2 * 16; col = np.c_[np.round(np.sqrt(np.clip(c, 0, None) / q[:, None]) * 255), a].clip(0, 255).astype(np.uint8); f = lambda x: x.astype(np.float32)
        P = P - [0, 0, off_]; L.append({'name': name, 'mat': mat, 'part': part_, **kw, 'v': len(P), 'i': F.size, 'pos': push(f(P @ C.T * 100)), 'nor': push(f(unit(N) @ C.T)), 'uv': [push(f(U)), push(f(K))], 'col': push(col), 'idx': push(F.astype(np.uint32))}); print(f"{name:14} {len(P):7} wierzchołków {len(F):7} trójkątów")
    for name, Q in OUT.items(): emit(('wing_' if name in ('gt', 'lip', 'duck') else 'body_') + name, Q, 'shell' if name in ('gt', 'lip', 'duck') else name, 'body', **({'wing': name, 'lose': 'wing'} if name in ('gt', 'lip', 'duck') else {}))
    for name, (Q, part_, w) in WHEEL.items(): emit(name, Q, 'wheel', part_, 0, wheel=w)
    drop = {'body_paint', 'body_glass'} | {m['name'] for m in HEAD['meshes'] if 'wing' in m} | set(WHEEL) | {f'wheel{w}_disc' for w in range(4)}; size = {'pos': 12, 'nor': 12, 'col': 4}
    for m in HEAD['meshes']:
        if m['name'] in drop: continue
        m = dict(m)
        if m['mat'] == 'solid': # lusterka, klamki i wnętrza nadkoli dostają ten sam lakier co blacha, z obu stron
            P, N, F = source(m['name']); emit(m['name'], [(P, N, np.zeros((len(P), 2)), np.c_[np.zeros(len(P)), P[:, 1]], np.ones((len(P), 3)), F), (P, -N, np.zeros((len(P), 2)), np.c_[np.zeros(len(P)), P[:, 1]], np.ones((len(P), 3)), F[:, ::-1])], 'shell', 'body', **{k: m[k] for k in ('lose',) if k in m}); continue
        [m.__setitem__(k, push(np.frombuffer(RAW, np.uint8, m['v'] * s, BASE + m[k]))) for k, s in size.items()]; m['uv'] = [push(np.frombuffer(RAW, np.uint8, m['v'] * 8, BASE + o)) for o in m['uv']]; m['idx'] = push(np.frombuffer(RAW, np.uint8, m['i'] * 4, BASE + m['idx'])); L.append(m)
    j = json.dumps({'meshes': L, 'car': CAR}).encode(); j += b' ' * (-(8 + len(j)) % 16); open(ROOT + f'/Intermediate/Export/auto_{ID}.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob))
    d = {'id': ID, 'name': CAR['name'], 'hubs': CAR['hubs'], 'wheelR': CAR['wheelR'], 'zf': ZF, 'zr': ZR, 'zo': CAR['zo'], 'wing': CAR['wing'], 'rim': CAR['rim'], 'exhaust': CAR['exhaust'], 'eye': CAR['eye'], 'crack': [float(np.interp(S['ws'][0][1] - .22, *zip(*S['top']))), S['ws'][0][1] - .22], 'hood': CAR['hood'], 'shader': {'CarA': [CAR['zo'] / 100, WF, WR, S['plateY']], 'CarB': [SEAMR - .052, ZF, ZR, S['stripe']], 'CarC': [S['yb'][2][1] + .055, AR, 0, 0]}, 'parts': [{k: m[k] for k in ('name', 'mat', 'part', 'wheel', 'rim', 'wing', 'lose') if k in m} for m in L]}; json.dump(d, open(ROOT + f'/Content/Drift/auto_{ID}.json', 'w', encoding='utf8')); print(f'{at / 1e6:.1f} MB, {time.time() - T0:.1f} s')
if __name__ == '__main__': main()
