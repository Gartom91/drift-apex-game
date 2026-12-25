# Auta stojące przy ulicach Neonu: gładkie nadwozia z gęstej siatki, z wyciętymi szybami, lampami i szczelinami drzwi, a część z wgnieceniami, rdzą, zbitą lampą, bez kołpaka albo z kapciem.
# Używa narzędzi siatkowych z Tools/car.py. Wywołuje je Tools/ulica.py (Blender); podgląd: blender.exe -b --factory-startup -P Tools/auta.py -- [nazwy…]
import bpy, math, os, sys, numpy as np
sys.path.insert(0, 'C:/UE5/DriftApex/Tools'); import car
from car import step, sdp, refine, clip, lip, normals, rbox, lathe, grid, weld, unit
# barwa liniowa, (barwi lakier egzemplarza, metal, rodzaj powierzchni, szorstkość)
MAT = {'lak': ((1, 1, 1), (1, .0, 23, .20)), 'lak2': ((.80, .52, .03), (0, .0, 23, .24)), 'bialy': ((.66, .67, .66), (0, 0, 23, .30)), 'czarny': ((.016, .016, .018), (0, 0, 23, .60)), 'guma': ((.020, .020, .021), (0, 0, 23, .84)), 'chrom': ((.62, .63, .65), (0, 1, 23, .20)), 'kolpak': ((.40, .41, .43), (0, .85, 23, .34)), 'stal': ((.085, .083, .080), (0, .4, 23, .52)), 'szyba': ((.12, .15, .16), (0, 0, 21, .05)), 'tapic': ((.085, .082, .078), (0, 0, 23, .82)), 'fotel': ((.060, .062, .068), (0, 0, 23, .86)), 'koronka': ((.58, .59, .57), (0, 0, 23, .80)), 'plastik': ((.030, .031, .033), (0, 0, 23, .52)), 'lampa': ((.62, .66, .70), (0, .55, 23, .08)), 'tyl': ((.30, .012, .010), (0, 0, 23, .12)), 'kier': ((.52, .19, .02), (0, 0, 23, .14)), 'tabl': ((.55, .58, .52), (0, 0, 23, .45)), 'swiatlo': ((5.0, 3.9, 1.6), (0, 0, 24, 1)), 'swzol': ((1.6, .26, .05), (0, 0, 24, 1)), 'szary': ((.105, .108, .112), (0, 0, 23, .62)), 'blacha': ((.30, .315, .33), (0, .55, 23, .44)), 'plandeka': ((.125, .165, .150), (0, 0, 23, .74)), 'sznur': ((.36, .31, .22), (0, 0, 23, .85))}


# ── szum i zbiór części ──
def vn(P, s, seed=0.):
    Q = P * s + np.array([seed * 7.31, seed * 3.17, seed * 5.71]); i = np.floor(Q); f = Q - i; f = f * f * (3 - 2 * f); h = lambda a, b, c: np.modf(np.abs(np.sin((i[:, 0] + a) * 127.1 + (i[:, 1] + b) * 311.7 + (i[:, 2] + c) * 74.7) * 43758.5453))[0]; m = lambda a, b, t: a + (b - a) * t
    return m(m(m(h(0, 0, 0), h(1, 0, 0), f[:, 0]), m(h(0, 1, 0), h(1, 1, 0), f[:, 0]), f[:, 1]), m(m(h(0, 0, 1), h(1, 0, 1), f[:, 0]), m(h(0, 1, 1), h(1, 1, 1), f[:, 0]), f[:, 1]), f[:, 2])
def fbm(P, s, seed=0.): return .54 * vn(P, s, seed) + .30 * vn(P, s * 2.13, seed + 1) + .16 * vn(P, s * 4.41, seed + 2)
class Parts:
    def __init__(s): s.L = []; s.n = 0
    def put(s, M, mat, col=None, ab=None):
        P, N, F = np.asarray(M[0], float), np.asarray(M[1], float), np.asarray(M[2])
        if not len(F): return
        c, a = MAT[mat]; C = np.broadcast_to(np.asarray(c, float), P.shape).copy() if col is None else col; B = np.broadcast_to(np.asarray(a, float), (len(P), 4)).copy() if ab is None else ab; s.L.append([P.copy(), unit(N), C, B, F.copy(), False]); return s.L[-1]
def cut(A, F): i, inv = np.unique(F, return_inverse=True); return A[i], inv.reshape(-1, 3)
def faced(M, to):
    """Odwraca trójkąty, jeśli bryła jest zwrócona tyłem do kierunku to(P)."""
    P, N, F = M[:3]; return (P, N, F) if (N * to(P)).sum() > 0 else (P, -N, F[:, ::-1])
def tube(pts, r, seg=8, ends=True):
    p = np.asarray(pts, float); d = unit(np.gradient(p, axis=0)); u = np.cross(d, [0, 1., .02]); bad = np.linalg.norm(u, axis=1) < .1; u[bad] = np.cross(d[bad], [1., 0, 0]); u = unit(u); v = np.cross(d, u); a = np.arange(seg) / seg * 2 * np.pi; r = np.broadcast_to(r, len(p)); P = p[:, None] + r[:, None, None] * (u[:, None] * np.cos(a)[None, :, None] + v[:, None] * np.sin(a)[None, :, None]); M = grid(P, loop=True); c = np.repeat(p, seg, 0); return faced(M, lambda q: q - c)
# ── klatka nadwozia: przekroje od przodu do tyłu, wygładzone podziałem powierzchni ──
def sec(z, W, y0, yb, top, roof=None, sweep=0.):
    h = top - yb; k = yb - y0; b = [(.12 * W, y0), (.36 * W, y0), (.64 * W, y0), (.86 * W, y0), (.965 * W, y0 + .01), (.985 * W, y0 + .22 * k), (1.0 * W, y0 + .52 * k), (.998 * W, y0 + .80 * k), (.985 * W, yb - .012)]
    if roof is None: b += [(.90 * W, yb + .42 * h), (.66 * W, yb + .78 * h), (.36 * W, yb + .95 * h), (.12 * W, top)]
    else: t = min(1, h / .42); b += [(.955 * W, yb + .014), (roof + .022 * t, top - .058 * t), (roof - .085, top - .010 * t), (roof * .34, top)]
    p = np.array(b); return np.c_[p, z - sweep * (p[:, 0] / W) ** 2.2]
mix = lambda a, b, t: a + (b - a) * t
def hull(S, level):
    V, Q = [], []; n = 13; m = np.array([-1, 1, 1.]); idx = lambda i, j: i * 26 + j
    for s in S: V += [s, s[::-1] * m]
    V = np.concatenate(V)
    for i in range(len(S) - 1):
        for j in range(26): Q.append((idx(i, j), idx(i, (j + 1) % 26), idx(i + 1, (j + 1) % 26), idx(i + 1, j)))
    for e, s, sw in ((0, S[0], 1), (len(S) - 1, S[-1], -1)): # czoła: siatka 9 kolumn i 4 rzędy
        zc = lambda x: np.interp(abs(x), s[9:13, 0][::-1], s[9:13, 2][::-1]); G = -np.ones((5, 10), int)
        for c in range(4): G[0, 4 - c] = idx(e, c); G[0, 5 + c] = idx(e, 25 - c); G[4, 4 - c] = idx(e, 12 - c); G[4, 5 + c] = idx(e, 13 + c)
        for r in range(5): G[r, 0] = idx(e, 4 + r); G[r, 9] = idx(e, 21 - r)
        for r in range(1, 4):
            for c in range(4):
                x = mix(s[c, 0], s[12 - c, 0], r / 4); z = zc(x) + .012 * sw * (1 - (x / s[:, 0].max()) ** 2) + .010 * sw * math.sin(math.pi * r / 4)
                for sg, col in ((1, 4 - c), (-1, 5 + c)): G[r, col] = len(V); V = np.r_[V, [[sg * x, s[4 + r, 1], z]]]
        for r in range(4):
            for c in range(9): q = (G[r, c], G[r, c + 1], G[r + 1, c + 1], G[r + 1, c]); Q.append(q[::-1] if e else q)
    me = bpy.data.meshes.new('k'); me.from_pydata(V.tolist(), [], Q); me.update(); o = bpy.data.objects.new('k', me); bpy.context.scene.collection.objects.link(o); u = o.modifiers.new('s', 'SUBSURF'); u.levels = u.render_levels = level; dg = bpy.context.evaluated_depsgraph_get(); ev = o.evaluated_get(dg).to_mesh(); ev.calc_loop_triangles()
    P = np.empty(len(ev.vertices) * 3, np.float32); ev.vertices.foreach_get('co', P); F = np.empty(len(ev.loop_triangles) * 3, np.int32); ev.loop_triangles.foreach_get('vertices', F); bpy.data.objects.remove(o); P = P.reshape(-1, 3).astype(float); F = F.reshape(-1, 3).astype(np.int64)
    a, b, c = P[F[:, 0]], P[F[:, 1]], P[F[:, 2]]; F = F if (np.cross(b - a, c - a) * (a - [0, .8, 0])).sum() > 0 else F[:, ::-1]; return weld(P, normals(P, F), F)
# ── opisy aut ── st: przekroje; side: szyby boczne (z, y); ws, rw: przednia i tylna (x, y); doors, lid: szczeliny; head, tail, grille (x, y); bl: górna krawędź zderzaka
SEDAN = dict(W=.845, arch=((1.38, .315, .372), (-1.32, .315, .372)), r=.315, w=.098, track=.735, hub='kolpak', bl=.548, yc=.775, belt=.945, zc=.2, zr=-.8, bump='szary',
    st=lambda: (lambda c, h, r, d: [sec(2.31, .79, .31, .735, .765, None, .15), sec(2.27, .825, .27, .795, .825, None, .12), sec(2.02, .842, .255, .855, .885, None, .05), sec(1.45, .848, .25, .885, .928, None, .02), sec(1.10, .848, .25, .905, .952, None, .02), c, mix(c, h, .10), mix(c, h, .5), mix(c, h, .90), h, sec(.05, .848, .25, .932, 1.436, .628), sec(-.45, .848, .25, .938, 1.440, .630), r, mix(r, d, .10), mix(r, d, .5), mix(r, d, .90), d, sec(-1.74, .845, .25, .940, .985, None, -.02), sec(-2.10, .838, .255, .925, .965, None, -.05), sec(-2.27, .82, .28, .885, .915, None, -.10), sec(-2.31, .785, .32, .82, .85, None, -.13)])(sec(1.00, .848, .25, .910, .962, .775, .04), sec(.32, .848, .25, .928, 1.398, .612, .03), sec(-1.02, .848, .25, .940, 1.402, .606, -.03), sec(-1.64, .846, .25, .945, .992, .770, -.03)),
    side=[[(.79, .962), (.235, 1.345), (-.185, 1.362), (-.185, .968)], [(-.300, .968), (-.300, 1.362), (-.835, 1.350), (-1.240, .968)]], ws=[(0, 1.000), (.715, 1.000), (.560, 1.352), (0, 1.352)], rw=[(0, 1.025), (.690, 1.025), (.548, 1.352), (0, 1.352)],
    doors=[[(.93, .335), (.955, .93), (.31, 1.392), (-.243, 1.408), (-.243, .335)], [(-.243, .335), (-.243, 1.408), (-.90, 1.396), (-1.310, .975), (-1.10, .72), (-.945, .56), (-.905, .335)]], lid=[[(0, 1.045), (.745, 1.030), (.755, 1.80), (.700, 2.215), (0, 2.262)], [(0, -1.715), (.720, -1.700), (.725, -2.05), (.700, -2.60), (0, -2.60)]], boot=(.625, .700),
    head=[(.405, .612), (.800, .612), (.800, .712), (.405, .712)], tail=[(.375, .665), (.820, .665), (.820, .795), (.375, .795)], turn=.690, grille=[(0, .612), (.375, .612), (.375, .712), (0, .712)], plate=((.448, 1), (.735, -1)), mirror=(.70, .985))
HATCH = dict(W=.765, arch=((1.08, .285, .338), (-1.14, .285, .338)), r=.283, w=.086, track=.665, hub='kolpak', bl=.500, yc=.720, belt=.930, zc=.2, zr=-.9, bump='szary',
    st=lambda: (lambda c, h, r, d: [sec(1.74, .675, .31, .680, .712, None, .17), sec(1.69, .725, .26, .755, .790, None, .13), sec(1.46, .757, .245, .830, .870, None, .06), sec(1.02, .765, .24, .880, .930, None, .02), c, mix(c, h, .10), mix(c, h, .5), mix(c, h, .90), h, sec(-.05, .766, .24, .912, 1.418, .566), sec(-.60, .766, .24, .918, 1.424, .570), r, mix(r, d, .10), mix(r, d, .5), mix(r, d, .90), d, sec(-1.735, .752, .25, .860, .892, None, -.06), sec(-1.785, .715, .30, .700, .730, None, -.09)])(sec(.92, .765, .24, .890, .945, .695, .05), sec(.31, .765, .24, .905, 1.388, .545, .03), sec(-1.26, .764, .24, .922, 1.384, .540, -.03), sec(-1.665, .760, .24, .915, .960, .672, -.05)),
    side=[[(.70, .945), (.20, 1.335), (-.185, 1.352), (-.185, .950)], [(-.290, .950), (-.290, 1.352), (-1.060, 1.335), (-1.310, .950)]], ws=[(0, .985), (.640, .985), (.500, 1.342), (0, 1.342)], rw=[(0, 1.000), (.605, 1.000), (.485, 1.330), (0, 1.330)],
    doors=[[(.70, .315), (.80, .90), (.30, 1.382), (-.238, 1.395), (-.238, .315)]], lid=[[(0, .960), (.665, .945), (.675, 1.35), (.620, 1.640), (0, 1.680)]], boot=(.590, .560),
    head=[(.330, .560), (.700, .570), (.700, .675), (.330, .675)], tail=[(.560, .640), (.760, .640), (.760, .880), (.560, .880)], turn=.605, grille=[(0, .585), (.290, .585), (.290, .640), (0, .640)], plate=((.415, 1), (.560, -1)), mirror=(.62, .965))
VAN = dict(W=.850, arch=((1.50, .325, .388), (-1.38, .325, .388)), r=.325, w=.100, track=.740, hub='stal', bl=.560, yc=.800, belt=1.060, zc=1.2, zr=-2.0, bump='szary',
    st=lambda: (lambda c, h, r: [sec(2.32, .78, .35, .845, .880, None, .13), sec(2.28, .825, .30, .935, .975, None, .11), c, mix(c, h, .08), mix(c, h, .5), mix(c, h, .92), h, sec(1.00, .853, .28, 1.050, 1.955, .705), sec(.2, .853, .28, 1.055, 1.978, .712), sec(-1.2, .853, .28, 1.058, 1.980, .712), r, sec(-2.26, .846, .29, 1.055, 1.925, .690, -.03), sec(-2.335, .825, .33, 1.045, 1.875, .672, -.04)])(sec(2.13, .848, .28, 1.015, 1.085, .770, .09), sec(1.38, .853, .28, 1.045, 1.888, .672, .05), sec(-2.02, .852, .28, 1.058, 1.965, .705)),
    side=[[(1.755, 1.090), (1.245, 1.800), (.935, 1.812), (.935, 1.090)], [(.790, 1.090), (.790, 1.815), (-.345, 1.818), (-.345, 1.090)], [(-.500, 1.090), (-.500, 1.818), (-1.990, 1.800), (-2.030, 1.090)]], ws=[(0, 1.155), (.725, 1.155), (.610, 1.815), (0, 1.815)], rw=[(0, 1.160), (.610, 1.160), (.560, 1.765), (0, 1.765)],
    doors=[[(.862, .360), (.862, 1.868), (1.300, 1.862), (1.925, 1.035), (1.900, .800), (1.500, .790), (1.140, .640), (1.060, .360)], [(.862, .360), (.862, 1.868), (-.424, 1.870), (-.424, .360)]], lid=[], boot=(.700, .600),
    head=[(.440, .670), (.820, .670), (.820, .800), (.440, .800)], tail=[(.735, .700), (.900, .700), (.900, 1.000), (.735, 1.000)], turn=.725, grille=[(0, .700), (.400, .700), (.400, .770), (0, .770)], plate=((.455, 1), (.620, -1)), mirror=(1.70, 1.18))
KEI = dict(W=.725, arch=((1.10, .285, .335),), r=.280, w=.080, track=.640, hub='bialy', bl=.480, yc=.760, belt=1.000, zc=1.0, zr=.6, bump='szary', bed=True,
    st=lambda: (lambda c, h: [sec(1.645, .665, .32, .855, .890, None, .11), sec(1.610, .705, .28, .935, .975, None, .09), c, mix(c, h, .10), mix(c, h, .5), mix(c, h, .90), h, sec(.92, .728, .26, 1.000, 1.752, .598), sec(.62, .726, .26, 1.002, 1.748, .594), sec(.535, .722, .27, 1.000, 1.728, .584)])(sec(1.530, .722, .26, .985, 1.045, .652, .07), sec(1.125, .727, .26, .998, 1.700, .575, .04)),
    side=[[(1.320, 1.030), (1.010, 1.625), (.690, 1.640), (.690, 1.030)]], ws=[(0, 1.100), (.610, 1.100), (.515, 1.632), (0, 1.632)], rw=[(0, 1.150), (.470, 1.150), (.440, 1.580), (0, 1.580)], doors=[[(.625, .340), (.625, 1.690), (1.045, 1.682), (1.425, 1.000), (1.400, .660), (1.130, .660), (.800, .560), (.740, .340)]], lid=[], boot=None,
    head=[(.390, .640), (.690, .640), (.690, .770), (.390, .770)], tail=None, turn=.600, grille=[(0, .700), (.330, .700), (.330, .750), (0, .750)], plate=((.400, 1),), mirror=(1.33, 1.10))


def fields(A, S):
    q, n = A[:, 6:9], A[:, 9:12]; x, y, z = q.T; ax = np.abs(x); nx, ny, nz = np.abs(n[:, 0]), n[:, 1], n[:, 2]; F = {}
    def on(c, f): v = np.full(len(q), 9.); i = np.flatnonzero(c); v[i] = f(ax[i], y[i], z[i]) if len(i) else 9.; return v
    side = (nx > .42) & (y > S['belt'] - .10); F['glass'] = np.minimum.reduce([on(side, lambda x, y, z, p=p: sdp(p, z, y, .040)) for p in S['side']] + [on((nz > .10) & (z > S['zc']) & (y > S['belt'] - .06), lambda x, y, z: sdp(S['ws'], x, y, .060, True)), on((nz < -.10) & (z < S['zr']) & (y > S['belt'] - .06), lambda x, y, z: sdp(S['rw'], x, y, .060, True))])
    F['arch'] = np.minimum.reduce([on(ax > .38, lambda x, y, z, a=a: np.hypot(z - a[0], y - a[1]) - a[2]) for a in S['arch']]); F['head'] = on((nz > .12) & (z > S['zc'] + .3) & (y < S['belt']), lambda x, y, z: sdp(S['head'], x, y, .022)); F['tail'] = on((nz < -.10) & (z < 0), lambda x, y, z: sdp(S['tail'], x, y, .020)) if S['tail'] else np.full(len(q), 9.)
    F['grille'] = on((nz > .3) & (z > S['zc'] + .3), lambda x, y, z: sdp(S['grille'], x, y, .016, True)); a0 = S['arch'][0]; ends = [z > a0[0] + a0[2] - .03] + ([z < S['arch'][1][0] - S['arch'][1][2] + .03] if len(S['arch']) > 1 else []); F['bump'] = np.where(np.logical_or.reduce(ends) & (y < .70), y - S['bl'], 9.)
    # szczeliny: odległość ze znakiem od linii podziału i miejsca, w których ta linia w ogóle jest
    F['cuts'] = [(sdp(p, z, y, .030), nx > .30) for p in S['doors']] + [(sdp(p, ax, z, .045, True), ny > .30) for p in S['lid']] + [(np.where(np.logical_or.reduce(ends), y - S['bl'], z * 0 + 9.), y < .70)]
    if S['boot']: b = S['boot']; low = (nz < -.35) & (z < S['zr']); F['cuts'] += [(ax - b[0], low & (y > b[1])), (y - b[1], low & (ax < b[0]))]
    F['free'] = (F['glass'] > .020) & (F['head'] > .008) & (F['tail'] > .008) & (F['grille'] > .008) & (F['arch'] > .010); F['gap'] = np.where(F['free'], np.minimum.reduce([np.where(m, np.abs(d), 9.) for d, m in F['cuts']]), 9.); return F


def build(S, taxi=False, dents=(), rust=0., broken=(), flat=None, nocap=(), hang=0., panel=None, seed=1., dirt=.6, sink=0., cover=False):
    """Jedno auto. dents: (x, y, z, promień, głębokość[, kierunek]); rust 0–1; broken: ('head'|'tail', strona); flat i nocap: numery kół; panel: drzwi w innym kolorze (numer, strona, barwa)."""
    O = Parts(); cage = S['st'](); A, F = hull(cage, 3); D = [d for d in dents]
    def size(A):
        f = fields(A, S); s = np.full(len(A), .070); s = np.minimum(s, np.where(f['gap'] < .5, .030 + f['gap'] * .6, 9)); s = np.minimum(s, .024 + np.abs(f['glass']) * .5); s = np.minimum(s, .018 + np.abs(f['arch']) * .30); s = np.minimum(s, .015 + np.maximum(np.minimum(f['head'], f['tail']), 0) * .5)
        for d in D: r = np.linalg.norm(A[:, 6:9] - d[:3], axis=1); s = np.minimum(s, np.maximum(.012, d[3] * .07) + np.maximum(r - d[3], 0) * .4)
        if rust > .3: s = np.minimum(s, np.where(A[:, 7] < .62, .020, 9))
        return s
    A, F = refine(A, F, size, 4); f = fields(A, S); P, N = A[:, :3], A[:, 3:6]; ax, y, z = np.abs(P[:, 0]), P[:, 1], P[:, 2]; side = step(.45, .75, np.abs(N[:, 0])); d = np.zeros(len(A)); a0 = S['arch'][0]; zb = a0[0] + a0[2]
    front = step(zb - .02, zb + .06, z); rear = step(S['arch'][1][0] - S['arch'][1][2] + .02, S['arch'][1][0] - S['arch'][1][2] - .06, z) if len(S['arch']) > 1 else 0
    d += .026 * np.maximum(front, rear) * step(.004, -.014, y - S['bl']) * step(.30, .37, y); d += .013 * side * np.where(f['arch'] < 8, 1 - step(0, .085, f['arch']), 0) * (y < S['belt']); u = y - S['yc']; d += .0085 * side * np.where(u > 0, np.clip(1 - u / .035, 0, 1) ** 1.5, np.clip(1 + u / .16, 0, 1) ** 1.6) * step(0, .02, f['arch']); d -= .017 * side * step(.43, .37, y) * (1 - np.maximum(front, rear)) * step(0, .05, f['arch']); d += .0022 * (fbm(P, 2.6, seed) - .5)
    mv = N * d[:, None]
    def dent(P, N):
      mv = np.zeros_like(P)
      for q in D:
        o = P - np.asarray(q[:3]); r = np.linalg.norm(o, axis=1) / q[3] * (1 + .55 * (vn(P, 2.2 / q[3], seed + 3) - .5)); w = np.where(r < 1, (1 - r * r) ** 2, 0) * (1 + 1.1 * (vn(P, 4.2 / q[3], seed + 5) - .5)) - .16 * np.exp(-((r - 1.08) / .13) ** 2); mv += (np.asarray(q[5], float) if len(q) > 5 else -N) * (w * q[4])[:, None]
      return mv
    A[:, :3] = P + mv + dent(P, N); A[:, 3:6] = normals(A[:, :3], F)
    A, _, F, _, B = clip(A, F, fields(A, S)['arch']); arch = lip(A, B, .005, .045); A, gl, F, bg, bb = clip(A, F, fields(A, S)['glass']); glip = lip(A, bb, .003, .012)
    A, seal, F, _, _ = clip(A, F, fields(A, S)['glass'] - .013); A, hd, F, _, b1 = clip(A, F, fields(A, S)['head']); A, tl, F, _, b2 = clip(A, F, fields(A, S)['tail']); A, gr, F, _, b3 = clip(A, F, fields(A, S)['grille']); llip = [lip(A, b, .003, .018) for b in (b1, b2, b3) if len(b)]
    glips = []
    for i in range(len(fields(A[:3], S)['cuts'])): # szczelina wycięta z obu stron linii, więc jest równa także na rzadszej siatce
        n0 = len(A); A, F1, F2, _, b2 = clip(A, F, fields(A, S)['cuts'][i][0] - .0027); A, F3, F4, b3, _ = clip(A, F1, fields(A, S)['cuts'][i][0] + .0027); q = fields(A, S); on = q['cuts'][i][1] & q['free']; keep = on[F4].sum(1) < 2; F = np.r_[F2, F3, F4[keep]]
        for b in (b2, b3): b = b[on[b].all(1)] if len(b) else b; glips += [lip(A, b, .0022, .028)] if len(b) else []
    stripe = np.zeros((0, 3), int)
    if taxi: fs = np.where(np.abs(A[:, 9]) > .5, np.abs(A[:, 7] - .690) - .050, 9.); A, stripe, F, _, _ = clip(A, F, fs)
    # lakier: kurz od dołu, rdza przy krawędziach i we wgnieceniach
    def paint(A, base='lak', k=1.):
        c, a = MAT[base]; P, q, n = A[:, :3], A[:, 6:9], A[:, 3:6]; f = fields(A, S); C = np.ones((len(A), 3)) * c; B = np.tile(np.asarray(a, float), (len(A), 1)); g = fbm(q, 3.1, seed + 9); y = q[:, 1]; m = np.clip(step(.95, .25, y + .25 * (g - .5)) * (.55 + .9 * g), 0, 1) * dirt + .16 * dirt * step(.55, .8, g) + .35 * dirt * step(.6, .95, n[:, 1]) * step(.35, .7, fbm(q, 1.4, seed + 4)); C *= (1 - .50 * np.clip(m, 0, 1) * k)[:, None] * np.array([1, .97, .91]) ** np.clip(m, 0, 1)[:, None]; B[:, 3] = np.clip(B[:, 3] + .42 * np.clip(m, 0, 1), 0, .85)
        if panel is not None and base == 'lak': i, sg, col = panel; on = (np.sign(q[:, 0]) == sg) & (np.abs(n[:, 0]) > .35) & (sdp(S['doors'][i], q[:, 2], y, .030) < 0); C[on] = np.array(col) * (1 - .4 * m[on])[:, None]; B[on, 0] = 0; B[on, 3] = .55
        if rust > 0:
            h = fbm(q, 9., seed + 20) + .22 * (vn(q, 60., seed) - .5); near = .30 * np.exp(-np.maximum(f['arch'], 0) / .045) * (f['arch'] < 8) + .26 * step(.46, .30, y) + .13 * np.exp(-f['gap'] / .02) + .10 * np.exp(-np.maximum(f['glass'], 0) / .03)
            for e in D: near = near + .22 * np.exp(-(np.linalg.norm(q - e[:3], axis=1) / e[3]) ** 2 * 1.6)
            w = h + near * (.55 + .6 * rust) - (1.02 - .30 * rust); B[:, 0] += .45 * np.clip(.5 + w / .36, 0, 1)  # tu tylko gładkie pole; ostry brzeg i odcień rdzy liczy materiał, więc nie widać trójkątów
        low = (n[:, 1] < -.5) & (y < .5); C[low] = (.02, .02, .021); B[low] = (0, 0, 23, .9); return C, B
    def add(F, base='lak', off=0., k=1.):
        V, G = cut(A, F); C, B = paint(V, base, k); return O.put((V[:, :3] + V[:, 3:6] * off, V[:, 3:6], G), base, C, B)
    fb = fields(A, S)['bump']; low = (fb[F].mean(1) < 0) & (fb[F].max(1) < 5); add(F[~low]); add(stripe, 'lak2'); bumper = add(F[low], S['bump'], 0, .4); V, G = cut(A, F[low]); behind = O.put((V[:, :3] - V[:, 3:6] * .03, V[:, 3:6], G), 'czarny')
    if hang and bumper is not None: # zderzak urwany z jednej strony: opada i obraca się wokół drugiej
        p = bumper[0]; on = p[:, 2] > 0; x0 = -np.sign(hang) * S['W'] * .9; t = abs(hang); o = p[on] - [x0, S['bl'], 0]; s = -np.sign(hang); c, n = math.cos(t), math.sin(t) * s * -1; p[on] = np.c_[o[:, 0] * c - o[:, 1] * n * s * s, o[:, 1] * c - np.abs(o[:, 0]) * math.sin(t), o[:, 2] + np.abs(o[:, 0]) * t * .25] + [x0, S['bl'], 0]
    O.put(arch, 'czarny'); O.put(glip, 'czarny'); [O.put(l, 'lak', np.full((len(l[0]), 3), .28)) for l in glips]; [O.put(l, 'czarny') for l in llip]; V, G = cut(A, seal); O.put((V[:, :3] + V[:, 3:6] * .0012, V[:, 3:6], G), 'czarny'); V, G = cut(A, gl); O.put((V[:, :3] - V[:, 3:6] * .007, V[:, 3:6], G), 'szyba')
    V, G = cut(A, gr); O.put((V[:, :3] - V[:, 3:6] * .016, V[:, 3:6], G), 'czarny')
    for name, t in (('head', hd), ('tail', tl)):
        if not len(t): continue
        c = A[t, 6:9].mean(1); ax = np.abs(c[:, 0])
        for sg in (1, -1):
            for mat, on in ((('lampa', ax < S['turn']), ('kier', ax >= S['turn'])) if name == 'head' else (('tyl', c[:, 1] > np.mean([p[1] for p in S['tail']]) - .012), ('kier', c[:, 1] <= np.mean([p[1] for p in S['tail']]) - .012))):
                k = on & (np.sign(c[:, 0]) == sg)
                if (name, sg) in broken: # zbity klosz: ciemna wnęka, a przy krawędziach zostają odłamki
                    V, G = cut(A, t[k]); O.put((V[:, :3] - V[:, 3:6] * .055, V[:, 3:6], G), 'stal'); k = k & (fbm(c, 17., seed + 31) > .585)
                if not k.any(): continue
                V, G = cut(A, t[k]); n = V[:, 3:6] + (np.c_[np.sin(V[:, 0] * 300), np.zeros((len(V), 2))] * .16 if mat != 'tyl' else np.c_[np.zeros(len(V)), np.sin(V[:, 1] * 340), np.zeros(len(V))] * .14); O.put((V[:, :3] - V[:, 3:6] * .003, n, G), mat)
    # czarne wnętrze za szczelinami i nadkola
    H, HF = hull(cage, 2); H, _, HF, _, _ = clip(H, HF, fields(H, S)['arch'] - .02); H, _, HF, _, _ = clip(H, HF, fields(H, S)['glass'] - .006); V, G = cut(H, HF); O.put((V[:, :3] - V[:, 3:6] * .055 + dent(V[:, :3], V[:, 3:6]) * 1.05, -V[:, 3:6], G[:, ::-1]), 'tapic'); cabin(O, S, taxi, seed, V); O.put((V[:, :3] - V[:, 3:6] * .048 + dent(V[:, :3], V[:, 3:6]) * 1.04, V[:, 3:6], G), 'czarny'); W = S['W']
    for z0, y0, R in S['arch']:
        t = np.linspace(-.30, np.pi + .30, 28)
        for sg in (1, -1): xs = np.linspace(W - .02, W - .42, 5) * sg; O.put(faced(grid(np.stack(np.broadcast_arrays(xs[None], (y0 + (R + .002) * np.sin(t))[:, None], (z0 + (R + .002) * np.cos(t))[:, None]), -1)), lambda q: np.array([0, y0, z0]) - q * [0, 1, 1]), 'czarny'); O.put(rbox((sg * (W - .43), y0 + .16, z0), (.012, R - .16, R), .005), 'czarny')
    T = A[:, :3]; Tn = A[:, 3:6]; ok = np.zeros(len(A), bool); ok[F] = True; ok[hd] = ok[gr] = True
    def at(mask, axes, q, lift=0.): q = np.atleast_2d(q); o = car.near(np.c_[T, Tn], ok & mask, axes, q); return o[:, :3] + unit(o[:, 3:6]) * lift
    fr = lambda q, l=0.: at(Tn[:, 2] > .3, [0, 1], q, l); bk = lambda q, l=0.: at(Tn[:, 2] < -.3, [0, 1], q, l); sd = lambda s, q, l=0.: at(Tn[:, 0] * s > .4, [2, 1], q, l)
    gx = S['grille'][1][0] - .015; [O.put(tube(fr([(x, yy) for x in np.linspace(-gx, gx, 15)], -.006), .0042), 'chrom') for yy in np.linspace(S['grille'][0][1] + .016, S['grille'][2][1] - .016, 4 if gx > .35 else 2)]
    for h, sg in S['plate']: p = (fr if sg > 0 else bk)([(0, h)], .012)[0]; O.put(rbox(p, (.168, .083, .006), .004), 'tabl'); [O.put(rbox(p + [q, -.012, sg * .0066], (.013, .030, .0012), .001), 'czarny') for q in (-.085, -.045, .015, .055, .095)]; O.put(rbox(p + [0, .048, sg * .0066], (.055, .010, .0012), .001), 'czarny')
    a1 = S['arch'][1][0] + S['arch'][1][2] if len(S['arch']) > 1 else .64
    for s in (1, -1):
        zs = np.linspace(a0[0] - a0[2] - .05, a1 + .05, 24); O.put(tube(sd(s, np.c_[zs, np.full(24, S['bl'] + .035)], .001), .011), 'czarny'); w0, w1 = S['side'][0][0][0], S['side'][-1][-1][0]; O.put(tube(sd(s, np.c_[np.linspace(w0, w1, 24), np.full(24, S['belt'] + .002)], .001), .0045), 'chrom' if taxi or S is SEDAN else 'czarny')
        for p in S['doors']: # klamka przy tylnej krawędzi drzwi
            zz = min(q[0] for q in p) + .13 if p is not S['doors'][-1] or S is not VAN else max(q[0] for q in p) - .14; h = sd(s, [(zz, S['belt'] - .115)], .004)[0]; O.put(rbox(h, (.010, .013, .062), .008), 'chrom' if S is SEDAN else 'czarny'); O.put(rbox(h + [s * -.006, -.020, 0], (.004, .012, .050), .003), 'czarny')
        z, yy = S['mirror']; m = sd(s, [(z, yy - .03)])[0]
        if not (nocap and s == -1 and rust > .5): O.put(tube([m, m + [s * .05, .015, .005], m + [s * .085, .030, .010]], .012), 'czarny'); O.put(rbox(m + [s * .135, .055, .012], (.080, .058, .032), .028, k=4), 'lak' if S is SEDAN and not taxi else 'czarny'); O.put(rbox(m + [s * .135, .055, -.022], (.068, .047, .002), .002), 'chrom')
    ws = S['ws']; y0, y1 = ws[0][1] + .015, ws[2][1]; g = np.zeros(len(A), bool); g[gl] = True
    for x0, x1 in ((.10, .58), (-.46, .02)): # wycieraczki leżące na szybie
        o = car.near(np.c_[T, Tn], g & (Tn[:, 2] > .1) & (T[:, 2] > S['zc'] - .1), [0, 1], np.c_[np.linspace(x0, x1, 10) * W / .845, np.linspace(y0 - .02, y0 + .055, 10)]); O.put(tube(o[:, :3] + unit(o[:, 3:6]) * .012, .0055, 6), 'czarny'); O.put(tube([o[0, :3] + [0, -.03, .03], o[4, :3] + unit(o[4, 3:6]) * .022], .006, 6), 'czarny')
    if taxi:
        roof = at(Tn[:, 1] > .8, [0, 2], [(0, -.15), (.0, -.15)])[0]; O.put(rbox(roof + [0, .018, 0], (.210, .020, .110), .012), 'bialy'); O.put(rbox(roof + [0, .098, 0], (.172, .068, .082), .045, k=6), 'swiatlo'); [O.put(rbox(roof + [q, .098, e * .0822], (.020, .032, .0015), .001), 'czarny') for q in (-.09, -.03, .03, .09) for e in (1, -1)]; O.put(rbox((-.42, S['ws'][0][1] + .055, .80), (.10, .034, .012), .006), 'swzol'); O.put(tube([(.52, 1.40, -1.0), (.53, 1.75, -1.12)], [.004, .002], 6), 'czarny')
    else: O.put(tube([(.60 * W / .845, S['belt'] + .02, S['ws'][0][1] * 0 + a0[0] - .42), (.60 * W / .845, S['belt'] + .75, a0[0] - .62)], [.004, .0018], 6), 'czarny')
    if S.get('bed'): bed(O, S, rust, seed, cover)
    # koła: kołpak albo goła felga stalowa, kapeć przysiada i wylewa się na boki
    axles = [a[0] for a in S['arch']] + ([-.98] if S.get('bed') else []); n = 0; drop = .062
    if flat is not None: # nadwozie siada w stronę kapcia
        s0, z0 = (1, -1)[flat % 2], axles[flat // 2]; z1 = axles[1 - flat // 2]
        for L in O.L: p = L[0]; p[:, 1] -= drop * np.clip((p[:, 0] * s0 / S['track'] + 1) / 2, -.2, 1.3) * np.clip((p[:, 2] - z1) / (z0 - z1), -.3, 1.3)
    if sink: # siedzi niżej na zużytych sprężynach z jednej strony
        for L in O.L: L[0][:, 1] -= sink * (L[0][:, 0] / S['W'] + 1) / 2
    for z in axles:
        for s in (1, -1): wheel(O, (s * S['track'], S['r'], z), S['r'], S['w'], 'stal' if n in nocap else S['hub'], n == flat, drop, rust, seed + n); n += 1
    V, C, B, N, G, k = [], [], [], [], [], 0
    for p, nn, c, a, t, _ in O.L: V.append(p); N.append(nn); C.append(c); B.append(a); G.append(t + k); k += len(p)
    V, N, C, B, G = map(np.concatenate, (V, N, C, B, G)); e = np.linalg.norm(np.cross(V[G[:, 1]] - V[G[:, 0]], V[G[:, 2]] - V[G[:, 0]]), axis=1); G = G[e > 1e-9]; m = np.abs(N); U = np.where((m[:, 0] > .6)[:, None], V[:, [2, 1]], np.where((m[:, 2] > .6)[:, None], V[:, [0, 1]], V[:, [0, 2]])); i, inv = np.unique(G, return_inverse=True); return np.c_[V, N, U, C, B][i].astype(np.float32), inv.reshape(-1, 3)


def cabin(O, S, taxi, seed, V):
    """Wnętrze widoczne przez szyby: podłoga, fotele, kanapa, deska, kierownica z prawej strony, lusterko."""
    W, b = S['W'], S['belt']; van, kei = S is VAN, S is KEI; rows = [(1.06, 2), (.02, 3), (-1.02, 3)] if van else [(.80, 2)] if kei else [(.16, 2), (-.80, 3)] if S is SEDAN else [(.10, 2), (-.80, 3)]; y = b - .43; zf = S['ws'][0][1]; z0 = rows[0][0] + .70; m = 'koronka' if taxi else 'fotel'; tilt = lambda a: np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
    O.put(rbox((0, y - .16, (z0 + rows[-1][0] - .35) / 2), (W - .10, .02, (z0 - rows[-1][0] + .35) / 2), .01), 'plastik')
    for z, n in rows:
        xs, w = ([W * .45, -W * .45], .235) if n == 2 else ([0], W - .15)
        for x in xs:
            O.put(rbox((x, y, z), (w, .075, .245), .055, k=4), 'fotel'); O.put(rbox((x, y + .33, z - .255), (w * .97, .315, .062), .055, tilt(-.22), 4), 'fotel')
            if taxi: O.put(rbox((x, y + .43, z - .268), (w * .985, .225, .070), .055, tilt(-.22), 4), m)
        for x in (xs if n == 2 else [-W * .45, W * .45]): O.put(rbox((x, y + .735, z - .345), (.135, .078, .048), .040, tilt(-.12), 4), m); [O.put(tube([(x + q, y + .60, z - .325), (x + q, y + .70, z - .340)], .007, 6), 'chrom') for q in (-.05, .05)]
    m0 = V[(np.abs(V[:, 0]) > W * .55) & (np.abs(V[:, 0]) < W * .72) & (np.abs(V[:, 1] - b) < .06), 2]; zd = min(z0 + .06, m0.max() - .30); O.put(rbox((0, b - .075, zd), (W - .15, .085, .175), .055, k=4), 'plastik'); O.put(rbox((0, b - .27, zd - .02), (.13, .15, .11), .03), 'plastik'); O.put(rbox((0, b - .07, zd - .172), (.115, .040, .008), .006), 'swiatlo' if False else 'szary')
    c = np.array([-W * .45, b - .035, zd - .285]); T = tilt(-.42); a = np.linspace(0, 2 * np.pi, 41); O.put(tube([c + T @ np.array([math.cos(q) * .175, math.sin(q) * .175, 0]) for q in a], .013, 8), 'plastik'); O.put(rbox(c + T @ np.array([0, -.01, .012]), (.055, .045, .018), .015, T), 'plastik'); [O.put(tube([c, c + T @ np.array([math.cos(q) * .17, math.sin(q) * .17, 0])], .010, 6), 'plastik') for q in (.15, math.pi - .15, -math.pi / 2)]; O.put(tube([c, c + T @ np.array([0, 0, .26])], .022, 8), 'plastik')
    top = S['ws'][2][1]; O.put(rbox((0, top - .085, min(zd - .30, z0 - .38)), (.105, .030, .012), .010), 'plastik')
    if taxi: O.put(rbox((.02, b + .035, zd - .06), (.075, .040, .035), .008), 'plastik'); O.put(rbox((.02, b + .035, zd - .096), (.055, .020, .002), .001), 'swzol')


def wheel(O, c, r, w, hub, flat, drop, rust, seed):
    s = 1 if c[0] > 0 else -1; c = np.array(c, float); g = [(r, .62), (r, .34), (r - .008, .33), (r - .008, .27), (r, .26), (r, .05), (r - .008, .04), (r - .008, -.04), (r, -.05), (r, -.26), (r - .008, -.27), (r - .008, -.33), (r, -.34), (r, -.62)]
    P, N, F = lathe([(.60 * r, .80 * w), (.625 * r, .93 * w), (.66 * r, .97 * w), (.74 * r, 1.04 * w), (.82 * r, 1.07 * w), (.90 * r, 1.03 * w), (.955 * r, .93 * w), (.985 * r, .80 * w), *[(a, b * w) for a, b in g], (.985 * r, -.80 * w), (.93 * r, -.97 * w), (.82 * r, -1.05 * w), (.66 * r, -.97 * w), (.60 * r, -.80 * w)], c, (s, 0, 0), 64)[:3]
    if flat: P[:, 1] -= drop; pen = np.maximum(.004 - P[:, 1], 0); near = np.clip((.17 - P[:, 1]) / .17, 0, 1) ** 1.5; P[:, 0] = c[0] + (P[:, 0] - c[0]) * (1 + .55 * near); P[:, 1] = np.maximum(P[:, 1], .004 - .1 * pen); N = normals(P, F); N = N if (N * (P - c)).sum() > 0 else -N; c[1] -= drop
    O.put((P, N, F), 'guma', np.array(MAT['guma'][0]) * (1 + 1.3 * vn(P, 20., seed)[:, None]))
    if hub == 'stal':
        M = lathe([(0, .30 * w), (.13 * r, .34 * w), (.17 * r, .26 * w), (.24 * r, .22 * w), (.42 * r, .30 * w), (.50 * r, .22 * w), (.53 * r, .40 * w), (.555 * r, .80 * w), (.60 * r, .93 * w), (.625 * r, .90 * w)], c, (s, 0, 0), 56)[:3]; h = fbm(M[0], 16., seed)[:, None]; k = step(.62 - .25 * rust, .78 - .25 * rust, h); O.put(M, 'stal', mix(np.array(MAT['stal'][0]) * 1.5, np.array([.15, .055, .022]), k * (rust > 0)))
        for i in range(8): a = i / 8 * 2 * np.pi; O.put(lathe([(0, .302 * w), (.040 * r * 1.6, .302 * w)], c + [0, math.cos(a) * .37 * r, math.sin(a) * .37 * r], (s, 0, 0), 16)[:3], 'czarny')
        for i in range(4): a = i / 4 * 2 * np.pi + .4; O.put(lathe([(0, .40 * w), (.028 * r, .38 * w), (.034 * r, .22 * w)], c + [0, math.cos(a) * .21 * r, math.sin(a) * .21 * r], (s, 0, 0), 6)[:3], 'chrom')
    else:
        O.put(lathe([(0, .84 * w), (.08 * r, .85 * w), (.16 * r, .80 * w), (.20 * r, .72 * w), (.34 * r, .74 * w), (.47 * r, .86 * w), (.56 * r, .95 * w), (.615 * r, .97 * w), (.635 * r, .90 * w)], c, (s, 0, 0), 56)[:3], hub, np.array(MAT[hub][0]) * np.full((9 * 57, 1), .85))
        for i in range(12): a = i / 12 * 2 * np.pi; R = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]]); O.put(rbox(c + R @ [s * .80 * w, .42 * r, 0], (.010, .085 * r, .030 * r), .008, R, 3), 'czarny')


def panel_(O, p0, u, v, nu, nv, t, ribs, mat, seed, dent=.0, rust=0.):
    """Blacha z przetłoczeniami: p0 róg, u i v krawędzie, t grubość."""
    p0, u, v = (np.array(q, float) for q in (p0, u, v)); n = unit(np.cross(u, v)); a, b = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv), indexing='ij'); base = p0 + a[..., None] * u + b[..., None] * v; q = base.reshape(-1, 3); e = np.minimum(np.minimum(a, 1 - a) * np.linalg.norm(u), np.minimum(b, 1 - b) * np.linalg.norm(v)); h = .008 * step(.35, .65, np.abs(np.sin(a * ribs * np.pi))) * step(.02, .05, e) if ribs else 0 * a; h = h + (fbm(q, 5., seed).reshape(a.shape) - .5) * dent * step(0, .06, e)
    for s in (1, -1):
        P = base + n * (s * t / 2 + h)[..., None]; M = faced(grid(P), lambda k: np.tile(n * s, (len(k), 1))); C = np.ones((len(q), 3)) * MAT[mat][0]; B = np.tile(np.asarray(MAT[mat][1], float), (len(q), 1)); w = fbm(q, 8., seed + 4) + .30 * np.exp(-e.ravel() / .035) - 1.02 + .34 * rust; on = (w > 0) & (rust > 0); C *= (.72 + .28 * fbm(q, 3., seed + 6))[:, None]; C[on] = mix(np.array([.055, .020, .010]), np.array([.20, .082, .030]), vn(q, 40., seed)[:, None])[on]; B[on, 0] = 0; B[on, 3] = .92; O.put(M, mat, C, B)
    c = [p0, p0 + u, p0 + u + v, p0 + v]; [O.put(tube(np.linspace(c[i], c[(i + 1) % 4], 6), t * .62, 8), mat) for i in range(4)]


def bed(O, S, rust, seed, cover):
    """Skrzynia półciężarówki z burtami, ramą i światłami; z plandeką na pałąkach albo bez."""
    W = S['W']; z0, z1 = -1.71, .46; O.put(rbox((0, .43, -.60), (.30, .06, 1.10), .015), 'czarny'); [O.put(rbox((s * .33, .52, -.60), (.035, .055, 1.10), .010), 'czarny') for s in (1, -1)]; O.put(rbox((0, .640, (z0 + z1) / 2), (W, .028, (z1 - z0) / 2), .012), 'szary'); O.put(rbox((0, .30, -.98), (.62, .030, .030), .02), 'czarny')
    for s in (1, -1): panel_(O, (s * W, .672, z0), (0, 0, z1 - z0), (0, .285, 0), 90, 14, .016, 9, 'lak', seed + s, .012, rust); [O.put(rbox((s * (W + .012), .700, z), (.010, .040, .022), .006), 'czarny') for z in (-1.4, -.6, .2)]; O.put(rbox((s * .56, .50, z0 - .03), (.105, .058, .022), .012), 'tyl'); O.put(rbox((s * .685, .50, z0 - .03), (.022, .058, .022), .010), 'kier'); O.put(rbox((s * .56, .27, -1.42), (.09, .14, .006), .004), 'guma')
    panel_(O, (-W, .672, z0), (2 * W, 0, 0), (0, .285, 0), 60, 14, .016, 5, 'lak', seed + 5, .014, rust); panel_(O, (-W, .672, z1), (2 * W, 0, 0), (0, .285, 0), 60, 14, .016, 5, 'lak', seed + 6, .010, rust); O.put(rbox((0, .50, z0 - .045), (.168, .083, .006), .004), 'tabl')
    if not cover: # rama za kabiną
        for x in (-W + .05, W - .05): O.put(tube([(x, .68, z1 + .02), (x, 1.70, z1 + .02)], .017), 'blacha')
        [O.put(tube([(-W + .05, yy, z1 + .02), (W - .05, yy, z1 + .02)], .014), 'blacha') for yy in (1.22, 1.46, 1.70)]; return
    nz, na = 110, 90; zz = np.linspace(z0 + .02, z1 - .02, nz); prof = np.array(car.rounded([(-.70, .86), (-.71, 1.62), (-.42, 1.80), (.42, 1.80), (.71, 1.62), (.70, .86)], .16, 8)); i = np.argmin(prof[:, 1] + (prof[:, 0] < 0) * .001); prof = np.roll(prof, -i, 0); prof = prof if prof[1, 1] > prof[0, 1] - .3 and abs(prof[1, 0]) > .5 else np.roll(prof[::-1], 1, 0); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(prof, axis=0), axis=1))]; t = np.linspace(0, L[-1], na); pr = np.c_[np.interp(t, L, prof[:, 0]), np.interp(t, L, prof[:, 1])]
    hoop = np.abs(np.sin((zz - z0) / (z1 - z0) * 4 * np.pi)) ** .8; P = np.stack(np.broadcast_arrays(pr[None, :, 0], pr[None, :, 1], zz[:, None]), -1).copy(); q = P.reshape(-1, 3); top = step(1.0, 1.75, P[..., 1]); w = (fbm(q * [1.4, 2.2, 4.4], 2.2, seed) - .5).reshape(nz, na); cen = np.array([0, 1.15, 0]); o = unit((P - cen) * [1, 1, 0]); P -= o * ((.012 + .040 * top) * hoop[:, None] - .030 * w * (1.2 - top * .6))[..., None]
    M = faced(grid(P), lambda k: (k - cen) * [1, 1, 0]); O.put(M, 'plandeka', np.array(MAT['plandeka'][0]) * (.62 + .75 * fbm(M[0], 2.4, seed + 3))[:, None]); O.put((M[0] - M[1] * .004, -M[1], M[2][:, ::-1]), 'plandeka')
    for z, s in ((zz[0], -1), (zz[-1], 1)): u = np.linspace(0, 1, 26); e = P[0 if s < 0 else -1]; c = np.c_[e[:, 0] * .0, np.full(na, .86)]; G = np.stack([mix(np.c_[e[:, 0], np.minimum(e[:, 1], 9)], np.c_[e[:, 0], np.full(na, .86)], k) for k in u]); X = np.concatenate([G, np.full(G.shape[:2] + (1,), z)], -1); X[..., 2] += s * (.018 * np.sin(X[..., 0] * 21) * np.sin(u * np.pi)[:, None] + .01); O.put(faced(grid(X), lambda k: np.tile([0, 0, float(s)], (len(k), 1))), 'plandeka', np.array(MAT['plandeka'][0]) * (.6 + .7 * fbm(X.reshape(-1, 3), 2.4, seed + 7))[:, None])
    for s in (1, -1): zr = np.linspace(z0 + .05, z1 - .05, 60); O.put(tube(np.c_[np.full(60, s * (.712)), .92 + .055 * np.abs(np.sin(np.arange(60) * np.pi / 6)), zr], .006, 6), 'sznur')


# ── egzemplarze: co trzeci jest poobijany ──
CARS = {
    'taxi': lambda: build(SEDAN, taxi=True, seed=1, dirt=.35), 'taxi2': lambda: build(SEDAN, taxi=True, seed=2, dirt=.9, dents=[(.80, .66, -.62, .34, .050), (-.62, .70, 2.22, .42, .085, (.15, -.05, -1)), (.35, 1.0, 1.75, .40, .020)], nocap=(0, 3), broken=[('head', -1)], rust=.25),
    'sedan': lambda: build(SEDAN, seed=3, dirt=.45), 'sedan2': lambda: build(SEDAN, seed=4, dirt=1., dents=[(.70, .66, 2.20, .55, .130, (-.25, .10, -1)), (.45, .95, 1.90, .50, .050, (0, 1, -.2)), (-.84, .70, .30, .30, .040), (-.3, .80, -2.28, .5, .05, (0, 0, 1))], nocap=(0, 1), broken=[('head', 1), ('tail', -1)], hang=.10, rust=.35, flat=0),
    'hatch': lambda: build(HATCH, seed=5, dirt=.4), 'hatch2': lambda: build(HATCH, seed=6, dirt=1., dents=[(-.74, .62, -.80, .36, .055), (.40, .60, -1.76, .40, .060, (0, 0, 1)), (.2, 1.42, -.5, .35, .022)], nocap=(1, 2), broken=[('tail', 1)], rust=.85, panel=(0, 1, (.30, .305, .30)), sink=.02),
    'van': lambda: build(VAN, seed=7, dirt=.6), 'van2': lambda: build(VAN, seed=8, dirt=1., dents=[(.84, .75, -.55, .50, .060), (.83, .62, .40, .30, .040), (-.55, .80, 2.28, .45, .070, (0, 0, -1)), (-.80, 1.45, -1.9, .5, .035)], broken=[('head', -1)], hang=-.07, rust=.75, flat=3, panel=(1, -1, (.36, .35, .33))),
    'kei': lambda: build(KEI, seed=9, dirt=.6), 'kei2': lambda: build(KEI, seed=10, dirt=1., dents=[(-.45, .72, 1.60, .38, .060, (0, 0, -1)), (.72, .62, .78, .25, .035)], nocap=(1, 2), broken=[('head', -1)], rust=.9, sink=.03), 'keicover': lambda: build(KEI, seed=11, dirt=.8, rust=.4, cover=True)}


if __name__ == '__main__':
    ARG = [a for a in (sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else [])]; bpy.ops.wm.read_factory_settings(use_empty=True); names = ARG or list(CARS); s = bpy.context.scene; import time
    lak = {'taxi': (.018, .16, .085), 'taxi2': (.02, .13, .10), 'sedan': (.03, .032, .036), 'sedan2': (.42, .43, .44), 'hatch': (.36, .022, .018), 'hatch2': (.05, .10, .20), 'van': (.58, .58, .56), 'van2': (.44, .45, .46), 'kei': (.60, .61, .60), 'kei2': (.10, .24, .42), 'keicover': (.12, .26, .40)}
    m = bpy.data.materials.new('m'); m.use_nodes = True; T = m.node_tree; b = T.nodes['Principled BSDF']
    for k, inp in (('c', 'Base Color'), ('me', 'Metallic'), ('ro', 'Roughness'), ('e', 'Emission Color')): n = T.nodes.new('ShaderNodeAttribute'); n.attribute_name = k; T.links.new(n.outputs['Color' if k in 'ce' else 'Fac'], b.inputs[inp])
    b.inputs['Emission Strength'].default_value = 1; b.inputs['Coat Weight'].default_value = .25
    for i, n in enumerate(names):
        t = time.time(); V, F = CARS[n](); F = F[V[F[:, 0], 13] != 21] if os.environ.get('BEZSZYB') else F; print(n, len(V), 'wierzchołków', len(F), 'trójkątów', round(time.time() - t, 1), 's', V[:, :3].min(0).round(3), V[:, :3].max(0).round(3)); me = bpy.data.meshes.new(n); me.from_pydata(V[:, :3].tolist(), [], F.tolist()); me.polygons.foreach_set('use_smooth', [True] * len(F)); me.normals_split_custom_set_from_vertices(V[:, 3:6].tolist()); tint = V[:, 11:12] > .5; gl = V[:, 13] < 22; li = V[:, 13] > 23.5; c = np.where(tint, V[:, 8:11] * np.array(lak[n]), V[:, 8:11]); c[gl] = (.02, .025, .03)
        for k, a in (('c', np.where(li[:, None], 0, c)), ('e', np.where(li[:, None], c, 0))): q = me.attributes.new(k, 'FLOAT_COLOR', 'POINT'); q.data.foreach_set('color', np.c_[a, np.ones(len(V))].astype(np.float32).ravel())
        for k, a in (('me', V[:, 12]), ('ro', V[:, 14])): q = me.attributes.new(k, 'FLOAT', 'POINT'); q.data.foreach_set('value', a.astype(np.float32).ravel())
        me.materials.append(m); o = bpy.data.objects.new(n, me); s.collection.objects.link(o); k = 4 if len(names) > 4 else len(names); o.location = ((i % k) * 4.3, 0, -(i // k) * 5.6); o.rotation_euler = (0, .75 if i % 2 == 0 else math.pi + .75, 0)
    k = min(4, len(names)); rows = (len(names) + 3) // 4; s.render.engine = 'CYCLES'; s.cycles.samples = 40; s.cycles.use_denoising = True; w = bpy.data.worlds.new('w'); s.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.50, .56, .64, 1)
    g = bpy.data.meshes.new('p'); g.from_pydata([(-40, 0, -40), (60, 0, -40), (60, 0, 40), (-40, 0, 40)], [], [(0, 3, 2, 1)]); s.collection.objects.link(bpy.data.objects.new('p', g)); l = bpy.data.lights.new('l', 'SUN'); l.energy = 3; l.angle = .15; o = bpy.data.objects.new('l', l); o.rotation_euler = (-.8, .5, 0); s.collection.objects.link(o); c = bpy.data.cameras.new('c'); c.lens = 62; o = bpy.data.objects.new('c', c); from mathutils import Vector, Matrix
    at, to = Vector((k * 2.15 - 2.1, 2.4 + 2.2 * (rows > 1), 6.2 + k * 2.2 + rows * 1.5)), Vector((k * 2.15 - 2.15, .55, -2.2 * (rows - 1))); z = (at - to).normalized(); x = Vector((0, 1, 0)).cross(z).normalized(); y = z.cross(x); o.matrix_world = Matrix(((x.x, y.x, z.x, at.x), (x.y, y.y, z.y, at.y), (x.z, y.z, z.z, at.z), (0, 0, 0, 1))); s.collection.objects.link(o); s.camera = o; s.render.resolution_x = 1800; s.render.resolution_y = 1100; s.render.filepath = 'C:/UE5/DriftApex/Saved/Bench/auta.png'; bpy.ops.render.render(write_still=True)
