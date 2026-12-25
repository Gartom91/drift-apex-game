# Przechodnie w Neonie: ciało i głowa z szablonu człowieka dostarczonego z silnikiem (Intermediate/Export/cialo.*, glowa.*, -run=DriftBody), ubrania, włosy, parasole i torby z tego pliku.
# "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/ludzie.py [-- podgląd]  →  Intermediate/Export/ludzie.dax
# Układ źródła: x lewa strona, y przód, z góra, cm. Kanały: uv1 = (biodro ze znakiem strony, kolano), uv2 = (stopa, ramię ze znakiem strony), alfa = rodzaj materiału / 10.
import bpy, json, math, os, struct, sys, time
import numpy as np
E = 'C:/UE5/DriftApex/Intermediate/Export/'; unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9); sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); mix = lambda a, b, t: a + (b - a) * t
COAT, SKIN, HAIR, LEATHER, CLOTH, EYE, STEEL, CANOPY = range(8)
def noise(p, s=0):
    p = np.asarray(p, float) + s * 17.31; i = np.floor(p).astype(np.int64); f = p - i; f = f * f * (3 - 2 * f); r = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1): h = ((i[..., 0] + a) * 73856093 ^ (i[..., 1] + b) * 19349663 ^ (i[..., 2] + c) * 83492791) & 0xffffff; h = (h * 1103515245 + 12345) & 0x7fffffff; r = r + ((h >> 8) % 4096) / 4095 * (f[..., 0] if a else 1 - f[..., 0]) * (f[..., 1] if b else 1 - f[..., 1]) * (f[..., 2] if c else 1 - f[..., 2])
    return r * 2 - 1
class Skin:
    def __init__(s, n):
        J = json.load(open(E + n + '.json')); D = np.fromfile(E + n + '.bin', np.float32); v, i = J['v'], J['i']; A = D[:v * 8].reshape(v, 8).astype(float); s.P, s.N, s.U = A[:, :3], A[:, 3:6], A[:, 6:8]; W = D[v * 8:v * 16].reshape(v, 8); s.w = W[:, 4:] / np.maximum(W[:, 4:].sum(1, keepdims=True), 1e-6); s.b = W[:, :4].astype(int); s.F = D[v * 16:v * 16 + i].astype(int).reshape(-1, 3)
        s.names = [b[0] for b in J['bones']]; s.par = [b[1] for b in J['bones']]; s.J = np.array([b[2:] for b in J['bones']], float); s.sec = J['sections']
    def pose(s, R):
        """Obroty kości w układzie ciała (nazwa → macierz), każdy razem z całą resztą łańcucha."""
        n = len(s.names); M = np.zeros((n, 3, 3)); T = np.zeros((n, 3))
        for i in range(n): p = s.par[i]; q = R.get(s.names[i], np.eye(3)); M[i] = (M[p] if p >= 0 else np.eye(3)) @ q; T[i] = (M[p] @ (s.J[i] - s.J[p]) + T[p]) if p >= 0 else s.J[i]
        P = np.zeros_like(s.P); N = np.zeros_like(s.N)
        for k in range(4): m, w = M[s.b[:, k]], s.w[:, k:k + 1]; P += w * (np.einsum('nij,nj->ni', m, s.P - s.J[s.b[:, k]]) + T[s.b[:, k]]); N += w * np.einsum('nij,nj->ni', m, s.N)
        return P, unit(N), T, M
    def group(s, *keys):
        """Suma wag kości, których nazwa albo któryś przodek zaczyna się od podanych słów."""
        own = np.zeros(len(s.names), bool)
        for i, n in enumerate(s.names): own[i] = any(n.startswith(k) for k in keys) or (s.par[i] >= 0 and own[s.par[i]])
        return (s.w * own[s.b]).sum(1)
def rot(ax, a): a = math.radians(a); x, y, z = unit(np.array(ax, float)); c, q = math.cos(a), math.sin(a); return np.array([[c + x * x * (1 - c), x * y * (1 - c) - z * q, x * z * (1 - c) + y * q], [y * x * (1 - c) + z * q, c + y * y * (1 - c), y * z * (1 - c) - x * q], [z * x * (1 - c) - y * q, z * y * (1 - c) + x * q, c + z * z * (1 - c)]])
def normals(P, F): n = np.zeros_like(P); f = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); [np.add.at(n, F[:, k], f) for k in range(3)]; return unit(n)
def smooth(P, F, k, a=.5):
    e = np.unique(np.sort(np.r_[F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]], 1), axis=0); d = np.zeros(len(P)); np.add.at(d, e[:, 0], 1); np.add.at(d, e[:, 1], 1)
    for _ in range(k): q = np.zeros_like(P); np.add.at(q, e[:, 0], P[e[:, 1]]); np.add.at(q, e[:, 1], P[e[:, 0]]); P = P + a * (q / np.maximum(d, 1)[:, None] - P)
    return P
def weld(P, F): k = np.round(P * 500).astype(np.int64); _, first, inv = np.unique(k, axis=0, return_index=True, return_inverse=True); inv = inv.reshape(-1); G = inv[F]; ok = (G[:, 0] != G[:, 1]) & (G[:, 1] != G[:, 2]) & (G[:, 0] != G[:, 2]); return P[first], G[ok], first
def less(P, F, n):
    """Mniej trójkątów z zachowaniem kształtu."""
    if len(F) <= n: return P, F
    me = bpy.data.meshes.new('d'); me.from_pydata(P.tolist(), [], F.tolist()); o = bpy.data.objects.new('d', me); bpy.context.collection.objects.link(o); m = o.modifiers.new('d', 'DECIMATE'); m.ratio = n / len(F); q = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); A = np.array([v.co for v in q.vertices]); q.calc_loop_triangles(); G = np.array([t.vertices for t in q.loop_triangles]); bpy.data.objects.remove(o); return A, G
class Man:
    def __init__(s): s.L = []
    def add(s, P, F, c, kind, hip=0, knee=0, foot=0, arm=0, N=None, out=None):
        P = np.asarray(P, float); F = np.asarray(F).reshape(-1, 3); n = len(P); full = lambda x, k=None: np.broadcast_to(np.asarray(x, float), (n,) if k is None else (n, k)).copy(); g = normals(P, F)
        if out is not None and (g * out(P)).sum() < 0: F = F[:, ::-1]; g = -g
        s.L.append([P, unit(N) if N is not None else g, full(c, 3), full(kind), full(hip), full(knee), full(foot), full(arm), F])
    def grid(s, G, c, kind, loop=True, out=None, **k):
        a, b = G.shape[:2]; i = np.arange(a * b).reshape(a, b); j = np.roll(i, -1, 1) if loop else i[:, 1:]; i0 = i if loop else i[:, :-1]; F = np.concatenate([np.stack([i0[:-1], j[:-1], j[1:]], -1).reshape(-1, 3), np.stack([i0[:-1], j[1:], i0[1:]], -1).reshape(-1, 3)]); fl = lambda x: x.reshape(a * b, *x.shape[2:]) if isinstance(x, np.ndarray) and x.shape[:2] == (a, b) else x
        s.add(G.reshape(-1, 3), F, fl(c), kind, out=out, **{q: fl(v) for q, v in k.items()})
    def tube(s, pts, r, c, kind, seg=10, **k):
        p = np.asarray(pts, float); r = np.broadcast_to(np.asarray(r, float), (len(p),)); d = unit(np.gradient(p, axis=0)); u = np.cross(d, [.13, .2, 1.]); u = unit(u); v = np.cross(d, u); a = np.arange(seg) / seg * 2 * np.pi; G = p[:, None] + r[:, None, None] * (u[:, None] * np.cos(a)[None, :, None] + v[:, None] * np.sin(a)[None, :, None]); m = np.repeat(p, seg, 0); s.grid(G, c, kind, out=lambda q: q - m, **k)
def box(c, h, R=np.eye(3), k=3, r=.25):
    """Zaokrąglone pudełko."""
    T = np.linspace(-1, 1, 2 * k + 1); P, F = [], []
    for a in range(3):
        for s in (-1, 1):
            st = len(P); u, v = (a + 1) % 3, (a + 2) % 3
            for x in T:
                for y in T: q = np.zeros(3); q[a] = s; q[u] = x; q[v] = y; P.append(q)
            n = len(T)
            for i in range(n - 1):
                for j in range(n - 1): A = st + i * n + j; f = [(A, A + n, A + n + 1), (A, A + n + 1, A + 1)]; F += f if s > 0 else [t[::-1] for t in f]
    P = np.array(P); h = np.array(h, float); rr = r * h.min() * 2; I = np.clip(P * h, -(h - rr), h - rr); P = I + unit(P * h - I) * rr; return P @ R.T + c, np.array(F)
def around(P, C, th, up=None):
    """Promień powierzchni od osi: dla każdego kąta największa odległość punktów w wycinku."""
    a = np.arctan2(P[:, 1] - C[1], P[:, 0] - C[0]); d = np.hypot(P[:, 0] - C[0], P[:, 1] - C[1]); r = np.zeros(len(th)); w = 2 * np.pi / len(th)
    for i, t in enumerate(th): m = np.abs(np.angle(np.exp(1j * (a - t)))) < w * .9; r[i] = d[m].max() if m.any() else 0
    bad = r == 0; r[bad] = np.interp(np.where(bad)[0], np.where(~bad)[0], r[~bad]) if (~bad).any() else 8; return r
def ring(r, k): return sum(np.roll(r, i) for i in range(-k, k + 1)) / (2 * k + 1)
BODY, HEAD = Skin('cialo'), Skin('glowa'); SHIFT = BODY.J[BODY.names.index('head')] - HEAD.J[HEAD.names.index('head')]; print('głowa przesunięta o', SHIFT.round(2)); HEAD.P += SHIFT; HEAD.J += SHIFT
def person(o):
    M = Man(); umb = o.get('umb'); long = o.get('long', 46); male = o.get('male', True); rng = np.random.default_rng(o['seed']); fr = np.array([0, 1., 0]); R = {}
    # ── postawa: nogi bliżej siebie, ręce opuszczone albo trzymające parasol i torbę ──
    for sd, g in (('l', 1), ('r', -1)):
        R['thigh_' + sd] = rot(fr, 4.2 * g); R['foot_' + sd] = rot((0, 0, 1), 5 * g); hold = umb and g < 0
        if hold: R['upperarm_' + sd] = rot((1, 0, 0), 24) @ rot(fr, 27 * g); R['lowerarm_' + sd] = rot(unit(np.array([1., .15 * g, 0])), 68) @ rot((0, 0, 1), 44 * g)
        else: R['upperarm_' + sd] = rot((1, 0, 0), -2) @ rot(fr, (29 if male else 31) * g); R['lowerarm_' + sd] = (rot((1, 0, 0), -15) @ rot(fr, 7 * g)) if not o.get('phone') or g < 0 else rot((1, 0, 0), 66) @ rot((0, 0, 1), 34 * g)
    P0, N0, J, Q = BODY.pose({}); w = BODY.group
    # palce: zgięte do środka dłoni, mocno wokół rączki parasola
    ax = {}
    for sd, g in (('l', 1), ('r', -1)):
        k = {n: i for i, n in enumerate(BODY.names)}; H = BODY.J; a = H[k['index_01_' + sd]] - H[k['pinky_01_' + sd]]; grip = umb and g < 0 or o.get('case') and g > 0
        for f in ('index', 'middle', 'ring', 'pinky'):
            d = unit(H[k[f'{f}_02_{sd}']] - H[k[f'{f}_01_{sd}']]); m = unit(np.cross(a, d)); m = m * np.sign((H[k['thumb_02_' + sd]] - H[k['index_01_' + sd]]) @ m); x = unit(np.cross(d, m))
            for q, t in (('01', 1.), ('02', 1.15), ('03', .8)): R[f'{f}_{q}_{sd}'] = rot(x, (62 if grip else 20) * t)
        if grip: d = unit(H[k['thumb_03_' + sd]] - H[k['thumb_02_' + sd]]); m = unit(H[k['middle_01_' + sd]] - H[k['thumb_02_' + sd]]); R['thumb_02_' + sd] = rot(unit(np.cross(d, m)), 30)
    P, N, J, Q = BODY.pose(R); k = {n: i for i, n in enumerate(BODY.names)}; Pb = P; at = lambda n: J[k[n]]
    side = lambda x: np.where(x >= 0, 1., -1.); sh = 1.06 if male else 1.0
    # ── nogi: spodnie albo rajstopy pod spódnicą ──
    legs = o.get('legs', (.05, .055, .07)); wl = w('thigh'); foot = w('foot')
    for sd, g in (('l', 1), ('r', -1)):
        m = (w('thigh_' + sd) > .5); A, Kn, An = at('thigh_' + sd), at('calf_' + sd), at('foot_' + sd); th = np.linspace(-np.pi, np.pi, 28, endpoint=False); zs = np.linspace(4.6 if not o.get('skirt') else 7.5, 88, 40); G = []; loose = 0 if o.get('skirt') else o.get('loose', 1.3)
        for z in zs:
            t = np.clip((z - An[2]) / (Kn[2] - An[2]), 0, 1); u = np.clip((z - Kn[2]) / (A[2] - Kn[2]), 0, 1); C = mix(mix(An, Kn, t), A, u) if z > Kn[2] else mix(An, Kn, t); C = C + [0, -1.2 * (1 - abs(t * 2 - 1)) * (z < Kn[2]), 0]; q = m & (np.abs(Pb[:, 2] - z) < 2.2); zz = max(z, 9.5); q = m & (np.abs(Pb[:, 2] - zz) < 2.2) & (np.abs(Pb[:, 1] - C[1]) < 11); r = ring(around(Pb[q], C, th), 2) + .35 + loose * (.55 + 1.0 * sm(40, 8, z)); bag = loose * (1 - t if z < Kn[2] else 0)
            r = r + bag * .55 * np.sin(z * .95 + 1.6 * np.sin(th * 2 + g) + g) * sm(34, 12, z) + loose * .35 * noise(np.c_[np.cos(th) * 1.3, np.sin(th) * 1.3, np.full(28, z * .09)], o['seed'] + 3) + loose * .3 * np.exp(-((z - 45) / 5) ** 2) * np.sin(z * 1.4 + th); r = r - (2.6 + loose) * sm(long + 1, long + 5, z) * (long > 74); G.append(np.c_[C[0] + np.cos(th) * r, C[1] + np.sin(th) * r, np.full(28, z)])
        G = np.array(G); z = G[..., 2]; M.grid(G, np.array(legs), CLOTH, hip=g * sm(93, 76, z), knee=sm(51, 38, z), foot=0 * z, out=lambda p: p - [J[k['calf_' + sd]][0], 1, 0] * np.array([1, 1, 0]) - p * [0, 0, 1])
        # but: stopa odsunięta i wygładzona, z podeszwą
        q = Pb[w('foot_' + sd) > .45]; ax_ = unit((at('ball_' + sd) - at('foot_' + sd)) * [1, 1, 0]); sx = np.array([ax_[1], -ax_[0], 0]); t = q @ ax_; u = q @ sx; t0, t1 = t.min() - .7, t.max() + 1.5; mid = at('ball_' + sd) @ sx; hi = o.get('boots', 0); rows = []; hh = []
        for e in np.linspace(.004, .988, 30):
            y = t0 + (t1 - t0) * e; m = np.abs(t - np.clip(y, t0 + 1.8, t1 - 5.5)) < 1.5; lo_, up_ = u[m].min(), u[m].max(); cu = mix((lo_ + up_) / 2, mid, sm(.72, 1, e) * .5); hw = (up_ - lo_) / 2 + .55; hw *= math.sqrt(max(0, 1 - max(0, (e - .78) / .222) ** 2.4)) * math.sqrt(max(0, 1 - max(0, (.12 - e) / .122) ** 2.2)); top_s = 2.6 + (6.6 if not hi else 9) * sm(.80, .30, e) + 2.4 * sm(1.0, .80, e); b_ = np.arange(28) / 28 * 2 * np.pi; cs, sn = np.cos(b_), np.sin(b_); X = cu + hw * np.sign(cs) * np.abs(cs) ** .75 * np.where(sn > 0, 1 - .30 * np.maximum(sn, 0) ** 2, 1); Z = np.where(sn > 0, 1.9 + (top_s - 1.9) * np.abs(sn) ** .8 * min(1, hw / 2.2), 1.9 - 1.9 * np.abs(sn) ** .35); arch = 1.1 * sm(.24, .32, e) * sm(.52, .40, e) * (0 if o.get('sport') else 1); Z = np.maximum(Z, arch * (sn < 0)); rows.append(ax_ * y + sx * X[:, None] + np.c_[Z * 0, Z * 0, Z]); hh.append(Z)
        rows = [np.tile(rows[0].mean(0), (28, 1))] + rows + [np.tile(rows[-1].mean(0), (28, 1))]; hh = [hh[0]] + hh + [hh[-1]]; G = np.array(rows); Z = np.array(hh); sole = (.60, .60, .58) if o.get('sport') else (.012, .012, .013); cc = np.where((Z < 2.05)[..., None], np.array(sole), np.array(o.get('shoe', (.03, .022, .018)))); lace = (np.abs(((G @ ax_) - t0) / (t1 - t0) - .60) < .10) & (Z > 5) & (np.sin((G @ ax_) * 3.6) > .3); cc = np.where(lace[..., None], cc * .4 + .02, cc); M.grid(G, cc, LEATHER, hip=g, knee=1, foot=1, out=lambda q_: q_ - q_.mean(0))
        if hi: # kalosze: cholewka
            A_ = An; zz = np.linspace(5, 33, 12); a_ = np.arange(26) / 26 * 2 * np.pi; G = np.array([np.c_[mix(A_[0], Kn[0], (z_ - 7) / 37) + np.cos(a_) * (6.3 + 1.1 * sm(8, 30, z_)), mix(A_[1], Kn[1], (z_ - 7) / 37) - .6 + np.sin(a_) * (6.9 + 1.0 * sm(8, 30, z_)), np.full(26, z_)] for z_ in zz]); M.grid(G, np.array(o['shoe']), LEATHER, hip=g, knee=1, foot=sm(12, 7, G[..., 2]), out=lambda q_: (q_ - A_) * [1, 1, 0])
    # ── płaszcz: spada z barków i klatki, w dole rozchodzi się w fałdy ──
    nt = 72; th = np.linspace(-np.pi, np.pi, nt, endpoint=False); body = (w('upperarm') < .30) & (w('thigh') < .5) & (w('neck_01') < .5); top = 123.0; zs = np.r_[np.linspace(top, 121.2, 3), np.linspace(120.5, long, 44)]; r0 = None; G = []; fl = o.get('flare', .045); th0 = o.get('puff', 0)
    for z in zs:
        C = np.array([0, 1.6 + 1.2 * sm(105, 85, z), z]); q = (body if z > 84 else body | (w('thigh') > .3)) & (np.abs(Pb[:, 2] - max(z, 76)) < 2.0); r = around(Pb[q], C, th); r = ring(r, 3) * np.where(np.abs(np.cos(th)) > .7, mix(1, sh, sm(134, 124, z)), 1) + (1.5 + th0 * 1.6) * sm(125.5, 121, z) + .25
        if r0 is not None and z < 118: r = np.maximum(r, r0 * (1 - .004) + (fl * (zs[0] - zs[1]) if z < 100 else 0) * .9); belt = o.get('belt') and abs(z - 101) < 9; r = r - (1.9 * math.exp(-((z - 101) / 4.5) ** 2) if belt else 0)
        r = ring(r, 1); r0 = r; f = sm(104, long, z) if long < 90 else 0; w1 = f * (1.05 + .5 * np.sin(th * 3 + o['seed'])) * np.sin(th * 9 + 2.2 * noise(np.c_[np.cos(th) * 1.5, np.sin(th) * 1.5, np.full(nt, z * .012)], o['seed'])) * (0 if long > 74 else 1); w2 = .42 * noise(np.c_[np.cos(th) * 2.6, np.sin(th) * 2.6, np.full(nt, z * .11)], o['seed'] + 5) * sm(130, 118, z)
        if th0: w2 = w2 * .5 + th0 * 1.15 * (np.abs(np.sin(z * math.pi / 9.5)) ** .6 - .55) * sm(130, 122, z) # pikowana kurtka
        R1 = r + w1 + w2; G.append(np.c_[C[0] + np.cos(th) * R1, C[1] + np.sin(th) * R1, np.full(nt, z)])
    G.append(G[-1] * [.965, .965, 1] + [0, .1, .5]); G.append(G[-1] * [.80, .80, 1] + [0, .4, 9]); G = np.array(G); z = G[..., 2]; x = G[..., 0]; cc = np.tile(np.array(o.get('coat', (1, 1, 1)), float), (*z.shape, 1)); a = np.broadcast_to(th, z.shape); front = np.exp(-(np.angle(np.exp(1j * (a - np.pi / 2 - .10))) * 16 / .9) ** 2); cc = cc * (1 - .72 * front[..., None] * (z < 126)[..., None]); kind = COAT
    M.grid(G, cc, kind, hip=.72 * sm(94, 56, z) * np.clip(x / 8.5, -1, 1), out=lambda p: (p - [0, 1.6, 0]) * [1, 1, .0])
    if long > 74: pass
    for zb in (np.arange(max(long + 14, 82), 122, 9.5) if not th0 and not o.get('hoodie') else []): # guziki
        i = int(np.argmin(np.abs(zs - zb))); j = int(np.argmin(np.abs(np.angle(np.exp(1j * (th - np.pi / 2 - .22)))))); c = G[i, j]; n = unit(c - [0, 1.6, c[2]]); M.tube([c - n * .1, c + n * .28], [.95, .85], (.04, .035, .03), LEATHER, 10, hip=.72 * sm(94, 56, c[2]) * np.clip(c[0] / 8.5, -1, 1)); M.add(np.r_[[c + n * .3], [c + n * .28 + np.cross(n, [0, 0, 1]) * .85 * math.cos(q) + np.array([0, 0, .85 * math.sin(q)]) for q in np.linspace(0, 2 * np.pi, 10, endpoint=False)]], [(0, 1 + q, 1 + (q + 1) % 10) for q in range(10)], (.05, .042, .035), LEATHER, hip=.72 * sm(94, 56, c[2]) * np.clip(c[0] / 8.5, -1, 1), out=lambda p: np.tile(n, (len(p), 1)))
    if o.get('belt'):
        i0 = [int(np.argmin(np.abs(zs - q))) for q in (103.2, 101, 98.8)]; B = G[i0].copy(); c = np.array([0, 1.8, 0]); B[..., :2] = c[:2] + (ring(B[1, :, 0], 2)[None, :, None] * 0 + B[..., :2] - c[:2]) * np.array([1.045, 1.06, 1.045])[:, None, None]; M.grid(B, np.array(o['coat'] if 'coat' in o else (1, 1, 1)) * .62, COAT, out=lambda p: (p - [0, 1.8, 0]) * [1, 1, 0])
    nk = at('neck_01'); dn = np.hypot(Pb[:, 0], Pb[:, 1] - nk[1]); up_ = (w('spine_04') > .5) & (w('lowerarm') < .05) & (Pb[:, 2] > 111) & (np.abs(Pb[:, 0]) < 17.5) & (dn > 5.2) & (Pb[:, 2] < nk[2] + 4); F = BODY.F[up_[BODY.F].all(1)]; i, inv = np.unique(F, return_inverse=True); p, f, first = weld(Pb[i], inv.reshape(-1, 3)); p = p + N[i][first] * (1.9 + 1.5 * th0 + (.35 if male else 0)); p = smooth(p, f, 8, .5); p += .28 * noise(p * [.18, .18, .4], o['seed'] + 2)[:, None] * unit(p - [0, 1.5, 118]); M.add(p, f, np.array(o.get('coat', (1, 1, 1))), COAT, out=lambda q: q - [0, 1.5, 112])
    # kołnierz
    a = np.linspace(-np.pi, np.pi, 40, endpoint=False); rows = []; hc = o.get('collar', 6.5)
    for v, (dz, rr) in enumerate([(-15, .95), (-8, 1.10), (-2, 1.06), (hc * .45, 1.03), (hc, 1.08), (hc + .4, 1.14), (hc * .5, 1.22), (-1.2, 1.42), (-3.6, 1.66)]): fr0 = np.exp(-(np.angle(np.exp(1j * (a - np.pi / 2))) / .5) ** 2); rows.append(np.c_[nk[0] + np.cos(a) * 6.6 * rr, nk[1] + 1.2 + np.sin(a) * 6.9 * rr + fr0 * 1.0, nk[2] - 1.0 + dz * (1 - .75 * fr0 * (dz > 0)) + .8 * np.sin(a) * -1 + .3 * noise(np.c_[np.cos(a) * 2, np.sin(a) * 2, a * 0], o['seed'])])
    M.grid(np.array(rows), np.array(o.get('coat', (1, 1, 1))) * (.92 if not o.get('scarf') else 1) if not o.get('scarf') else np.array(o['scarf']), COAT if not o.get('scarf') else CLOTH, out=lambda p: (p - nk - [0, 1.2, 0]) * [1, 1, 0])
    # ── rękawy i dłonie ──
    for sd, g in (('l', 1), ('r', -1)):
        hold = (umb and g < 0) or (o.get('phone') and g > 0); S, El, Wr = at('upperarm_' + sd), at('lowerarm_' + sd), at('hand_' + sd); S = S + [-1.5 * g, 0, .5]; d1, d2 = unit(El - S), unit(Wr - El); L1, L2 = np.linalg.norm(El - S), np.linalg.norm(Wr - El); t = np.linspace(-.10, 1.02, 40); C = []; rad = []; am = w('upperarm_' + sd) > .5
        for q in t:
            D = q * (L1 + L2); p = S + d1 * min(D, L1) + d2 * max(D - L1, 0); b = 5.5; s_ = np.clip((D - L1) / b * .5 + .5, 0, 1); corner = 1 - abs(s_ * 2 - 1); p = p + (unit(d2 - d1 + 1e-6) * corner * 1.2 if np.linalg.norm(d2 - d1) > .05 else 0); C.append(p); rad.append(mix(6.9 if male else 6.1, 4.3 if male else 3.9, sm(0, .95, q)) + .9 * th0 + .25)
        C = smooth_line(np.array(C), 3); rad = np.array(rad); d = unit(np.gradient(C, axis=0)); u = unit(np.cross(d, [0, 1., .02])); v = np.cross(d, u); a = np.arange(26) / 26 * 2 * np.pi; ln = np.linspace(0, L1 + L2, 40); wr = (.42 * np.sin(ln[:, None] * .62 + 1.7 * np.sin(a)[None] + g) * (.35 + .9 * np.exp(-((ln - L1) / 8) ** 2) + .7 * np.exp(-((ln - L1 - L2) / 6) ** 2))[:, None]) + .30 * noise(np.stack([np.cos(a)[None].repeat(40, 0) * 1.6, np.sin(a)[None].repeat(40, 0) * 1.6, ln[:, None].repeat(26, 1) * .13], -1), o['seed'] + 9 + g)
        if th0: wr = wr * .4 + th0 * 1.0 * (np.abs(np.sin(ln * math.pi / 8.5)) ** .6 - .55)[:, None]
        rr = (rad[:, None] + wr) * np.array(sm(-.10, .02, t) * .35 + .65)[:, None]; G2 = C[:, None] + rr[..., None] * (u[:, None] * np.cos(a)[None, :, None] + v[:, None] * np.sin(a)[None, :, None]); G2 = np.r_[C[:1, None] + (G2[:1] - C[:1, None]) * .06 - d[0] * .9, C[:1, None] + (G2[:1] - C[:1, None]) * .7 - d[0] * .5, G2, C[-1:, None] + (G2[-1:] - C[-1:, None]) * .72 - d[-1] * .8]; m = np.repeat(np.r_[C[:1], C[:1], C, C[-1:]], 26, 0); ar = 0 if hold else np.r_[0, 0, sm(-.02, .22, t), 1][:, None].repeat(26, 1) * g; M.grid(G2, np.array(o.get('coat', (1, 1, 1))) * np.where(np.r_[0, 0, ln, 0] > L1 + L2 - 3.2, .8, 1)[:, None, None].repeat(26, 1), COAT, arm=ar, out=lambda p: p - m)
        s0 = w('hand_' + sd) > .4; F = BODY.F[s0[BODY.F].all(1)]; i, inv = np.unique(F, return_inverse=True); p, f, _ = weld(Pb[i], inv.reshape(-1, 3)); p, f = less(p, f, 1500); M.add(p, f, o.get('glove', (.50, .30, .21)), SKIN if not o.get('glove') else LEATHER, arm=0 if hold else g, out=lambda q: q - q.mean(0))
        if hold and umb:
            H = p.mean(0) + d2 * 0; top_ = H + np.array([5.5, -9, 1]) * [1, 1, 0] + [0, 0, max(58, 178 - H[2])]; U = unit(top_ - H); M.tube([H - U * 11, H - U * 4, H + U * 6], [1.35, 1.25, .9], (.03, .025, .022), LEATHER, 12); M.tube([H + U * 5, top_ + U * 5], [.42, .38], (.42, .43, .45), STEEL, 8); M.umb = (top_, U)
        if o.get('phone') and g > 0: c = p.mean(0) + [0, 2.2, 3.5]; B, f = box(c, (3.6, .42, 7.4), rot((1, 0, 0), -32), 2, .3); M.add(B, f, (.02, .02, .022), LEATHER); n = rot((1, 0, 0), -32) @ np.array([0, -1., 0]); u1, v1 = np.array([1., 0, 0]), rot((1, 0, 0), -32) @ np.array([0, 0, 1.]); q = c + n * .46; M.add([q - u1 * 3.2 - v1 * 6.8, q + u1 * 3.2 - v1 * 6.8, q + u1 * 3.2 + v1 * 6.8, q - u1 * 3.2 + v1 * 6.8], [(0, 1, 2), (0, 2, 3)], (.55, .75, 1.), EYE, out=lambda p: np.tile(n, (4, 1)))
        if o.get('case') and g > 0: c = p.mean(0) + [0, 0, -19]; B, f = box(c, (4.2, 19, 13.5), np.eye(3), 3, .3); M.add(B, f, o['case'], LEATHER, arm=g * .999); M.tube([c + [0, -5, 13], c + [0, -4, 17.5], c + [0, 4, 17.5], c + [0, 5, 13]], .8, (.03, .02, .016), LEATHER, 8, arm=g * .999)
        if o.get('tote') and g > 0: # torba na ramieniu
            c = np.array([17.5 * g, -1, 91]); B, f = box(c, (4.0, 15, 12.5), rot((0, 1, 0), 5 * g), 4, .32); B[:, 1] = -1 + (B[:, 1] + 1) * mix(1, .86, sm(84, 103, B[:, 2])); M.add(B, f, o['tote'], LEATHER)
            for y in (-7, 6): M.tube([c + [0, y, 11], c + [-1.5 * g, y * .8, 24], np.array([13.5 * g, -2 + y * .35, 129.5]), np.array([10.5 * g, -4 + y * .2, 131])], .75, np.array(o['tote']) * .8, LEATHER, 7)
    if o.get('pack'): # plecak
        B, f = box(np.array([0, -21.0, 110]), (14.5, 8.5, 21), rot((1, 0, 0), -4), 5, .42); M.add(B + noise(B * .12, 3)[:, None] * unit(B - [0, -21, 110]) * .8, f, o['pack'], CLOTH); B, f = box(np.array([0, -29.5, 103]), (10.5, 3.4, 10), np.eye(3), 4, .4); M.add(B, f, np.array(o['pack']) * .8, CLOTH)
        for g in (1, -1): M.tube([[9 * g, -14, 126], [10.5 * g, -6, 134.5], [11 * g, 7, 131], [12 * g, 14.5, 120], [14.5 * g, 10, 106], [13 * g, -10, 97]], 1.25, np.array(o['pack']) * .7, CLOTH, 8)
    # ── głowa: twarz z szablonu, oczy, włosy, kaptur albo czapka ──
    keep = [q for q in HEAD.sec if q[0].startswith(('head', 'eyeLeft', 'eyeRight'))]; tone = np.array(o.get('tone', (.52, .32, .225)))
    for q in keep:
        F = HEAD.F[q[1] // 3:q[1] // 3 + q[2]]; i, inv = np.unique(F, return_inverse=True); p, f, first = weld(HEAD.P[i], inv.reshape(-1, 3)); eye = q[0].startswith('eye')
        if eye: c = p.mean(0); p, f = less(p, f, 420); d = unit(p - c); v = d @ unit(np.array([0, 1., -.02])); col = np.where(v[:, None] > .985, .004, np.where(v[:, None] > .90, np.array([[.05, .026, .014]]), np.array([[.62, .58, .55]]))); M.add(p, f, col, EYE + .0, out=lambda q: q - q.mean(0)); continue
        p, f = less(p, f, 8200); ez = np.mean([HEAD.J[HEAD.names.index(n)][2] for n in ('FACIAL_L_Eye', 'FACIAL_R_Eye')]); jw = sm(ez - 1, ez - 8, p[:, 2]) * sm(ez - 17, ez - 11, p[:, 2]); p = p * np.c_[1 + (o.get('jaw', .07) if male else -.03) * jw, 1 + (.035 if male else 0) * jw, np.ones(len(p))]; y = p[:, 1]; z = p[:, 2]; x = np.abs(p[:, 0]); FC = dict(lip=(p[:, 1].max() - 1.7, None)); col = np.tile(tone, (len(p), 1)); zt = z.max(); eyeZ = np.mean([HEAD.J[HEAD.names.index(n)][2] for n in ('FACIAL_L_Eye', 'FACIAL_R_Eye')]); 
        col = mix(col, tone * [.72, .70, .72], (o.get('stubble', .55 if male else 0) * sm(eyeZ - 5.0, eyeZ - 7.2, z) * sm(eyeZ - 14.5, eyeZ - 11.5, z) * sm(-2, 3, y) * (.75 + .25 * noise(p * 2.2, 5)))[:, None]); lip = np.exp(-((z - (eyeZ - 6.9)) / .62) ** 2 - (x / 2.1) ** 4) * (y > 7); col = mix(col, tone * [.92, .50, .50], lip[:, None] * (.75 if male else 1)); br = np.exp(-((z - (eyeZ + 1.85 + .10 * x)) / .34) ** 2) * sm(.9, 1.5, x) * sm(5.2, 4.3, x) * (y > 5); col = mix(col, np.array(o['hair']) * 1.2, br[:, None] * .85); col = col * (1 + .05 * noise(p * .8, 2))[:, None]; col = mix(col, tone * [1.12, .86, .82], (np.exp(-((x - 4.4) / 1.6) ** 2 - ((z - eyeZ + 3.2) / 1.7) ** 2) * .4 * (y > 4))[:, None]); pf = p[f].reshape(-1, 3); keepf = ((pf[:, 2] > nk[2] - 3) & ((pf[:, 2] > nk[2] + 7) | (np.abs(pf[:, 0]) < 6.6) & (pf[:, 1] > nk[1] - 7.5))).reshape(-1, 3).all(1); M.add(p, f[keepf], col, SKIN, out=lambda q: q - [0, 1.5, q[:, 2].mean()]); hp = p
    c = np.array([0, .6, eyeZ + 2.2]); top_h = hp[hp[:, 2] > eyeZ - 9]; nu, nv = 64, 40; az = np.linspace(-np.pi, np.pi, nu, endpoint=False); el = np.linspace(np.pi / 2 - .01, -1.15, nv); D = np.stack([np.cos(el)[:, None] * np.sin(az)[None], np.cos(el)[:, None] * np.cos(az)[None], np.repeat(np.sin(el)[:, None], nu, 1)], -1); dirs = unit(top_h - c); rad = np.linalg.norm(top_h - c, axis=1); rr = np.array([[rad[np.argsort(-(dirs @ D[i, j]))[:6]].mean() for j in range(nu)] for i in range(nv)]); fa = np.arccos(np.clip(np.cos(az), -1, 1))[None].repeat(nv, 0); ee = el[:, None].repeat(nu, 1)
    line = mix(.62, -.75, sm(.55, 1.45, fa)) # linia włosów: wysoko nad czołem, za uszami nisko
    style = o.get('style', 'short'); inside = sm(-.10, .16, ee - line - .05 * noise(np.stack([az[None].repeat(nv, 0) * 3, ee * 3, ee * 0], -1), 4)); st = .22 * np.sin(az * 46 + 3 * noise(np.stack([np.cos(az)[None].repeat(nv, 0) * 2, np.sin(az)[None].repeat(nv, 0) * 2, ee * 1.2], -1), 7))[...]; hcol = np.array(o['hair'])
    if o.get('hood'):
        open_ = sm(1.02, .70, fa) * sm(-1.3, -.2, ee) * sm(1.15, .72, ee); r2 = rr + 2.6 + 1.0 * sm(.3, 1.3, fa) + .5 * noise(D * 3.1, 5); r2 = np.where(ee < -.35, np.maximum(r2, 10.5), r2); G = c + D * (r2 - open_ * 9)[..., None]; M.grid(G, np.array(o.get('coat', (1, 1, 1))) * .95, COAT, out=lambda p: p - c); a = np.linspace(-np.pi, np.pi, 40, endpoint=False); e = np.stack([np.sin(a) * .86, np.cos(a) * .74 + .02], -1); dd = unit(np.stack([np.sin(e[:, 0]), np.cos(e[:, 0]) * np.cos(e[:, 1]), np.sin(e[:, 1])], -1)); M.tube(np.r_[c + dd * 12.4, (c + dd * 12.4)[:1]], .75, np.array(o.get('coat', (1, 1, 1))) * .7, COAT, 8)
    if style == 'bald': pass
    elif not o.get('hood') or style == 'long':
        th_ = {'short': 1.25, 'bob': 1.9, 'long': 1.8, 'bun': 1.0}[style]; t_ = (th_ * (1 + .35 * sm(-.2, 1.2, ee)) + st) * (1 - .85 * sm(.10, .34, ee) * bool(o.get('cap'))) + (0 if o.get('cap') else 1) * (1.1 * noise(D * 2.3, o['seed']) if style == 'short' else .4 * noise(D * 1.8, o['seed'])); G = c + D * (rr + mix(-6, t_, inside))[..., None]; M.grid(G, hcol * (1 + .5 * st[..., None]), HAIR, out=lambda p: p - c)
        if style in ('bob', 'long'):
            low = {'bob': eyeZ - 11.5, 'long': 121}[style]; a = np.linspace(.62, 2 * np.pi - .62, 60); zz = np.linspace(eyeZ + 5, low, 22); rows = []
            for i, z in enumerate(zz): t = i / 21; r = (8.6 + 1.1 * np.sin(np.pi * t) - (1.4 * t if style == 'bob' else -1.0 * t)); rx, ry = r * 1.0, r * 1.12; w_ = .22 * np.sin(a * 40 + 2 * np.sin(t * 5 + a * 3)) + .35 * np.sin(a * 11 + t * 3); rows.append(np.c_[np.sin(a) * (rx + w_), .2 + np.cos(a) * (ry + w_) - (1.2 * t), np.full(60, z) + .7 * np.sin(a * 23) * (t > .95)])
            for i in range(21, 13, -1): q = rows[i].copy(); q[:, :2] = [0, .2] + (q[:, :2] - [0, .2]) * .86; rows.append(q)
            M.grid(np.array(rows), hcol * (1 + .35 * np.sin(np.linspace(0, 60 * 1.9, 60)))[None, :, None].repeat(len(rows), 0), HAIR, loop=False, out=lambda p: (p - [0, .2, 0]) * [1, 1, 0])
        if style == 'bun': B, f = box(c + [0, -9.8, 4.5], (4, 3.6, 4), np.eye(3), 5, .5); M.add(B + unit(B - c) * (.3 * np.sin(B[:, 2:3] * 6)), f, hcol, HAIR)
    if o.get('cap'):
        inn = sm(-.02, .05, ee - .30 + .10 * np.cos(az)[None]); G = c + D * (rr + mix(-2.2, 1.7 + .12 * np.cos(az * 8)[None] * sm(.2, .9, ee), inn))[..., None]; M.grid(G, o['cap'], CLOTH, out=lambda p: p - c); u_ = np.linspace(-1, 1, 21); v_ = np.linspace(0, 1, 7); B = np.array([[[x_ * 7.4 * (1 - .10 * y_), c[1] + 8.2 * math.sqrt(max(0, 1 - (x_ * .82) ** 2)) + y_ * 6.6 * math.sqrt(max(0, 1 - x_ ** 4)), c[2] + 3.4 - 1.5 * x_ * x_ - 1.2 * y_] for x_ in u_] for y_ in v_]); M.grid(B, np.array(o['cap']) * .85, CLOTH, loop=False, out=lambda p: np.tile([0, 0, 1.], (len(p), 1))); M.grid(B - [0, 0, .35], np.array(o['cap']) * .6, CLOTH, loop=False, out=lambda p: np.tile([0, 0, -1.], (len(p), 1)))
    # ── parasol: osiem brytów napiętych na drutach ──
    if umb:
        T, U = M.umb; Rr, H = o.get('ur', 53), 17; e1 = unit(np.cross(U, [0, 1., 0])); e2 = np.cross(U, e1); nr = 64; a = np.linspace(0, 2 * np.pi, nr, endpoint=False); ph = np.abs((a / (2 * np.pi) * 8) % 1 - .5) * 2; rows = []
        for v in np.linspace(.01, 1, 14): sag = (1 - ph) * (1 - (1 - ph)) * 0 + (1 - ph ** 1.6); rad_ = Rr * v * (1 - .075 * sag * v); h = -H * v ** 1.75 - 2.2 * sag * v * v * -1 * -.6; rows.append(T + e1 * (np.cos(a) * rad_)[:, None] + e2 * (np.sin(a) * rad_)[:, None] + U * (3.5 + h)[:, None])
        G = np.array(rows); c0 = np.array(umb, float); cu = np.tile(c0, (14, nr, 1)); cu = cu * (1 - .35 * (ph[None, :, None] > .94)); 
        if o.get('dots'): cu = mix(cu, np.array(o['dots']), ((np.sin(a * 16)[None] * np.sin(np.linspace(0, 14, 14))[:, None]) > .45)[..., None] * 1.)
        M.grid(G, cu, CANOPY, out=lambda p: np.tile(U, (len(p), 1))); M.grid(G - U * .25, cu * .55, CANOPY, out=lambda p: np.tile(-U, (len(p), 1)))
        for q in range(8): b = q / 8 * 2 * np.pi + np.pi / 8 * 0; d = e1 * math.cos(b) + e2 * math.sin(b); M.tube([T + d * Rr * v + U * (3.5 - H * v ** 1.75 - .7) for v in (.03, .3, .6, .85, 1.0)], .16, (.35, .36, .37), STEEL, 5); M.tube([T - U * 17, T + d * Rr * .5 + U * (3.5 - H * .5 ** 1.75 - .9)], .14, (.35, .36, .37), STEEL, 5); M.tube([T + d * Rr + U * (3.2 - H), T + d * (Rr + 1.4) + U * (2.6 - H)], [.3, .25], (.5, .5, .5), STEEL, 6)
        M.tube([T + U * 3, T + U * 9], [.5, .3], (.05, .05, .05), LEATHER, 8)
    return M
def smooth_line(C, k):
    for _ in range(k): q = C.copy(); q[1:-1] = (C[:-2] + 2 * C[1:-1] + C[2:]) / 4; C = q
    return C
BLACK = (.012, .010, .010)
PEOPLE = {
 'plaszcz': dict(seed=1, long=44, umb=(.012, .012, .014), hair=BLACK, legs=(.035, .037, .045), collar=6, case=(.05, .028, .016)),
 'trencz': dict(seed=2, male=False, long=48, belt=True, umb=(.42, .035, .03), hair=(.035, .018, .011), style='bob', skirt=True, legs=(.03, .026, .026), shoe=(.05, .02, .018), tote=(.16, .075, .035), tone=(.60, .39, .285)),
 'kurtka': dict(seed=3, long=80, hood=True, hair=BLACK, style='bald', pack=(.055, .06, .065), legs=(.06, .075, .11), sport=True, shoe=(.06, .06, .065), loose=1.6, collar=5),
 'puchowka': dict(seed=4, male=False, long=82, puff=1, umb=(.55, .55, .58), dots=(.05, .12, .32), hair=(.02, .013, .010), style='long', legs=(.045, .06, .10), loose=.5, sport=True, shoe=(.55, .53, .50), tone=(.58, .37, .27)),
 'garnitur': dict(seed=5, long=78, umb=(.02, .03, .055), hair=(.05, .048, .046), legs=(.05, .052, .06), collar=3, case=(.02, .018, .018), loose=.9, tone=(.47, .285, .20)),
 'bluza': dict(seed=6, long=82, hoodie=True, cap=(.10, .012, .012), hair=BLACK, phone=True, legs=(.07, .068, .062), loose=2.0, sport=True, shoe=(.5, .5, .5), collar=6, tone=(.50, .30, .21)),
 'szalik': dict(seed=7, male=False, long=52, hair=(.09, .045, .02), style='bun', scarf=(.32, .05, .05), tote=(.03, .03, .032), legs=(.02, .02, .022), skirt=True, shoe=(.02, .018, .018), collar=8, tone=(.62, .41, .30)),
 'deszcz': dict(seed=8, long=60, hood=True, hair=BLACK, style='bald', umb=None, legs=(.04, .05, .07), loose=1.5, boots=1, shoe=(.02, .05, .03), flare=.07, collar=5, rain=True)}
def main():
    t0 = time.time(); bpy.ops.wm.read_factory_settings(use_empty=True); show = 'podgląd' in sys.argv or 'podglad' in sys.argv
    # kierunek trójkątów taki jak w zwierzętach, które silnik już dobrze pokazuje
    b = open(E + 'life.dax', 'rb').read(); n = struct.unpack('<I', b[4:8])[0]; H = json.loads(b[8:8 + n]); d = next(q for q in H['meshes'] if q['name'] == 'deer'); base = 8 + n; P = np.frombuffer(b, np.float32, d['v'] * 3, base + d['pos']).reshape(-1, 3); N = np.frombuffer(b, np.float32, d['v'] * 3, base + d['nor']).reshape(-1, 3); F = np.frombuffer(b, np.uint32, d['i'], base + d['idx']).reshape(-1, 3); sg = np.sign((np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]) * N[F[:, 0]]).sum(1).mean()); print('kierunek', sg)
    blob, head, at = [], {'meshes': []}, 0; out = {}
    def put(a): nonlocal at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
    g = lambda x: np.ascontiguousarray(x).astype(np.float32)
    for name, o in PEOPLE.items():
        M = person(o); P, N, C, K, h, kn, ft, ar = (np.concatenate([q[i] for q in M.L]) for i in range(8)); st = np.cumsum([0] + [len(q[0]) for q in M.L]); F = np.concatenate([q[8] + s for q, s in zip(M.L, st)]); lo = 0; P = P - [0, 0, lo]; out[name] = (P, N, C, K, h, kn, ft, ar, F)
        A = np.c_[P[:, 1], -P[:, 0], P[:, 2]]; B = np.c_[N[:, 1], -N[:, 0], N[:, 2]]; s = np.sign((np.cross(A[F[:, 1]] - A[F[:, 0]], A[F[:, 2]] - A[F[:, 0]]) * B[F[:, 0]]).sum(1)); G = np.where((s * sg < 0)[:, None], F[:, ::-1], F); print(name, len(P), 'wierzchołków', len(F), 'trójkątów', P.min(0).round(1), P.max(0).round(1), 'puste', int(np.isnan(P).any()))
        head['meshes'].append({'name': 'czlek_' + name, 'mat': 'life_man', 'v': len(P), 'i': int(G.size), 'pos': put(g(A)), 'nor': put(g(B)), 'uv': [put(g(np.c_[P[:, 0], P[:, 2]] / 100)), put(g(np.c_[h, kn])), put(g(np.c_[ft, ar]))], 'col': put(np.c_[np.round(np.sqrt(np.clip(C, 0, 1)) * 255), np.round(K * 25)].astype(np.uint8)), 'idx': put(G.astype(np.uint32).ravel())})
    j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open(E + 'ludzie.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob)); print(f'{at / 1e6:.2f} MB, {time.time() - t0:.1f} s')
    if show: view(out)
def view(out):
    s = bpy.context.scene; m = bpy.data.materials.new('m'); m.use_nodes = True; T = m.node_tree; b = T.nodes['Principled BSDF']; a = T.nodes.new('ShaderNodeAttribute'); a.attribute_name = 'c'; T.links.new(a.outputs['Color'], b.inputs['Base Color']); b.inputs['Roughness'].default_value = .6; tint = [(.05, .055, .07), (.42, .31, .19), (.09, .15, .10), (.45, .40, .36), (.06, .065, .08), (.20, .21, .22), (.10, .09, .12), (.60, .42, .04)]
    for i, (n, (P, N, C, K, h, kn, ft, ar, F)) in enumerate(out.items()):
        c = np.where((K == COAT)[:, None], C * tint[i], C); me = bpy.data.meshes.new(n); me.from_pydata((P / 100).tolist(), [], F.tolist()); me.polygons.foreach_set('use_smooth', [True] * len(F)); q = me.attributes.new('c', 'FLOAT_COLOR', 'POINT'); q.data.foreach_set('color', np.c_[c, np.ones(len(c))].astype(np.float32).ravel()); me.materials.append(m); me.normals_split_custom_set_from_vertices(N.tolist()); o = bpy.data.objects.new(n, me); s.collection.objects.link(o); o.location = ((i % 4) * 1.25, -(i // 4) * 1.6, 0); o.rotation_euler = (0, 0, math.pi + (.55 if i % 2 else -.45))
    g = bpy.data.meshes.new('p'); g.from_pydata([(-20, -20, 0), (20, -20, 0), (20, 20, 0), (-20, 20, 0)], [], [(0, 1, 2, 3)]); s.collection.objects.link(bpy.data.objects.new('p', g)); l = bpy.data.lights.new('l', 'SUN'); l.energy = 2.6; l.angle = .3; o = bpy.data.objects.new('l', l); o.rotation_euler = (.75, .25, -.5); s.collection.objects.link(o); w = bpy.data.worlds.new('w'); s.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.5, .55, .62, 1)
    c = bpy.data.cameras.new('c'); c.lens = 50; o = bpy.data.objects.new('c', c); from mathutils import Vector; o.location = (1.9, -7.4, 2.3); o.rotation_euler = (Vector((1.9, -.8, .85)) - o.location).to_track_quat('-Z', 'Y').to_euler(); s.collection.objects.link(o); s.camera = o; s.render.engine = 'CYCLES'; s.cycles.samples = 48; s.cycles.use_denoising = True; s.render.resolution_x = 1900; s.render.resolution_y = 1150; s.render.filepath = 'C:/UE5/DriftApex/Saved/Bench/ludzie.png'; bpy.ops.render.render(write_still=True)
main()
