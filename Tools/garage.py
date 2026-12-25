# Garaż z menu: układ i wymiary z src/game/garage.js, ale z prawdziwą geometrią zamiast pudełek (żebrowana brama, szuflady, dwuteowniki, oprawy świetlówek, rury, litery szyldu).
# "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/garage.py -- <folder gry>
import bpy, json, math, os, struct, sys, numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); GAME = sys.argv[sys.argv.index('--') + 1]; R = np.random.default_rng(7)
C = np.array([[0, 0, 1.], [-1, 0, 0], [0, 1, 0]]); unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
WALL, FLOOR, DOOR, PAINT, STEEL, WOOD, RUBBER, PLASTER = range(8)
class Mesh:
    """Wierzchołki z normalną, uv w metrach, rodzajem powierzchni i krawędzią (1 = starty kant)."""
    def __init__(s): s.P, s.N, s.U, s.K, s.C, s.F, s.n = [], [], [], [], [], [], 0
    def add(s, P, N, U, F, kind=0, col=(1, 1, 1), edge=0.):
        n = len(P); s.P.append(P); s.N.append(N); s.U.append(U); s.K.append(np.c_[np.full(n, float(kind)), np.broadcast_to(edge, n)]); s.C.append(np.broadcast_to(np.asarray(col, float), (n, 3))); s.F.append(np.asarray(F) + s.n); s.n += n; return s
    def quad(s, a, b, c, d, uv, kind, col=(1, 1, 1)):
        P = np.array([a, b, c, d], float); n = unit(np.cross(P[1] - P[0], P[3] - P[0])); return s.add(P, np.tile(n, (4, 1)), np.array(uv, float), [[0, 1, 2], [0, 2, 3]], kind, col)
    def box(s, c, h, kind, col=(1, 1, 1), b=.006, rot=None):
        """Pudełko ze ściętą krawędzią: 6 ścian, 12 kantów i 8 narożników; kant ma osobny znacznik, żeby farba była na nim zdarta."""
        c, h = np.asarray(c, float), np.asarray(h, float); b = min(b, h.min() * .45); M = np.eye(3) if rot is None else rot; I = h - b
        def put(P, N, F, e, ax): P = np.array(P); N = np.array(N); u = [[2, 1], [0, 2], [0, 1]][ax]; s.add(c + P @ M.T, N @ M.T, P[:, u] + c[u], F, kind, col, e)
        for ax in range(3):
            j, k = (ax + 1) % 3, (ax + 2) % 3
            for sg in (-1, 1):
                P = []
                for q, w in ((-1, -1), (1, -1), (1, 1), (-1, 1)): v = np.zeros(3); v[ax] = sg * h[ax]; v[j] = q * I[j]; v[k] = w * I[k]; P.append(v)
                n = np.zeros(3); n[ax] = sg; put(P, [n] * 4, [[0, 1, 2], [0, 2, 3]] if sg > 0 else [[0, 2, 1], [0, 3, 2]], 0., ax)
            for sj in (-1, 1): # kant równoległy do osi ax
                for sk in (-1, 1):
                    nj, nk = np.zeros(3), np.zeros(3); nj[j] = sj; nk[k] = sk; P, N = [], []
                    for w in (-1, 1): v = np.zeros(3); v[ax] = w * I[ax]; v[j] = sj * I[j]; v[k] = sk * I[k]; P += [v + nj * b, v + nk * b]; N += [nj, nk]
                    F = np.array([[0, 2, 3], [0, 3, 1]]); p = np.array(P); F = F if np.dot(np.cross(p[2] - p[0], p[3] - p[0]), nj + nk) > 0 else F[:, ::-1]; put(P, N, F, 1., k)
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1): g = np.array([sx, sy, sz], float); E = np.diag(g); P = g * I + E * b; F = [[0, 1, 2]] if sx * sy * sz > 0 else [[0, 2, 1]]; put(P, E, F, 1., 1)
        return s
    def lathe(s, prof, c, axis, kind, col=(1, 1, 1), seg=32, edge=0.):
        """Bryła obrotowa: prof to (promień, wysokość); normalne z profilu, ostre tam, gdzie punkt się powtarza."""
        a = unit(np.asarray(axis, float)); e = unit(np.cross(a, [0, 0, 1.] if abs(a[2]) < .9 else [1., 0, 0])); f = np.cross(a, e); pr = np.asarray(prof, float); t = np.linspace(0, 2 * np.pi, seg + 1); d = np.cos(t)[:, None] * e + np.sin(t)[:, None] * f; m = len(pr); T = np.zeros_like(pr)
        for i in range(m):
            A = pr[i] - pr[i - 1] if i and np.abs(pr[i] - pr[i - 1]).sum() > 1e-7 else None; B = pr[i + 1] - pr[i] if i < m - 1 and np.abs(pr[i + 1] - pr[i]).sum() > 1e-7 else None; T[i] = sum(q / np.linalg.norm(q) for q in (A, B) if q is not None)
        T = unit(T); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pr, axis=0), axis=1))]; P = np.asarray(c, float) + pr[None, :, :1] * d[:, None] + pr[None, :, 1:] * a; N = T[None, :, 1:] * d[:, None] - T[None, :, :1] * a; U = np.stack(np.broadcast_arrays(t[:, None] * max(pr[:, 0].max(), .01), L[None]), -1); F = []
        for i in range(seg):
            for j in range(m - 1): q = i * m + j; F += [[q, q + m, q + m + 1], [q, q + m + 1, q + 1]]
        F = np.array(F); P, N, U = P.reshape(-1, 3), unit(N.reshape(-1, 3)), U.reshape(-1, 2); g = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); ok = np.linalg.norm(g, axis=1) > 1e-12; F, g = F[ok], g[ok]; F = F if np.sum(g * N[F[:, 0]]) > 0 else F[:, ::-1]; return s.add(P, N, U, F, kind, col, edge)
    def tube(s, pts, r, kind, col=(1, 1, 1), seg=14):
        """Rura po łamanej; kolana dostają łuk."""
        q = [np.asarray(p, float) for p in pts]; L = [q[0]]
        for i in range(1, len(q) - 1):
            a, b = unit(q[i - 1] - q[i]), unit(q[i + 1] - q[i]); k = r * 3.2; L += [(q[i] + a * k) * (1 - t) ** 2 + q[i] * 2 * t * (1 - t) + (q[i] + b * k) * t * t for t in np.linspace(0, 1, 7)]
        L = np.array(L + [q[-1]]); T = unit(np.gradient(L, axis=0)); e = unit(np.cross(T[0], [0, 1., 0] if abs(T[0][1]) < .9 else [1., 0, 0])); th = np.linspace(0, 2 * np.pi, seg + 1); P, N, U = [], [], []; at = 0
        for i, p in enumerate(L): e = unit(e - T[i] * np.dot(e, T[i])); f = np.cross(T[i], e); n = np.cos(th)[:, None] * e + np.sin(th)[:, None] * f; at += np.linalg.norm(p - L[i - 1]) if i else 0; P.append(p + n * r); N.append(n); U.append(np.c_[np.full(seg + 1, at), th * r])
        m = seg + 1; F = np.array([w for i in range(len(L) - 1) for j in range(seg) for q0 in [i * m + j] for w in ([q0, q0 + m, q0 + m + 1], [q0, q0 + m + 1, q0 + 1])]); P, N = np.concatenate(P), np.concatenate(N); g = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); F = F if np.sum(g * N[F[:, 0]]) > 0 else F[:, ::-1]; return s.add(P, N, np.concatenate(U), F, kind, col)
    def strip(s, prof, x0, x1, kind, col=(1, 1, 1), to=None):
        """Profil (z, y) wyciągnięty wzdłuż x, na przykład żebra bramy; to: funkcja przestawiająca punkty i normalne."""
        pr = np.asarray(prof, float); a, b = pr[:-1], pr[1:]; t = unit(b - a); n2 = np.c_[t[:, 1], -t[:, 0]]; L = np.r_[0, np.cumsum(np.linalg.norm(b - a, axis=1))]; P, N, U, F = [], [], [], []
        for i in range(len(a)):
            k = len(P); n = [0, n2[i][1], n2[i][0]]
            for x, (z, y), l in ((x0, a[i], L[i]), (x1, a[i], L[i]), (x1, b[i], L[i + 1]), (x0, b[i], L[i + 1])): P.append([x, y, z]); N.append(n); U.append([x, l])
            F += [[k, k + 1, k + 2], [k, k + 2, k + 3]]
        P, N, F = np.array(P, float), np.array(N, float), np.array(F); P, N = (P, N) if to is None else to(P, N); g = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); f = np.einsum('ij,ij->i', g, N[F[:, 0]]) < 0; F[f] = F[f][:, ::-1]; return s.add(P, N, np.array(U, float), F, kind, col)
    def out(s): return [np.concatenate(x) for x in (s.P, s.N, s.U, s.K, s.C, s.F)]
def ry(a): c, q = math.cos(a), math.sin(a); return np.array([[c, 0, q], [0, 1, 0], [-q, 0, c]])
GREY, STEELC, RED, YEL, BLK = (.32, .33, .35), (.60, .60, .62), (.42, .045, .02), (.60, .36, .03), (.03, .03, .032); OUT = []
def put(name, mat, m): OUT.append((name, mat, m.out() if isinstance(m, Mesh) else m))
# ── ściany, strop i posadzka ── z przodu, za kamerą, dochodzi czwarta ściana: widać ją w odbiciach na masce
X0, X1, Z0, Z1, H = -9, 11, -7.5, 11.5, 6; room = Mesh(); room.quad([-11, 0, Z0], [11, 0, Z0], [11, H, Z0], [-11, H, Z0], [[0, 0], [22, 0], [22, 6], [0, 6]], WALL); room.quad([X0, 0, Z1], [X0, 0, Z0], [X0, H, Z0], [X0, H, Z1], [[0, 0], [19, 0], [19, 6], [0, 6]], WALL); room.quad([X1, 0, Z0], [X1, 0, Z1], [X1, H, Z1], [X1, H, Z0], [[0, 0], [19, 0], [19, 6], [0, 6]], WALL); room.quad([X1, 0, Z1], [X0, 0, Z1], [X0, H, Z1], [X1, H, Z1], [[0, 0], [20, 0], [20, 6], [0, 6]], WALL); room.quad([X0, H, Z0], [X1, H, Z0], [X1, H, Z1], [X0, H, Z1], [[0, 0], [20, 0], [20, 19], [0, 19]], PLASTER, (.36, .36, .37))
put('room', 'gar', room); put('floor', 'gar', Mesh().quad([X0, 0, Z1], [X1, 0, Z1], [X1, 0, Z0], [X0, 0, Z0], [[X0, Z1], [X1, Z1], [X1, Z0], [X0, Z0]], FLOOR))
# ── stal: dwuteowniki stropu i słupy ──
def ibeam(m, a, b, w, h, up, col): # przekrój dwuteowy między dwoma punktami
    a, b, up = np.array(a, float), np.array(b, float), np.array(up, float); d = unit(b - a); sd = np.cross(up, d); L = np.linalg.norm(b - a); M = np.stack([sd, up, d], 1); c = (a + b) / 2; m.box(c + up * (h - .012), [w, .012, L / 2], PAINT, col, .003, M); m.box(c - up * (h - .012), [w, .012, L / 2], PAINT, col, .003, M); m.box(c, [.008, h - .02, L / 2], PAINT, col, .002, M)
fr = Mesh(); DK = (.075, .078, .084)
for i in range(7): z = -6.6 + i * 2.8; ibeam(fr, [X0, 5.72, z], [X1, 5.72, z], .10, .17, [0, 1, 0], DK)
for x in (-6.6, 6.6):
    ibeam(fr, [x, 0, -7.2], [x, 5.55, -7.2], .13, .17, [0, 0, 1], (.27, .275, .29)); fr.box([x, .012, -7.2], [.22, .012, .24], PAINT, (.27, .275, .29), .003)
    for q in (-1, 1):
        for w in (-1, 1): fr.lathe([(0, .030), (.017, .030), (.017, .030), (.017, .012), (.017, .012), (.026, .012), (.026, .012), (.026, 0)], [x + q * .17, .024, -7.2 + w * .19], [0, 1, 0], STEEL, (.35, .34, .33), 6)
put('frame', 'gar', fr)
# ── brama segmentowa: żebra, prowadnice, skrzynia zwoju, listwa dolna z uszczelką ──
dr = Mesh(); prof, y = [], .10
while y < 3.90: prof += [(0, y), (0, y + .058), (.016, y + .066), (.016, y + .094), (0, y + .102)]; y += .102
dr.strip([(-7.40 + z, q) for z, q in prof], -3.24, 3.24, DOOR, (1, 1, 1)); dr.box([0, .062, -7.385], [3.23, .040, .028], STEEL, (.30, .30, .31), .004); dr.box([0, .011, -7.385], [3.22, .012, .018], RUBBER, BLK, .004)
for x in (-3.4, 3.4):
    dr.box([x, 2, -7.38], [.16, 2.05, .13], PAINT, YEL, .008); dr.box([x * .952, 2, -7.36], [.028, 2.0, .05], STEEL, (.33, .33, .34), .003)
    for yy in np.arange(.4, 3.9, .7): dr.lathe([(0, .016), (.018, .016), (.018, .016), (.018, 0)], [x, yy, -7.25], [0, 0, 1], STEEL, (.40, .39, .38), 6)
dr.box([0, 4.14, -7.28], [3.62, .20, .22], PAINT, (.105, .108, .118), .01); [dr.box([x, .82, -7.355], [.10, .016, .012], STEEL, STEELC, .004) for x in (-1.6, 1.6)]; put('door', 'gar', dr)
# ── świetlówki: oprawa z odbłyśnikiem, dwie rury, linki i przewód ──
lm, gl = Mesh(), Mesh()
for i in range(-2, 3):
    x = i * 2.6; pr = [(-.115, 5.415), (-.135, 5.405), (-.105, 5.52), (-.05, 5.56), (.05, 5.56), (.105, 5.52), (.135, 5.405), (.115, 5.415), (.09, 5.50), (.045, 5.535), (-.045, 5.535), (-.09, 5.50), (-.115, 5.415)]; lm.strip(pr, -4.05, 3.25, PAINT, (.74, .74, .73), lambda P, N, x=x: (np.c_[x + P[:, 2], P[:, 1], P[:, 0]], np.c_[N[:, 2], N[:, 1], N[:, 0]]))
    for z in (-4.05, 3.25): lm.box([x, 5.48, z], [.137, .082, .010], PAINT, (.62, .62, .61), .003)
    for z in (-3.2, 2.4): lm.tube([[x, 5.55, z], [x, 6, z]], .0045, STEEL, STEELC, 6)
    lm.tube([[x + .03, 5.56, -3.6], [x + .03, 5.80, -3.6], [x + .03, 5.80, -3.8], [x + .03, 6, -3.8]], .010, RUBBER, (.05, .05, .05), 8)
    for q in (-.05, .05): gl.tube([[x + q, 5.452, -4.0], [x + q, 5.452, 3.2]], .019, 0, (7, 6.6, 6), 10)
put('lamps', 'gar', lm); put('tubes', 'gar_glow', gl)
# ── szafki narzędziowe: korpus, szuflady ze szczelinami, uchwyty, kółka, blat ──
cb = Mesh()
for c in range(2):
    x, z = 5.0 + c * 1.5, -6.8; cb.box([x, .57, z - .012], [.68, .46, .348], PAINT, RED, .012); cb.box([x, 1.045, z], [.70, .020, .372], RUBBER, (.035, .035, .037), .008); hs = [.078, .078, .078, .098, .118]; y = .985
    for k, h in enumerate(hs): cb.box([x, y - h, z + .345], [.645, h - .005, .012], PAINT, RED, .005); cb.box([x, y - .020, z + .368], [.60, .009, .016], STEEL, STEELC, .006); cb.box([x + .56, y - h - .012, z + .3585], [.045, .012, .0012], PAINT, (.60, .60, .58), .0005); y -= 2 * h
    for q in (-1, 1):
        for w in (-1, 1): cb.lathe([(.012, -.018), (.052, -.018), (.056, -.012), (.056, .012), (.052, .018), (.012, .018)], [x + q * .56, .056, z + w * .27], [1, 0, 0], RUBBER, BLK, 24); cb.box([x + q * .56, .104, z + w * .27], [.03, .010, .035], STEEL, (.35, .35, .36), .003)
put('cabinets', 'gar', cb)
# ── stół roboczy: deski, stalowe nogi, półka, puszki, imadło ──
sh = Mesh()
for i in range(4): sh.box([-8.55 - .2625 + i * .175, 1.0, .5 + R.uniform(-.01, .01)], [.0865, .026, 2.2], WOOD, tuple(np.array([.30, .20, .12]) * R.uniform(.86, 1.14)), .005)
for z in (-1.55, .5, 2.55):
    for x in (-8.83, -8.27): sh.box([x, .487, z], [.022, .487, .022], PAINT, (.10, .10, .11), .004)
    sh.box([-8.55, .30, z], [.30, .018, .018], PAINT, (.10, .10, .11), .003)
sh.box([-8.55, .33, .5], [.29, .012, 2.08], STEEL, (.28, .28, .29), .003)
def can(m, x, y, z, r, h, col): m.lathe([(0, 0), (r * .97, 0), (r * .97, 0), (r, .006), (r, .006), (r, h - .007), (r, h - .007), (r * 1.02, h - .004), (r * .99, h), (r * .92, h), (r * .92, h), (r * .90, h - .009), (0, h - .009)], [x, y, z], [0, 1, 0], PAINT, col, 36, 0)
COL = [(.5, .12, .03), (.1, .2, .4), (.5, .5, .5)]
for i in range(7): can(sh, -8.6 + R.uniform(-.05, .05), 1.026, -1.3 + i * .55 if i not in (1, 2) else 2.02 + i * .19, .066 + .02 * (i % 2), .20 + (i % 3) * .07, COL[i % 3])
for i in range(5): can(sh, -8.6 + R.uniform(-.08, .08), .342, -1.0 + i * .74, .11, .23 + .04 * (i % 2), [(.55, .30, .03), (.08, .09, .10), (.34, .035, .02)][i % 3])
sh.box([-8.40, 1.05, 1.62], [.09, .024, .075], PAINT, (.045, .10, .16), .008); sh.box([-8.40, 1.105, 1.62], [.050, .035, .050], PAINT, (.045, .10, .16), .010); sh.box([-8.47, 1.165, 1.62], [.022, .040, .075], PAINT, (.045, .10, .16), .008); sh.box([-8.35, 1.165, 1.62], [.030, .040, .075], PAINT, (.045, .10, .16), .008); sh.tube([[-8.33, 1.150, 1.62], [-8.20, 1.150, 1.62]], .012, STEEL, STEELC, 12); sh.tube([[-8.205, 1.05, 1.62], [-8.205, 1.25, 1.62]], .006, STEEL, STEELC, 10); put('bench', 'gar', sh)
# ── ściana: rury, puszki, rozdzielnia, gaśnica, wąż ──
wl = Mesh(); Zc = (.45, .455, .46)
for x, y in ((-8.93, 2.62), (-8.93, 2.71)): wl.tube([[x, y, 11], [x, y, -7.36], [-3.78, y, -7.42]], .016, STEEL, Zc, 12)
wl.tube([[-4.30, 2.55, -7.43], [-4.30, 1.72, -7.43]], .016, STEEL, Zc, 12); wl.box([-4.30, 1.42, -7.40], [.20, .29, .085], PAINT, (.36, .37, .37), .008); wl.box([-4.30, 1.42, -7.312], [.180, .268, .005], PAINT, (.40, .41, .41), .003); wl.box([-4.155, 1.42, -7.302], [.012, .035, .010], RUBBER, BLK, .003); wl.box([-4.30, 1.55, -7.3065], [.05, .044, .0012], PAINT, (.72, .50, .02), .0005)
for z in np.arange(-6.8, 11, 1.4): wl.box([-8.955, 2.665, z], [.012, .085, .014], STEEL, Zc, .003)
wl.tube([[3.95, 4.7, -7.40], [3.95, 1.45, -7.40]], .024, PAINT, (.36, .035, .02), 14); wl.lathe([(0, 0), (.066, 0), (.070, .010), (.070, .34), (.066, .372), (.050, .398), (.026, .414), (.022, .440), (.022, .455), (0, .455)], [3.95, .92, -7.30], [0, 1, 0], PAINT, (.46, .024, .012), 40); wl.box([3.95, 1.405, -7.28], [.012, .022, .055], STEEL, (.3, .3, .3), .004); wl.tube([[3.95, 1.375, -7.27], [4.03, 1.375, -7.25], [4.04, 1.06, -7.23]], .009, RUBBER, BLK, 10); wl.box([3.95, 1.10, -7.235], [.040, .062, .0012], PAINT, (.74, .72, .66), .0005)
for k in range(5): a = np.linspace(0, 2 * np.pi, 40); wl.tube([[8.35 + (.235 + .02 * (k % 2)) * math.cos(t), 1.75 + (.235 + .02 * (k % 2)) * math.sin(t), -7.42 + k * .023] for t in a], .0115, RUBBER, (.55, .20, .02), 8)
wl.lathe([(.15, -.07), (.30, -.07), (.30, -.07), (.30, -.063), (.15, -.063), (.15, -.063), (.15, .063), (.15, .063), (.30, .063), (.30, .07), (.30, .07), (.02, .07)], [8.35, 1.75, -7.37], [0, 0, 1], PAINT, (.10, .11, .12), 40); wl.box([7.9, 2.52, -7.40], [.12, .17, .07], PAINT, (.40, .41, .41), .008); wl.tube([[7.9, 2.69, -7.43], [7.9, 6, -7.43]], .016, STEEL, Zc, 12); put('wall', 'gar', wl)
# ── modele z oryginału: opony, skrzynki, beczki ──
b = open(os.path.join(GAME, 'public/assets/models.bin'), 'rb').read(); nj = struct.unpack('<I', b[:4])[0]; J = json.loads(b[4:4 + nj]); al = lambda x: (x + 3) & ~3
def model(k):
    m = J[k]; o = 4 + nj + m['o']; v = m['v']; q = np.frombuffer(b, np.uint16, v * 3, o).reshape(-1, 3); o += al(v * 6); uv = np.frombuffer(b, np.float32, v * 2, o).reshape(-1, 2); o += v * 8; n = np.frombuffer(b, np.int8, v * 4, o).reshape(-1, 4)[:, :3]; o += v * 4; f = np.frombuffer(b, np.uint32 if m.get('big') else np.uint16, m['i'], o).reshape(-1, 3); return np.array(m['min']) + q / 65535 * m['size'], unit(n / 127.), np.c_[uv[:, 0], 1 - uv[:, 1]], f.astype(int)
def place(k, at): # (x, y, z, obrót, skala, na płasko)
    P, N, U, F = model(k); m = Mesh()
    for x, y, z, a, s, flat in at: M = ry(a) @ (np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0.]]) if flat else np.eye(3)); m.add(P * s @ M.T + [x, y, z], N @ M.T, U, F)
    return m
put('tyres', 'gar_tyre', place('tyre', [(x + (i % 2) * .05, .09 + i * .167, z, i * 1.7 + x, 1, True) for x, z, n in ((-7.7, -5.8, 4), (-6.75, -6.3, 3), (7.8, -5.9, 5)) for i in range(n)])); put('chests', 'gar_chest', place('chest', [(-8.5, 1.026, -.4, 1.45, 1, False), (5.6, 1.066, -6.8, .12, 1.15, False)])); put('barrels', 'gar_barrel', place('barrel', [(-5.3, 0, -6.7, .4, 1, False), (-4.62, 0, -6.85, 2.2, 1, False), (9.2, 0, -5.2, 1.1, 1, False)]))
# ── szyld: litery z kroju gry, świecące czoło i ciemne boki ──
font = bpy.data.fonts.load(os.path.join(ROOT, 'Content/Drift/Fonts/saira-condensed-800.ttf')); face, side = Mesh(), Mesh()
for text, x, col in (('DRIFT', 60, (2.4, 2.4, 2.4)), ('//', 440, (2.4, .245, .030)), ('APEX', 580, (2.4, 2.4, 2.4))):
    cu = bpy.data.curves.new(text, 'FONT'); cu.body = text; cu.font = font; cu.size = .672 * 1.574; cu.shear = .25; cu.extrude = .035; cu.bevel_depth = .003; cu.bevel_resolution = 1; cu.resolution_u = 8; ob = bpy.data.objects.new(text, cu); bpy.context.collection.objects.link(ob); me = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); me.calc_loop_triangles(); V = np.array([v.co[:] for v in me.vertices]); F = np.array([t.vertices[:] for t in me.loop_triangles]); n = np.array([t.normal[:] for t in me.loop_triangles]); P = V[F].reshape(-1, 3); cap = V[:, 1].max(); P = np.c_[P[:, 0] - 2.7 + x / 189.63, P[:, 1] - cap / 2 + 4.74, P[:, 2] - 7.33]; N = np.repeat(n, 3, 0); on = n[:, 2] > .9
    print(f'{text}: szerokość {np.ptp(V[:, 0]):.2f} m, wysokość {cap:.2f} m')
    for m, s, c, k in ((face, on, col, 0), (side, ~on, (.05, .05, .055), PAINT)): q = np.repeat(s, 3); m.add(P[q], N[q], P[q][:, :2], np.arange(q.sum()).reshape(-1, 3), k, c)
for x in np.arange(-2.2, 2.6, .55): side.box([x, 4.74, -7.40], [.012, .17, .035], STEEL, (.2, .2, .21), .003)
side.box([0, 4.86, -7.435], [2.62, .016, .016], STEEL, (.2, .2, .21), .003); side.box([0, 4.62, -7.435], [2.62, .016, .016], STEEL, (.2, .2, .21), .003); put('sign', 'gar_glow', face); put('signside', 'gar', side)
# ── panele świetlne poza kadrem: w lakierze dają długie, równe refleksy, tak jak mapa otoczenia oryginału ──
led = Mesh(); E = (6.5, 6.2, 5.7)
for c, h in (([0, 2.9, Z1 - .3], [6.5, .17, .004]), ([X1 - .25, 2.9, 1.5], [.004, .17, 5.2]), ([X0 + .25, 2.9, 5.4], [.004, .17, 3.0])): led.box(c, h, 0, E, .001)
for i in range(-2, 3): led.box([i * 2.6, 5.02, 0], [.275, .02, 4.5], 0, (11, 10.0, 8.7), .001)
put('strips', 'gar_glow', led)
blob, head, at = [], {'meshes': []}, 0
def data(a): global at; q = a.tobytes(); q += b'\0' * (-len(q) % 4); o = at; blob.append(q); at += len(q); return o
f32 = lambda x: np.asarray(x).astype(np.float32); tri = 0
for name, mat, (P, N, U, K, c, F) in OUT:
    c = np.asarray(c, float); a = np.maximum(1, np.ceil(np.sqrt(np.clip(c.max(1), 1e-4, 16) / 16) * 255)); m = (a / 255) ** 2 * 16; col = np.c_[np.round(np.sqrt(np.clip(c, 0, None) / m[:, None]) * 255), a].astype(np.uint8)
    head['meshes'].append({'name': name, 'mat': mat, 'v': len(P), 'i': int(F.size), 'pos': data(f32(P @ C.T * 100)), 'nor': data(f32(N @ C.T)), 'uv': [data(f32(U)), data(f32(K))], 'col': data(col), 'idx': data(F.astype(np.uint32).ravel())}); tri += len(F)
j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open(os.path.join(ROOT, 'Intermediate/Export/garage.dax'), 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob)); print(f'garage.dax: {len(OUT)} siatek, {tri} trójkątów')
