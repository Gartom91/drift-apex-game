# Przechodnie: postacie i ruch z biblioteki Microsoft Rocketbox (MIT), odruchy z bazy CMU. Wcześniej Tools/rocketbox.sh pobiera pliki, a Tools/rocketbox_wyciag.py zamienia je na Intermediate/Rocketbox/npz.
# blender -b --factory-startup -P Tools/przechodnie.py -- <część> <ile części> [podglad]  →  Intermediate/Export/folk/<postać>.npz + _c.png + _n.png; potem python Tools/folk_dax.py składa z nich folk.dax i folk.json
# Każda klatka to macierz 3×4 na kość (trzy teksele RGBA16F): gotowe przekształcenie ze spoczynku do pozy, więc karta tylko je waży (Shaders/Life.ush, FolkSkin).
import bpy, sys, os, glob, numpy as np
H = os.path.abspath(os.path.join(os.path.dirname(__file__), '..')).replace('\\', '/') + '/'; D = H + 'Intermediate/Rocketbox/'; Z = D + 'npz/'; OUT = H + 'Intermediate/Export/folk/'; os.makedirs(OUT, exist_ok=True)
a = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else ['0', '1']; PART, PARTS = int(a[0]), int(a[1])
# nazwa w grze, postać, parasol
PEOPLE = [('k_skora', 'Female_Adult_04', 0), ('k_marynarka', 'Female_Adult_05', 1), ('k_sweter', 'Female_Adult_07', 0), ('k_kardigan', 'Female_Adult_09', 1), ('k_zakiet', 'Female_Adult_14', 0), ('k_bluzka', 'Female_Adult_15', 1), ('k_biuro', 'Business_Female_04', 1),
          ('m_plaszcz', 'Male_Adult_03', 1), ('m_kaptur', 'Male_Adult_04', 0), ('m_kamizelka', 'Male_Adult_05', 0), ('m_kurtka', 'Male_Adult_07', 1), ('m_dres', 'Male_Adult_10', 0), ('m_dzins', 'Male_Adult_12', 0), ('m_bluza', 'Male_Adult_18', 0), ('m_garnitur', 'Business_Male_02', 1), ('m_biuro', 'Business_Male_05', 0)]
S = ' '.join; SIDE = lambda s: [f'{s} {b}' for b in ('Clavicle', 'UpperArm', 'Forearm', 'Hand')] + [f'{s} Finger{i}{j}' for i in range(5) for j in ('', 1, 2)] + [f'{s} {b}' for b in ('Thigh', 'Calf', 'Foot', 'Toe0')]
KEEP = ['Pelvis', 'Spine', 'Spine1', 'Spine2', 'Neck', 'Head'] + SIDE('L') + SIDE('R'); PROP = len(KEEP); NB = PROP + 1; IX = {b: i for i, b in enumerate(KEEP)}
PAR = {'Spine': 'Pelvis', 'Spine1': 'Spine', 'Spine2': 'Spine1', 'Neck': 'Spine2', 'Head': 'Neck'}
for s in 'LR':
    PAR.update({f'{s} Clavicle': 'Neck', f'{s} UpperArm': f'{s} Clavicle', f'{s} Forearm': f'{s} UpperArm', f'{s} Hand': f'{s} Forearm', f'{s} Thigh': 'Pelvis', f'{s} Calf': f'{s} Thigh', f'{s} Foot': f'{s} Calf', f'{s} Toe0': f'{s} Foot'})
    for i in range(5): PAR.update({f'{s} Finger{i}': f'{s} Hand', f'{s} Finger{i}1': f'{s} Finger{i}', f'{s} Finger{i}2': f'{s} Finger{i}1'})
# (nazwa, plik dla kobiety / mężczyzny, od, do (klatki 30/s), co ile klatek, pętla, rzecz w ręku). Kolejność zna też DriftLife.h (EClip).
CLIPS = [('marsz', 'f_walk_neutral_01', 'm_walk_neutral_01', 0, 0, 1, 1, ''), ('marsz2', 'f_walk_neutral_02', 'm_walk_neutral_03', 0, 0, 1, 1, ''), ('spacer', 'f_walk_stroll_01', 'm_walk_stroll_01', 0, 0, 1, 1, ''), ('bieg', 'f_run_fast_01', 'm_run_fast_01', 0, 0, 1, 1, ''),
         ('stoi', 'f_idle_neutral_01', 'm_idle_neutral_01', 0, 240, 2, 1, ''), ('stoi2', 'f_idle_neutral_03', 'm_idle_neutral_03', 0, 240, 2, 1, ''), ('rozglada', 'f_idle_look_around_01', 'm_idle_look_around_01', 0, 240, 2, 1, ''), ('czeka', 'f_idle_waiting_01', 'm_idle_waiting_01', 0, 240, 2, 1, ''),
         ('pisze', 'f_cell_phone_textmessage', 'm_cell_phone_textmessage', 0, 240, 2, 1, 'tel'), ('dzwoni', 'm_cell_phone_talk_01', 'm_cell_phone_talk_01', 0, 240, 2, 1, 'ucho'), ('mowi', 'f_gestic_talk_neutral_01', 'm_gestic_talk_neutral_01', 0, 240, 2, 1, ''), ('slucha', 'f_gestic_listen_neutral_01', 'm_gestic_listen_neutral_01', 0, 180, 2, 1, ''),
         ('klaszcze', 'f_claphands_01', 'm_claphands_01', 0, 120, 1, 1, ''), ('kibicuje', 'f_cheer_01', 'm_cheer_01', 0, 135, 1, 1, ''), ('zdjecie', 'f_take_picture', 'm_take_picture', 0, 240, 2, 0, 'aparat'), ('nerwowo', 'f_idle_nervous_01', 'm_idle_nervous_01', 0, 180, 2, 1, ''),
         ('kuli', '77_09', '77_09', 146, 236, 1, 0, ''), ('odskok', '76_11', '76_11', 17, 64, 1, 0, ''), ('strach', '79_73', '79_73', 20, 164, 2, 1, '')]
CMU = {'Pelvis': 'Hips', 'Spine': 'LowerBack', 'Spine1': 'Spine', 'Spine2': 'Spine1', 'Neck': 'Neck', 'Head': 'Head'}
for s, n in (('L', 'Left'), ('R', 'Right')): CMU.update({f'{s} Clavicle': n + 'Shoulder', f'{s} UpperArm': n + 'Arm', f'{s} Forearm': n + 'ForeArm', f'{s} Hand': n + 'Hand', f'{s} Thigh': n + 'UpLeg', f'{s} Calf': n + 'Leg', f'{s} Foot': n + 'Foot', f'{s} Toe0': n + 'ToeBase'})
unit = lambda v: v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-9); T_ = lambda R: np.swapaxes(R, -1, -2)
def rz(t): c, s = np.cos(t), np.sin(t); return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1.]])
def align(u, v):
    u, v = unit(u), unit(v); x = np.cross(u, v); c = u @ v; K = np.array([[0, -x[2], x[1]], [x[2], 0, -x[0]], [-x[1], x[0], 0]]); return np.eye(3) + K + K @ K / (1 + c)
def ortho(R): x = unit(R[..., 0]); y = unit(R[..., 1] - (R[..., 1] * x).sum(-1, keepdims=True) * x); sg = np.sign(np.linalg.det(R))[..., None]; return np.stack([x, y, np.cross(x, y) * sg], -1)
def npz(n): return np.load(Z + n + '.npz', allow_pickle=True)
def order(z): N = [str(x).replace('Bip01 ', '') for x in z['names']]; return [N.index(b) for b in KEEP]
class Avatar:
    def __init__(s, n): z = npz(n); I = order(z); s.z, s.R0, s.P0 = z, z['R0'][I], z['P0'][I]; s.off = np.array([np.zeros(3) if b == 'Pelvis' else s.R0[IX[PAR[b]]].T @ (s.P0[IX[b]] - s.P0[IX[PAR[b]]]) for b in KEEP]); s.fem = n.startswith('Female') or 'Female' in n
    def fk(s, R, root):  # obroty kości w świecie → położenia
        P = np.zeros((len(R), len(KEEP), 3)); P[:, 0] = root
        for i, b in enumerate(KEEP[1:], 1): p = IX[PAR[b]]; P[:, i] = P[:, p] + np.einsum('tij,j->ti', R[:, p], s.off[i])
        return P
FEET = [IX[f'{s} {b}'] for s in 'LR' for b in ('Foot', 'Toe0')]
def rocket(av, n):
    z = npz(n); I = order(z); R, Ps, P0 = z['R'][:, I].astype(float), z['P'][:, I].astype(float), z['P0'][I]; k = av.P0[0, 2] / P0[0, 2]; root = Ps[:, 0] * k; P = av.fk(R, root); lo = lambda Q, Q0: (Q[:, FEET, 2] - Q0[FEET, 2]).min(1)
    root = root.copy(); dz = lo(Ps, Ps.min(0)) * k - lo(P, P.min(0) * 0 + np.array([0, 0, 1]) * av.P0[:, 2:3]); root[:, 2] += dz; return R, root
def cmu(av, n, fingers):
    z = npz(n); N = [str(x) for x in z['names']]; Q = lambda b: N.index(CMU[b]); R, Ps, R0, P0 = z['R'].astype(float), z['P'].astype(float), z['R0'], z['P0']; face = P0[N.index('LeftToeBase')] - P0[N.index('LeftFoot')]; F0 = rz(-np.arctan2(face[1], face[0]))
    Dl = np.einsum('ij,tbjk,bkl,lm->tbim', F0, R, T_(R0), F0.T); Ps = Ps @ F0.T; P0 = P0 @ F0.T; A = {b: np.eye(3) for b in KEEP}
    for s in 'LR':
        for b, c in (('UpperArm', 'Forearm'), ('Forearm', 'Hand'), ('Thigh', 'Calf'), ('Calf', 'Foot')): A[f'{s} {b}'] = align(av.P0[IX[f'{s} {c}']] - av.P0[IX[f'{s} {b}']], P0[Q(f'{s} {c}')] - P0[Q(f'{s} {b}')])
        A[f'{s} Hand'] = A[f'{s} Forearm']
    for s in 'LR':  # stojąca stopa ma leżeć płasko, także w butach na obcasie
        q = Q(f'{s} Foot'); z_ = Ps[:, q, 2]; v = np.r_[0, np.linalg.norm(np.diff(Ps[:, q], axis=0), axis=1)]; D_ = Dl[(z_ < np.percentile(z_, 40)) & (v <= np.percentile(v, 50)), q]; E = np.array([rz(-np.arctan2(d[1, 0], d[0, 0])) @ d for d in D_]).mean(0); Dl[:, q] = Dl[:, q] @ ortho(E).T; Dl[:, Q(f'{s} Toe0')] = Dl[:, q]
    Rt = np.zeros((len(R), len(KEEP), 3, 3))
    for b in KEEP:
        if b in CMU: Rt[:, IX[b]] = Dl[:, Q(b)] @ A[b] @ av.R0[IX[b]]
        else: h = b[0] + ' Hand'; Rt[:, IX[b]] = Rt[:, IX[h]] @ fingers[b]
    leg = lambda X, q: sum(np.linalg.norm(X[q(f'{s} {c}')] - X[q(f'{s} {b}')]) for s in 'LR' for b, c in (('Thigh', 'Calf'), ('Calf', 'Foot'))); k = leg(av.P0, IX.get) / leg(P0, Q); root = (Ps[:, Q('Pelvis')] - P0[Q('Pelvis')] * [1, 1, 0]) * k; P = av.fk(Rt, root); root[:, 2] -= np.percentile((P[:, FEET, 2] - av.P0[FEET, 2]).min(1), 20); return Rt, root
def turn(R, root, y, at): M = rz(y); return np.einsum('ij,tbjk->tbik', M, R), (root - at) @ M.T + [0, 0, at[2]]
def blend(R, root, lo, n, m):  # pętla z wycinka: koniec przechodzi w początek
    Rr, rr = R[lo:lo + n].copy(), root[lo:lo + n].copy()
    for i in range(m):
        w = (i + .5) / m; w = w * w * (3 - 2 * w); j = lo + n + i
        if j < len(R): Rr[i] = ortho(R[j] * (1 - w) + R[lo + i] * w); rr[i] = root[j] * (1 - w) + root[lo + i] * w
    return Rr, rr
def clip(av, c, fingers, brolly):
    name, f, m, lo, hi, step, loop, prop = c; src = f if av.fem else m
    if brolly and name in ('pisze', 'dzwoni', 'mowi', 'klaszcze', 'kibicuje', 'zdjecie'): src, prop = {'pisze': ('f_idle_neutral_03', 'm_idle_neutral_03'), 'dzwoni': ('f_idle_waiting_01', 'm_idle_waiting_01'), 'zdjecie': ('f_idle_look_around_01', 'm_idle_look_around_01')}.get(name, ('f_gestic_listen_neutral_01', 'm_gestic_listen_neutral_01'))[0 if av.fem else 1], ''
    R, root = (cmu if src[0].isdigit() else rocket)(av, src) if not src[0].isdigit() else cmu(av, src, fingers)
    move = None
    if not hi:  # krok: cykl z plików ma ostatnią klatkę taką jak pierwsza
        n = len(R) - 1; go = root[n, :2] - root[0, :2]; L = np.hypot(*go); R, root = turn(R[:n], root[:n], -np.arctan2(go[1], go[0]), root[0] * [1, 1, 0]); root = root - np.outer(np.arange(n) / n * L, [1, 0, 0]); root[:, 0] -= root[:, 0].mean(); root[:, 1] -= root[:, 1].mean(); move = L
    elif src[0].isdigit():
        Rp = R[:, 0] @ av.R0[0].T; y = np.arctan2(Rp[:, 1, 0], Rp[:, 0, 0]); y0 = np.arctan2(np.sin(y[lo:lo + 6]).mean(), np.cos(y[lo:lo + 6]).mean()) if not loop else np.arctan2(np.sin(y[lo:hi]).mean(), np.cos(y[lo:hi]).mean()); R, root = turn(R, root, -y0, root[lo] * [1, 1, 0])
        if loop: R, root = blend(R, root, lo, hi - lo, 14); root[:, :2] -= root[:, :2].mean(0)
        else: R, root = R[lo:hi], root[lo:hi].copy(); xy = root[:, :2] - root[0, :2]; move = xy.copy(); root[:, :2] = 0
    else:
        hi = min(hi, len(R) - 16) if len(R) - 16 < hi else hi; n = hi - lo; R, root = blend(R, root, lo, n, 15) if loop else (R[lo:hi], root[lo:hi]); root = root - np.r_[root[:, :2].mean(0), 0]
    if brolly:
        arm = [IX[b] for b in KEEP if b.startswith('L ') and b.split()[1][:4] in ('Clav', 'Uppe', 'Fore', 'Hand', 'Fing')]; z = npz('f_umbrella_idle_01' if av.fem else 'm_umbrella_idle_01'); I = order(z); q = z['R'][:240:6, I].astype(float); rel = ortho((T_(q[:, [IX['Spine2']]]) @ q).mean(0)); sp = R[:, [IX['Spine2']]]; up = sp @ av.R0[IX['Spine2']].T; up = R[:, [0]] @ av.R0[0].T if name == 'kuli' else up; yaw = np.arctan2(up[:, 0, 1, 0], up[:, 0, 0, 0]); still = np.array([rz(t) for t in yaw])[:, None] @ (q.mean(0)[IX['Spine2']]); mid = ortho(.35 * sp + .65 * ortho(still)); R[:, arm] = mid @ rel[arm]
    R, root = R[::step], root[::step]; P = av.fk(R, root); return name, R, P, 30 / step, loop, move, prop
def texture(f, w, h):
    im = bpy.data.images.load(f); W, Hh = im.size; p = np.empty(W * Hh * 4, np.float32); im.pixels.foreach_get(p); p = p.reshape(Hh, W, 4)[::-1]; bpy.data.images.remove(im)
    if 'opacity' not in f: p[..., 3] = 1
    while p.shape[1] >= 2 * w and p.shape[0] >= 2 * h: p = (p[::2, ::2] + p[1::2, ::2] + p[::2, 1::2] + p[1::2, 1::2]) / 4
    y = np.minimum(((np.arange(h) + .5) * p.shape[0] / h), p.shape[0] - 1).astype(int); x = np.minimum(((np.arange(w) + .5) * p.shape[1] / w), p.shape[1] - 1).astype(int)
    if p.shape[0] > h: k = p.shape[0] / h; q = np.cumsum(np.concatenate([np.zeros_like(p[:1]), p]), 0); e = np.linspace(0, p.shape[0], h + 1).round().astype(int); p = (q[e[1:]] - q[e[:-1]]) / (e[1:] - e[:-1])[:, None, None]; y = np.arange(h)
    return p[y][:, x]
def save(p, f): h, w = p.shape[:2]; im = bpy.data.images.new('x', w, h, alpha=True); im.alpha_mode = 'CHANNEL_PACKED'; im.pixels.foreach_set(np.clip(p[::-1], 0, 1).astype(np.float32).ravel()); im.filepath_raw = f; im.file_format = 'PNG'; im.save(); bpy.data.images.remove(im)
# arkusz 2048×1024: ciało po lewej; po prawej głowa (0–576), włosy i rzęsy (576–960), parasol i telefon (960–1024)
ATLAS = {'body': (0, 0, 1024, 1024), 'head': (1024, 0, 1024, 576), 'opacity': (1024, 576, 1024, 384)}
def atlas(n, out):
    d = glob.glob(f'{D}Avatars/*/{n}/Textures')[0] + '/'; C = np.zeros((1024, 2048, 4), np.float32); N = np.zeros_like(C); N[:] = (.5, .5, 1, 1)
    for k, (x, y, w, h) in ATLAS.items():
        c = glob.glob(d + f'*{k}_color.tga'); m = glob.glob(d + f'*{k}_normal.tga')
        if c: C[y:y + h, x:x + w] = texture(c[0], w, h)
        if m: N[y:y + h, x:x + w] = texture(m[0], w, h)
    C[960:, 1024:] = (.8, .8, .8, 1); save(C, out + '_c.png'); save(N, out + '_n.png')
def place(uv, m, mats):
    k = next(q for q in ATLAS if q in str(mats[m]).lower()) if any(q in str(mats[m]).lower() for q in ATLAS) else 'body'; x, y, w, h = ATLAS[k]; u, v = np.clip(uv[:, 0], .002, .998), np.clip(1 - uv[:, 1], .002, .998); return np.c_[(x + u * w) / 2048, (y + v * h) / 1024]
def tube(L, r, k, uv):  # prosta rura: końce i promień
    V, F = [], []
    for i, p in enumerate(L):
        d = unit(np.array(L[min(i + 1, len(L) - 1)]) - np.array(L[max(i - 1, 0)])); x = unit(np.cross(d, [0, 1, .01])); y = np.cross(d, x)
        for j in range(k): t = j * 2 * np.pi / k; V.append(np.array(p) + r * (x * np.cos(t) + y * np.sin(t)))
    for i in range(len(L) - 1):
        for j in range(k): q = i * k + j; w = i * k + (j + 1) % k; F += [(q, w, q + k), (w, w + k, q + k)]
    return np.array(V), np.array(F), np.tile(uv, (len(V), 1))
def brolly(hand, head):  # parasol w pozycji użycia: trzonek z dłoni pochylony tak, by czasza była nad głową
    c = hand + [0, 0, 0]; U = lambda a: ((1024 + a * 1000 + 12) / 2048, 992 / 1024); V, F, T = [], [], []; n = 0
    def add(v, f, t):
        nonlocal n; V.append(v); F.append(np.array(f) + n); T.append(np.array(t)); n += len(v)
    top = np.array([head[0] * .75 + c[0] * .25, head[1] * .7 + c[1] * .3, head[2] + 43]); ax_ = unit(top - c); Ax = align(np.array([0, 0, 1.]), unit(ax_ * [.7, .7, 1])); add(*tube([c - ax_ * 9, c, c + (top - c) * .5, top, top + ax_ * 5], .55, 6, U(.95))); add(*tube([c - ax_ * 12, c - ax_ * 1], 1.4, 7, U(.95)))
    R_, K, M = 54, 8, 4; P = []; Q = []
    for i in range(R_ // 9 + 1):
        t = i / (R_ // 9)
        for j in range(K * M): a = j * 2 * np.pi / (K * M); rib = abs(((j / M + .5) % 1) - .5) * 2; r = R_ * t * (1 - .075 * t * (1 - rib) * 1.0); P.append([r * np.cos(a), r * np.sin(a), -17.5 * t ** 1.9 - 2.2 * t * (1 - rib) * 0 - 2.6 * t * t * (1 - rib)]); Q.append(U(.02 + .80 * t))
    P = np.array(P) @ Ax.T + top; f = []
    for i in range(R_ // 9):
        for j in range(K * M): q = i * K * M + j; w = i * K * M + (j + 1) % (K * M); f += [(q, w, q + K * M), (w, w + K * M, q + K * M)]
    add(P, f, Q); return np.concatenate(V), np.concatenate(F), np.concatenate(T)
def phone(c, x, y, z, s=(7.2, 14.6, .8)):  # skrzynka: x szerokość, y wysokość, z przód ekranu
    V, F, T = [], [], []
    for ax in range(3):
        for sg in (-1, 1):
            e = [x * s[0] / 2, y * s[1] / 2, z * s[2] / 2]; u, v = e[(ax + 1) % 3], e[(ax + 2) % 3]; n = len(V); V += [c + e[ax] * sg + p * u + q * v for p, q in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; F += [(n, n + 1, n + 2), (n, n + 2, n + 3)]; T += [((1024 + 1000) / 2048 if ax == 2 and sg > 0 else (1024 + 960) / 2048, (968 + 48 * (q > 0)) / 1024) for p, q in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    return np.array(V), np.array(F), np.array(T)
def normals(V, F): n = np.zeros_like(V); f = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); [np.add.at(n, F[:, k], f) for k in range(3)]; return unit(n)
def lods(V, F, Uv, Wc, W, ratios):  # V, F (trójkąty po narożnikach), Uv na narożnik, W wagi na wierzchołek
    me = bpy.data.meshes.new('m'); me.from_pydata(V.tolist(), [], F.tolist()); me.update(); ul = me.uv_layers.new(name='uv'); ul.data.foreach_set('uv', Uv.astype(np.float32).ravel()); o = bpy.data.objects.new('m', me); bpy.context.scene.collection.objects.link(o)
    for b in range(NB):
        g = o.vertex_groups.new(name=str(b))
        for v in np.nonzero(W[:, b] > .01)[0]: g.add([int(v)], float(W[v, b]), 'REPLACE')
    for p in me.polygons: p.use_smooth = True
    R = []
    for r in ratios:
        o.modifiers.clear(); m = o.modifiers.new('d', 'DECIMATE'); m.ratio = r; m.use_collapse_triangulate = True; e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()); q = e.to_mesh(); q.calc_loop_triangles(); T = np.array([t.loops[:] for t in q.loop_triangles]); Lv = np.array([l.vertex_index for l in q.loops]); X = np.array([v.co[:] for v in q.vertices]); N = np.array([v.normal[:] for v in q.vertices]); u = np.array([l.uv[:] for l in q.uv_layers[0].data]); w = np.zeros((len(X), NB), np.float32)
        for v in q.vertices:
            for g in v.groups: w[v.index, g.group] = g.weight
        R.append((X, N, T, Lv, u, w)); e.to_mesh_clear()
    bpy.data.objects.remove(o); return R
def pack(X, N, T, Lv, u, w):  # narożniki → niepowtarzalne wierzchołki; trzy najcięższe kości
    k = np.c_[Lv, (u * 65536).round().astype(np.int64)] if len(N) == len(X) else np.c_[Lv, (u * 65536).round().astype(np.int64), (N * 500).round().astype(np.int64)]; _, first, inv = np.unique(k, axis=0, return_index=True, return_inverse=True); inv = inv.reshape(-1); v = Lv[first]; top = np.argsort(-w, 1)[:, :3]; ww = np.take_along_axis(w, top, 1); s = ww.sum(1, keepdims=True); ww = np.where(s > .01, ww / np.maximum(s, .01), [1, 0, 0]); top = np.where(s > .01, top, IX['Head'])
    return dict(P=X[v].astype(np.float32), N=(N[v] if len(N) == len(X) else N[first]).astype(np.float32), uv=u[first].astype(np.float32), B=np.c_[top[v, 0] + 128 * top[v, 1], top[v, 2]].astype(np.float32), W=ww[v, :2].astype(np.float32), F=inv[T].astype(np.uint32))
def make(name, src, um):
    av = Avatar(src); z = av.z; zi = npz('f_idle_neutral_01' if av.fem else 'm_idle_neutral_01'); I = order(zi); q = zi['R'][0, I].astype(float); fingers = {b: q[IX[b[0] + ' Hand']].T @ q[IX[b]] for b in KEEP if 'Finger' in b}
    C = [clip(av, c, fingers, um) for c in CLIPS]; rest = av.R0; hand = 'L Hand' if um else 'R Hand'; h = IX[hand]; rows, meta, at = [], [], 0
    # rzecz w ręku ma własną kość: w ruchach bez niej zwija się do punktu w dłoni
    if um: R, P = C[4][1][0], C[4][2][0]; c = P[h] + R[h] @ rest[h].T @ (av.P0[IX['L Finger2']] - av.P0[h]) * .95; V, F, T = brolly(c, P[IX['Head']] + [3, 0, 8]); V = (V - P[h]) @ R[h] @ rest[h].T + av.P0[h]; props = (V, F, T)
    else:
        R, P = C[8][1][0], C[8][2][0]; hn = lambda s: IX[s + ' Hand']; tip = lambda s: P[IX[s + ' Finger2']]; both = np.linalg.norm(P[hn('L')] - P[hn('R')]) < 22; c = (tip('L') + tip('R')) / 2 + [1.5, 0, 2] if both else tip('R') + [1, -2, 2.5]; eye = P[IX['Head']] + [6, 0, 9]; zz = unit(eye - c); xx = unit(np.cross([0, 0, 1], zz)); yy = np.cross(zz, xx); V, F, T = phone(c, xx, yy, zz); V = (V - P[h]) @ R[h] @ rest[h].T + av.P0[h]; props = (V, F, T)
    for cname, R, P, fps, loop, move, prop in C:
        n = len(R); M = np.zeros((n + 1, NB, 3, 4)); S_ = R @ T_(rest); M[:n, :PROP, :, :3] = S_; M[:n, :PROP, :, 3] = P - np.einsum('tbij,bj->tbi', S_, av.P0); g = M[:n, h].copy()
        if prop in ('ucho', 'aparat'):  # telefon leży inaczej niż przy pisaniu: przy uchu albo przed twarzą
            Xc = props[0].mean(0); yy0, zz0 = (unit(props[0][i:i + 4].mean(0) - Xc) for i in (12, 20)); xx0 = np.cross(yy0, zz0)  # góra telefonu i przód ekranu, w kolejności ścian z phone()
            for t in range(n):
                hd = P[t, IX['Head']]; Hr = S_[t, IX['Head']]; lh, rh = P[t, IX['L Finger2']], P[t, IX['R Finger2']]
                if prop == 'ucho': near = rh if np.linalg.norm(rh - hd) < np.linalg.norm(lh - hd) else lh; sd = np.sign((near - hd) @ Hr[:, 1]); c = near * .6 + (hd + Hr @ [2, sd * 9, 3]) * .4; yy = unit(Hr @ [-.35, 0, 1.]); zz = unit(Hr @ [0, -sd, 0]); xx = np.cross(yy, zz)
                else: c = (lh + rh) / 2 + Hr @ [2, 0, 3]; zz = unit(hd + [6, 0, 9] - c); yy = unit(np.cross(zz, [0, 0, 1])); xx = np.cross(yy, zz)
                Q = np.stack([xx, yy, zz], 1) @ np.stack([xx0, yy0, zz0], 1).T; g[t, :, :3] = Q; g[t, :, 3] = c - Q @ Xc
        elif not um and prop != 'tel': g[:, :, 3] = np.einsum('tij,j->ti', g[:, :, :3], props[0].mean(0)) + g[:, :, 3]; g[:, :, :3] = 0
        M[:n, PROP] = g; M[n] = M[0] if loop else M[n - 1]; rows.append(M); meta.append(dict(name=cname, row=at, n=n, fps=fps, loop=loop, move=move)); at += n + 1
    A = np.concatenate(rows).astype(np.float32)
    # siatka: cztery poziomy, rzecz w ręku zostaje na trzech pierwszych
    N_ = [str(x).replace('Bip01 ', '') for x in z['names']]; to = []
    for i, b in enumerate(N_): to.append(IX[b] if b in IX else IX['Head'])
    W = np.zeros((len(z['V']), NB), np.float32); [np.add.at(W, (slice(None), t), z['W'][:, i]) for i, t in enumerate(to)]; V0, T0, Lv0, Uv0 = z['V'].astype(float), z['T'], z['Tv'], z['Uv'].astype(float); uv = np.zeros_like(Uv0)
    for m in range(len(z['mats'])): L = T0[z['Mt'] == m].ravel(); uv[L] = place(Uv0[L], m, z['mats'])
    T0 = T0[:, ::-1]; pv, pf, pt = props; pw = np.zeros((len(pv), NB), np.float32); pw[:, PROP] = 1; res = [pack(V0, z['N'], T0, Lv0, uv, W)]
    c = T0.ravel(); cv = Lv0[c].reshape(-1, 3); res += [pack(*q) for q in lods(V0, cv, uv[c], None, W, (.36, .12, .035))]; out = {}
    for i, q in enumerate(res):
        if i < 3: b = pack(pv, normals(pv, pf), pf, np.arange(len(pv)), pt, pw); n = len(q['P']); q = {k: np.concatenate([q[k], b[k] + (n if k == 'F' else 0)]).astype(q[k].dtype) for k in q}
        for k in q: out[f'L{i}{k}'] = q[k]
    np.savez(OUT + name + '.npz', anim=A, meta=np.array(meta, dtype=object), neck=av.P0[IX['Neck']], tall=V0[:, 2].max(), um=um, **out); atlas(src, OUT + name); print('##', name, src, 'klatek', len(A), 'kości', NB, 'trójkąty', [len(q['F']) for q in res], f'{A.nbytes / 1e6:.1f} MB', 'kroki', [round(float(m['move']), 1) for m in meta[:4]], 'odskok', np.round(meta[17]['move'][-1]).tolist())
if __name__ == '__main__':
    only = os.environ.get('KTO', '').split(); bpy.ops.wm.read_factory_settings(use_empty=True)
    for p in [q for q in PEOPLE if not only or q[0] in only][PART::PARTS]: make(*p)
