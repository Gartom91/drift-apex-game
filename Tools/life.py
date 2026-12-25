# Życie w terenie: ptaki, motyle, sarny, lisy i biegacze pustynne (kule suchych gałązek). Wszystko powstaje z obliczeń, nic nie jest pobierane.
# "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/life.py [-- podgląd]  →  Intermediate/Export/life.dax
# Układ silnika: x do przodu, y w prawo, z w górę, cm. Uv1.x mówi materiałowi (Shaders/Life.ush), czym porusza: skrzydło -1..1 wzdłuż rozpiętości; noga 1–4; 5 szyja i głowa; 6 ogon; 0 tułów. Uv1.y to waga 0–1.
import bpy, json, math, os, struct, sys, time, numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(ROOT); OUT = []
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9); sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((np.asarray(x, float) - a) / (b - a), 0, 1))
def normals(P, F):
    n = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); N = np.zeros_like(P); [np.add.at(N, F[:, j], n) for j in range(3)]; return unit(N)
def noise(p, seed):
    i = np.floor(p).astype(np.int64); f = p - i; f = f * f * (3 - 2 * f); h = lambda a, b, c: np.modf(np.abs(np.sin((a * 127.1 + b * 311.7 + c * 74.7 + seed * 19.19) % 6283.18) * 43758.5453))[0]; r = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1): r = r + h(i[:, 0] + a, i[:, 1] + b, i[:, 2] + c) * np.where(a, f[:, 0], 1 - f[:, 0]) * np.where(b, f[:, 1], 1 - f[:, 1]) * np.where(c, f[:, 2], 1 - f[:, 2])
    return r * 2 - 1
class Mesh:
    def __init__(s): s.P, s.N, s.U, s.V, s.C, s.F, s.n = [], [], [], [], [], [], 0
    def add(s, P, F, uv, bone, col, N=None):
        P = np.asarray(P, float); F = np.asarray(F); n = len(P); s.P.append(P); s.N.append(normals(P, F) if N is None else N); s.U.append(np.broadcast_to(np.asarray(uv, float), (n, 2))); s.V.append(np.broadcast_to(np.asarray(bone, float), (n, 2))); s.C.append(np.broadcast_to(np.asarray(col, float), (n, 3))); s.F.append(F + s.n); s.n += n; return s
    def tube(s, L, bone=(0, 0), col=(.5, .5, .5), k=10, cap=True):
        """Obły kształt wzdłuż łamanej; L: (x, y, z, promień w poziomie, promień w pionie)."""
        L = np.asarray(L, float); T = unit(np.gradient(L[:, :3], axis=0)); P, U = [], []
        for i, q in enumerate(L):
            t = T[i]; a = unit(np.cross(t, [0, 0, 1.]) if abs(t[2]) < .95 else np.cross(t, [1., 0, 0])); b = np.cross(a, t)
            for j in range(k): w = 2 * math.pi * j / k; P.append(q[:3] + a * math.cos(w) * q[3] + b * math.sin(w) * q[4]); U.append([j / k, i / (len(L) - 1)])
        F = [[i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k] for i in range(len(L) - 1) for j in range(k)] + [[i * k + j, (i + 1) * k + (j + 1) % k, (i + 1) * k + j] for i in range(len(L) - 1) for j in range(k)]
        if cap: n = len(P); P += [L[0, :3], L[-1, :3]]; U += [[.5, 0], [.5, 1]]; F += [[n, (j + 1) % k, j] for j in range(k)] + [[n + 1, (len(L) - 1) * k + j, (len(L) - 1) * k + (j + 1) % k] for j in range(k)]
        P = np.array(P); F = np.array(F); c = P[F].mean(1); d = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); mid = L[:, :3][np.argmin(((c[:, None] - L[None, :, :3]) ** 2).sum(-1), 1)]
        if np.sum(d * (c - mid)) < 0: F = F[:, ::-1]
        col = np.asarray(col(P) if callable(col) else col, float); bone = np.asarray(bone(P) if callable(bone) else bone, float); return s.add(P, F, np.array(U), bone, col)
    def sheet(s, G, uv, bone, col):
        """Siatka punktów (n, m, 3), widoczna z obu stron: druga strona ma własne normalne."""
        n, m = G.shape[:2]; I = np.arange(n * m).reshape(n, m); a, b, c, d = I[:-1, :-1].ravel(), I[1:, :-1].ravel(), I[1:, 1:].ravel(), I[:-1, 1:].ravel(); F = np.r_[np.c_[a, b, c], np.c_[a, c, d]]; P = G.reshape(-1, 3); R = lambda x: np.asarray(x, float).reshape(-1, np.shape(x)[-1])
        s.add(P, F, R(uv), R(bone), R(col)); return s.add(P, F[:, ::-1], R(uv), R(bone), R(col))
    def done(s, name, mat):
        P, N, U, V, C, F = [np.concatenate(x) for x in (s.P, s.N, s.U, s.V, s.C, s.F)]; OUT.append((name, mat, P, N, U, V, C, F[:, ::-1])); print(f'{name}: {len(F)} trójkątów, {np.ptp(P, 0).round(1)} cm')
def bird(name, k):
    """Ptak w locie: skrzydła rozłożone, każde pióro lotki osobno; k: wymiary i barwy gatunku."""
    M = Mesh(); L, W, back, belly, B = k['len'], k['span'] / 2, np.array(k['back']), np.array(k['belly']), k['body']; hue = lambda P: np.where((P[:, 2:3] < 0), belly, back) * (1 + .12 * noise(P * .9, 3))[:, None]
    X = L * np.array([.50, .455, .40, .32, .22, .08, -.08, -.22, -.32]); r = B * np.array([.10, .42, .56, .60, .86, 1.0, .92, .60, .22]); z = B * np.array([.10, .16, .22, .18, .06, 0, 0, .06, .10]); M.tube(np.c_[X, X * 0, z, r, r * .95], (0, 0), hue, 12)
    M.tube([(L * .49, 0, B * .10, B * .20, B * .24), (L * .55, 0, B * .06, B * .13, B * .15), (L * .60, 0, -B * .02, B * .03, B * .04)], (0, 0), k['beak'], 6)
    for sg in (-1, 1): M.tube([(L * .425, sg * B * .40, B * .34, .01, .01), (L * .425, sg * B * .50, B * .36, B * .10, B * .10), (L * .425, sg * B * .56, B * .37, .01, .01)], (0, 0), (.01, .01, .01), 6)
    for j in np.linspace(-1, 1, k['tailn']): # ogon: wachlarz sterówek
        a = j * k['fan']; d = np.array([-math.cos(a), math.sin(a), 0]); q = np.array([-d[1], d[0], 0]); o = np.array([-L * .27, 0, B * .08]); t = np.linspace(0, 1, 5)[:, None]; w = k['tail'] * (.10 + .10 * np.sin(np.linspace(.3, 2.6, 5)))[:, None]; e = lambda s: o + d * t * k['tail'] * (1 - .10 * abs(j)) + q * w * s + np.array([0, 0, .12 * j * j - .02 * s])
        G = np.stack([e(-1), e(0) + [0, 0, .08], e(1)], 1); M.sheet(G, np.stack([np.repeat(t, 3, 1), np.broadcast_to([0, .5, 1], (5, 3))], -1), np.zeros((5, 3, 2)), np.broadcast_to(back * .85, (5, 3, 3)) * (1 - .25 * (np.repeat(t, 3, 1) > .86))[..., None])
    for sg in (-1, 1):
        # ramię: grubsza część z pokrywami
        n = 11; t = np.linspace(0, 1, n); ch = k['chord'] * (1.12 - .10 * t - .10 * t ** 3); lead = L * .20 + k['chord'] * (.22 * np.sin(t * math.pi * .9) - .18 * t ** 2); y = B * .5 + t * W * .62; c = np.linspace(0, 1, 6); G = np.zeros((n, 6, 3)); G[..., 0] = lead[:, None] - ch[:, None] * c; G[..., 1] = sg * y[:, None]; G[..., 2] = B * .22 + k['chord'] * (.10 * np.sin(math.pi * np.sqrt(c)) * (1 - .5 * t[:, None])) + .02 * W * t[:, None]
        s = sg * (y / (B * .5 + W)); uv = np.stack([np.broadcast_to(c, (n, 6)), np.repeat(t[:, None], 6, 1)], -1); bone = np.stack([np.repeat(s[:, None], 6, 1), np.ones((n, 6))], -1); bar = 1 - .30 * (np.sin(c * 9 + 1) > .4); M.sheet(G, uv, bone, (back * .95)[None, None] * (bar[None, :, None] if k['bars'] else np.ones((1, 6, 1))) * np.ones((n, 6, 3)))
        # lotki: od tylnej krawędzi do rozczapierzonego czubka
        m = k['prim']
        for i in range(m):
            f = i / (m - 1); a = math.radians(86 - 76 * f ** .75); root = np.array([lead[-1] - ch[-1] * (.50 - .46 * f), sg * (y[-1] - W * .07 * (1 - f)), G[-1, 0, 2]]); ln = (ch[-1] * .56 * (1 - f ** .8) + W * .40 * (f ** .8) * (1 - .22 * max(0, f - .72) / .28)) * k['tip']; d = np.array([-math.sin(a), sg * math.cos(a), .10 * f]); d = d / np.linalg.norm(d); q = unit(np.cross(d, [0, 0, 1.])); u = np.linspace(0, 1, 6)[:, None]; w = ln * (.11 + .05 * np.sin(np.linspace(.2, 2.9, 6)))[:, None] * k['wide']; e = lambda g: root + d * u * ln + q * w * g + np.array([0, 0, 1.]) * (u ** 2 * ln * .10 + g * .05 + i * .03)
            G2 = np.stack([e(-1), e(0) + [0, 0, .06], e(1)], 1); s2 = np.clip(np.abs(G2[..., 1]) / (B * .5 + W), 0, 1.1) * sg; M.sheet(G2, np.stack([np.repeat(u, 3, 1), np.broadcast_to([0, .5, 1], (6, 3))], -1), np.stack([s2, np.ones_like(s2)], -1), np.broadcast_to(back * (.72 if not k['bars'] else .8), (6, 3, 3)) * (1 - .35 * (np.repeat(u, 3, 1) > .7))[..., None])
    M.done(name, 'life_bird')
def sitting(name, k):
    """Ten sam ptak na ziemi: złożone skrzydła, nogi, tułów uniesiony."""
    M = Mesh(); L, back, belly, B = k['len'], np.array(k['back']), np.array(k['belly']), k['body'] * 1.08; hue = lambda P: np.where((P[:, 2:3] < h0 + P[:, 0:1] * .55), belly, back) * (1 + .12 * noise(P * .9, 3))[:, None]; h0 = B * 2.1; A = math.radians(k['up']); R = lambda x, z: (x * math.cos(A) - z * math.sin(A), x * math.sin(A) + z * math.cos(A) + h0)
    X = L * np.array([-.34, -.24, -.10, .06, .18, .27]); r = B * np.array([.20, .62, .98, 1.02, .82, .60]); S = [(*R(x, 0), q) for x, q in zip(X, r)]; top = S[-1]; S += [(top[0] + B * .35, top[1] + B * .62, B * .60), (top[0] + B * .78, top[1] + B * .86, B * .52), (top[0] + B * 1.18, top[1] + B * .82, B * .26)]; M.tube([(x, 0, z, q, q) for x, z, q in S], (0, 0), hue, 12); hx, hz = S[-1][0], S[-1][1]
    M.tube([(hx - B * .1, 0, hz, B * .20, B * .22), (hx + B * .35, 0, hz - B * .06, B * .13, B * .14), (hx + B * .8, 0, hz - B * .20, B * .03, B * .03)], (0, 0), k['beak'], 6)
    for sg in (-1, 1):
        M.tube([(hx - B * .42, sg * B * .36, hz + B * .16, .01, .01), (hx - B * .42, sg * B * .47, hz + B * .17, B * .09, B * .09), (hx - B * .42, sg * B * .53, hz + B * .17, .01, .01)], (0, 0), (.01, .01, .01), 6)
        t = np.linspace(0, 1, 8); c = np.linspace(-1, 1, 5); G = np.zeros((8, 5, 3))
        for i, q in enumerate(t):
            x, z = R(L * (.20 - .62 * q), B * (.25 + .10 * q)); w = B * .62 * math.sin(math.pi * min(1, (q * .82 + .12))) ** .7; G[i, :, 0] = x - c * w * .35; G[i, :, 1] = sg * (B * 1.0 * math.sqrt(max(.03, 1 - (q * .85) ** 2)) + B * .06 - np.abs(c) * B * .10); G[i, :, 2] = z + c * w
        M.sheet(G, np.stack(np.meshgrid(t, (c + 1) / 2, indexing='ij'), -1), np.zeros((8, 5, 2)), np.broadcast_to(back * .82, (8, 5, 3)) * (1 - .22 * (np.sin(t * 22) > .55))[:, None, None]); y = sg * B * .42; M.tube([(-B * .05, y, h0 - B * .7, B * .10, B * .10), (B * .10, y, B * .55, B * .055, B * .055), (B * .02, y, B * .10, B * .05, B * .05)], (0, 0), k['leg'], 6)
        for a in (-.45, 0, .45): M.tube([(0, y, B * .08, B * .05, B * .05), (B * .62 * math.cos(a), y + B * .62 * math.sin(a), B * .04, B * .03, B * .03)], (0, 0), k['leg'], 5)
    t = np.linspace(0, 1, 5)[:, None]; a, b = R(-L * .26, B * .1), R(-L * .30 - k['tail'] * .95, B * .02); c = np.array([-1, 0, 1.]); G = np.zeros((5, 3, 3)); G[..., 0] = a[0] + (b[0] - a[0]) * t; G[..., 2] = a[1] + (b[1] - a[1]) * t + .1; G[..., 1] = c * k['tail'] * (.16 + .12 * t); M.sheet(G, np.stack([np.repeat(t, 3, 1), np.broadcast_to([0, .5, 1], (5, 3))], -1), np.zeros((5, 3, 2)), np.broadcast_to(back * .8, (5, 3, 3))); M.done(name, 'life_bird')
def butterfly():
    M = Mesh(); M.tube([(1.5, 0, 0, .10, .10), (1.2, 0, 0, .22, .22), (.5, 0, 0, .30, .30), (-.5, 0, 0, .22, .22), (-1.8, 0, 0, .06, .06)], (0, 0), (.03, .025, .02), 6)
    for sg in (-1, 1):
        for sh, (cx, cy, rx, ry, rot, z) in enumerate(((.9, 1.75, 1.15, 1.85, -.42, .04), (-.75, 1.30, 1.05, 1.35, .45, 0))): # przednie i tylne skrzydło
            r, a = np.meshgrid(np.linspace(0, 1, 5), np.linspace(0, 2 * math.pi, 25), indexing='ij'); wob = 1 + .05 * np.cos(a * 7); x, y = r * rx * np.cos(a) * wob, r * ry * np.sin(a) * wob * (1 + .12 * np.cos(a)); G = np.stack([cx + x * math.cos(rot) - y * math.sin(rot), sg * np.maximum(.05, cy + x * math.sin(rot) + y * math.cos(rot)), np.full_like(x, z)], -1); M.sheet(G, np.stack([r, a / 6.2832], -1), np.stack([np.full_like(r, sg), np.ones_like(r)], -1), np.broadcast_to([1., 1, 1], G.shape) * np.where(r > .84, .06, 1)[..., None])
    M.done('butterfly', 'life_wing')
def weed():
    """Biegacz pustynny: luźna kula z powyginanych suchych gałązek."""
    M = Mesh(); g = np.random.default_rng(5)
    for i in range(150):
        d = unit(g.normal(0, 1, 3)); s = unit(np.cross(d, g.normal(0, 1, 3))); R = 34 * g.uniform(.72, 1.05); p = d * g.uniform(2, 16); L = []; n = 9
        for j in range(n): q = j / (n - 1); a = q * g.uniform(1.3, 2.4) if j == 0 else a0 * q; a0 = g.uniform(1.4, 2.5) if j == 0 else a0; v = d * math.cos(a0 * q) + s * math.sin(a0 * q); L.append((*(p * (1 - q) + v * R * sm(0, .55, q) + g.normal(0, .9, 3)), (.42 - .30 * q), (.42 - .30 * q)))
        M.tube(L, (0, 0), np.array([.36, .26, .15]) * g.uniform(.65, 1.25), 4)
    M.done('weed', 'life_twig')
LEG = {1: [(33, -9, 70, 8.0), (30, -9, 58, 5.6), (32, -9, 40, 3.1), (31, -9, 24, 2.3), (31, -9, 9, 2.0), (34, -9, 2.2, 2.7)], 3: [(-42, -9, 72, 13.), (-33, -10, 58, 8.5), (-46, -9, 40, 4.0), (-51, -9, 33, 3.0), (-47, -9, 20, 2.3), (-46, -9, 9, 2.0), (-43, -9, 2.2, 2.7)]}
def beast(name, body, neck, head, tail, ears, legk, paint, antler=False, tris=9000):
    """Czworonóg: kapsuły wzdłuż kości stopione w jedną skórę, a potem przypisane do kości według odległości."""
    LG = {q: [(x, y * (1 if q in (1, 3) else -1), z, r * legk) for x, y, z, r in LEG[1 if q < 3 else 3]] for q in (1, 2, 3, 4)}; S = [(body, 0), (neck + head, 5), (tail, 6)] + [(LG[q], q) for q in LG]; V, F = [], []
    for L, _ in S:
        for a, b in zip(L[:-1], L[1:]):
            A, B = np.array(a[:3], float), np.array(b[:3], float); n = max(2, int(np.linalg.norm(B - A) / (min(a[3], b[3]) * .45)) + 1)
            for t in np.linspace(0, 1, n):
                c = A + (B - A) * t; r = a[3] + (b[3] - a[3]) * t; k = len(V); u, v = 14, 8; fy = .80 if L is body else 1
                for i in range(v + 1):
                    for j in range(u): w, h = 2 * math.pi * j / u, math.pi * i / v; V.append(c + r * np.array([math.sin(h) * math.cos(w), math.sin(h) * math.sin(w) * fy, math.cos(h)]))
                F += [[k + i * u + j, k + (i + 1) * u + j, k + (i + 1) * u + (j + 1) % u, k + i * u + (j + 1) % u] for i in range(v) for j in range(u)]
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in V], [], F); ob = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(ob); m = ob.modifiers.new('r', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = .95; m = ob.modifiers.new('s', 'SMOOTH'); m.factor = .5; m.iterations = 7; m = ob.modifiers.new('t', 'TRIANGULATE'); m = ob.modifiers.new('d', 'DECIMATE'); ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()); q = ev.to_mesh(); n0 = len(q.polygons); ev.to_mesh_clear(); m.ratio = min(1, tris / n0); bpy.context.view_layer.update(); q = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); P = np.array([v.co for v in q.vertices]); T = np.array([list(p.vertices) for p in q.polygons if len(p.vertices) == 3])
    def far(L):
        best = np.full(len(P), 1e9)
        for a, b in zip(L[:-1], L[1:]): A, B = np.array(a[:3], float), np.array(b[:3], float); t = np.clip(((P - A) @ (B - A)) / np.sum((B - A) ** 2), 0, 1); best = np.minimum(best, np.linalg.norm(P - A - t[:, None] * (B - A), axis=1) - (a[3] + (b[3] - a[3]) * t))
        return best
    D = np.stack([far(L) for L, _ in S], 1); who = np.array([b for _, b in S])[np.argmin(D, 1)]; W = np.zeros(len(P))
    # noga powyżej łokcia i kolana wtapia się w tułów, szyja w łopatki
    leg = (P[:, 2] < 66) & (np.abs(P[:, 0]) > 8) & (who != 6) & ((who != 0) | (P[:, 2] < 56)); front = P[:, 0] > 0; who = np.where(leg, np.where(front, np.where(P[:, 1] < 0, 1, 2), np.where(P[:, 1] < 0, 3, 4)), np.where(np.isin(who, (1, 2, 3, 4)), np.where(P[:, 1] < 0, np.where(front, 1, 3), np.where(front, 2, 4)), who)); W = np.where(np.isin(who, (1, 2, 3, 4)), 1 - sm(52, 76, P[:, 2]), W); nk = np.array(neck[0][:3]); nd = unit(np.array(neck[-1][:3]) - nk); W = np.where(who == 5, sm(-4, 26, (P - nk) @ nd), W); W = np.where(who == 6, 1, W)
    M = Mesh(); N = normals(P, T); C = paint(P, who, N); M.add(P, T, np.c_[P[:, 0], P[:, 2]] / 100, np.c_[who, W], C, N); hd = np.array(head[0][:3])
    for sg in (-1, 1):
        o, d, w = np.array(ears[0], float) * [1, sg, 1], unit(np.array(ears[1], float) * [1, sg, 1]), ears[3]; q = unit(np.cross(d, [1., 0, 0])) ; t = np.linspace(0, 1, 7)[:, None]; f = w * np.sin(np.linspace(.35, 3.05, 7))[:, None]; G = np.stack([o + d * t * ears[2] - q * f + [1.2, 0, 0] * (f / w), o + d * t * ears[2] - [.8, 0, 0], o + d * t * ears[2] + q * f + [1.2, 0, 0] * (f / w)], 1); M.sheet(G, np.zeros((7, 3, 2)), np.broadcast_to([5., 1], (7, 3, 2)), np.broadcast_to(ears[4], (7, 3, 3)))
        e = np.array(head[1][:3]) + [1.5, sg * (head[1][3] * .92), 1.6]; M.tube([(e[0], e[1] - sg * .6, e[2], .2, .2), (e[0], e[1], e[2], 1.05, 1.0), (e[0], e[1] + sg * .35, e[2], .3, .3)], (5, 1), (.012, .010, .008), 7)
        if antler: a = np.array(head[0][:3]) + [2, sg * 3.2, 5]; M.tube([(*a, 1.0, 1.0), (*(a + [-3, sg * 3, 9]), .8, .8), (*(a + [1, sg * 6, 19]), .55, .55), (*(a + [5, sg * 6, 26]), .15, .15)], (5, 2), (.30, .22, .14), 6); M.tube([(*(a + [-2.6, sg * 3.2, 10]), .6, .6), (*(a + [4, sg * 3.6, 15]), .12, .12)], (5, 2), (.32, .24, .16), 5)
    M.done(name, 'life_fur'); bpy.data.objects.remove(ob)
def deer(P, who, N):
    b = np.array([.30, .165, .075]); C = np.tile(b, (len(P), 1)) * (1 + .16 * noise(P * .09, 1) + .10 * noise(P * .5, 2))[:, None]; mix = lambda C, c, w: C + (np.asarray(c) - C) * np.clip(w, 0, 1)[:, None]
    C = mix(C, [.17, .09, .045], sm(88, 97, P[:, 2]) * (who == 0) * .7); C = mix(C, [.55, .43, .30], sm(68, 58, P[:, 2]) * (who == 0)); C = mix(C, [.72, .66, .56], sm(-53, -60, P[:, 0]) * sm(60, 70, P[:, 2]) * (np.abs(P[:, 1]) < 11)); C = mix(C, [.16, .10, .065], sm(34, 8, P[:, 2]) * np.isin(who, (1, 2, 3, 4)) * .75); C = mix(C, [.02, .016, .012], sm(4.6, 3.4, P[:, 2])); h = who == 5; C = mix(C, [.62, .52, .40], h * sm(.2, -.7, N[:, 2]) * .8); C = mix(C, [.03, .022, .018], h * sm(93, 98, P[:, 0])); C = mix(C, [.75, .70, .62], (who == 6) * 1. * sm(.3, -.4, N[:, 2])); return np.clip(C, 0, 1)
def fox(P, who, N):
    b = np.array([.46, .17, .035]); C = np.tile(b, (len(P), 1)) * (1 + .18 * noise(P * .10, 5) + .12 * noise(P * .6, 6))[:, None]; mix = lambda C, c, w: C + (np.asarray(c) - C) * np.clip(w, 0, 1)[:, None]
    C = mix(C, [.70, .64, .56], sm(66, 57, P[:, 2]) * (who == 0) * .8); C = mix(C, [.025, .018, .014], sm(46, 26, P[:, 2]) * np.isin(who, (1, 2, 3, 4))); h = who == 5; C = mix(C, [.76, .72, .66], h * sm(.25, -.5, N[:, 2])); C = mix(C, [.015, .012, .010], h * sm(101, 104, P[:, 0])); C = mix(C, [.80, .76, .70], (who == 6) * sm(-128, -138, P[:, 0])); return np.clip(C, 0, 1)
def main():
    t0 = time.time(); crow = dict(len=44, span=92, body=5.2, chord=17, tail=17, fan=.42, tailn=7, prim=9, tip=1.15, wide=1.1, bars=False, up=26, back=(.022, .023, .028), belly=(.020, .020, .024), beak=(.018, .017, .017), leg=(.02, .02, .02)); finch = dict(len=15, span=25, body=2.5, chord=5.4, tail=6.2, fan=.30, tailn=5, prim=8, tip=1.0, wide=1.25, bars=True, up=34, back=(.24, .15, .085), belly=(.52, .44, .33), beak=(.12, .09, .06), leg=(.25, .15, .10)); hawk = dict(len=52, span=122, body=6.6, chord=26, tail=22, fan=.62, tailn=9, prim=9, tip=1.05, wide=1.35, bars=True, up=60, back=(.16, .095, .05), belly=(.50, .40, .28), beak=(.10, .08, .05), leg=(.4, .3, .05))
    bpy.ops.wm.read_factory_settings(use_empty=True); bird('crow', crow); sitting('crow_sit', crow); bird('finch', finch); sitting('finch_sit', finch); bird('hawk', hawk); butterfly(); weed()
    beast('deer', [(-52, 0, 76, 13), (-40, 0, 79, 17.5), (-18, 0, 80, 17), (6, 0, 77, 19), (24, 0, 76, 19), (36, 0, 80, 15)], [(36, 0, 84, 13), (48, 0, 98, 9.4), (58, 0, 112, 7.4)], [(63, 0, 120, 7.2), (71, 0, 122, 7.2), (82, 0, 118, 5.0), (93, 0, 113, 3.5), (97, 0, 111.5, 2.9)], [(-58, 0, 84, 4.0), (-65, 0, 78, 3.4), (-68, 0, 70, 1.8)], [(62, 5.0, 125), (-.35, .75, .55), 15, 4.2, (.26, .16, .09)], 1.0, deer, True)
    beast('fox', [(-50, 0, 73, 13), (-38, 0, 75, 16), (-18, 0, 76, 15.5), (6, 0, 74, 17), (24, 0, 74, 17.5), (38, 0, 78, 15)], [(38, 0, 80, 14), (50, 0, 88, 12.5), (58, 0, 95, 11.5)], [(64, 0, 100, 11.5), (74, 0, 101, 11), (86, 0, 95, 6.6), (98, 0, 91, 4.0), (104, 0, 89.5, 2.9)], [(-58, 0, 72, 6), (-76, 0, 64, 10), (-100, 0, 54, 13.5), (-122, 0, 46, 12), (-142, 0, 42, 4)], [(64, 7.0, 108), (-.10, .35, .93), 20, 7.5, (.05, .03, .02)], 1.25, fox)
    blob, head, at = [], {'meshes': []}, 0
    def put(a): nonlocal at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
    g = lambda x: np.asarray(x).astype(np.float32)
    for name, mat, P, N, U, V, C, F in OUT: head['meshes'].append({'name': name, 'mat': mat, 'v': len(P), 'i': int(F.size), 'pos': put(g(P)), 'nor': put(g(N)), 'uv': [put(g(U)), put(g(V))], 'col': put(np.c_[np.round(np.sqrt(np.clip(C, 0, 1)) * 255), np.full(len(C), 255)].astype(np.uint8)), 'idx': put(F.astype(np.uint32).ravel())})
    os.makedirs('Intermediate/Export', exist_ok=True); j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open('Intermediate/Export/life.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob)); print(f'{at / 1e6:.2f} MB, {time.time() - t0:.1f} s')
    if 'podglad' in sys.argv: view()
def view():
    """Podgląd wszystkich siatek na jednym zdjęciu."""
    x = 0; S = bpy.context.scene; mat = bpy.data.materials.new('v'); mat.use_nodes = True; nt = mat.node_tree; a = nt.nodes.new('ShaderNodeVertexColor'); a.layer_name = 'c'; nt.links.new(a.outputs[0], nt.nodes['Principled BSDF'].inputs[0]); nt.nodes['Principled BSDF'].inputs['Roughness'].default_value = .7
    for name, _, P, N, U, V, C, F in OUT:
        k = 100 / np.ptp(P, 0).max(); me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in P * k * [1, -1, 1]], [], [tuple(int(q) for q in f) for f in F]); c = me.color_attributes.new('c', 'FLOAT_COLOR', 'POINT'); c.data.foreach_set('color', np.c_[C, np.ones(len(C))].astype(np.float32).ravel()); me.materials.append(mat); o = bpy.data.objects.new(name, me); S.collection.objects.link(o); i = len([1 for q in S.objects if q.type == 'MESH']) - 1; o.location = ((i % 5) * 125, -(i // 5) * 40, -(i // 5) * 120); o.rotation_euler = (0 if name in ('crow', 'finch', 'hawk', 'butterfly') else 0, 0, math.radians(60)); 
        if name in ('crow', 'finch', 'hawk', 'butterfly'): o.rotation_euler = (math.radians(50), 0, math.radians(60))
    s = bpy.data.lights.new('s', 'SUN'); s.energy = 4; o = bpy.data.objects.new('s', s); o.rotation_euler = (.6, .3, .4); S.collection.objects.link(o); S.world = bpy.data.worlds.new('w'); S.world.use_nodes = True; S.world.node_tree.nodes['Background'].inputs[0].default_value = (.55, .62, .7, 1); c = bpy.data.cameras.new('c'); c.type = 'ORTHO'; c.ortho_scale = 640; c.clip_end = 5000; o = bpy.data.objects.new('c', c); o.location = (250, -900, 20); o.rotation_euler = (math.radians(88), 0, 0); S.collection.objects.link(o); S.camera = o; S.render.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE_NEXT'; S.render.resolution_x, S.render.resolution_y = 2200, 1000; S.view_settings.view_transform = 'Standard'; S.render.filepath = ROOT.replace('\\', '/') + '/Saved/Bench/zycie.png'; bpy.ops.render.render(write_still=True)
if __name__ == '__main__': main()
