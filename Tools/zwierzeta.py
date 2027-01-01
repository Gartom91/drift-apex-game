# Zwierzęta w tej samej postaci co przechodnie (Tools/przechodnie.py): sarna i wróbel z Microsoft Rocketbox (MIT), lis i kruk – Alexei Ostapenko (CC-BY 4.0), gołąb – FourthGreen (CC-BY 4.0).
# Ruch: własne nagrania modeli, chód i bieg lisa – tomkranis (CC-BY 4.0), ruchy sarny – Quaternius (CC0). Wcześniej Tools/rocketbox_wyciag.py i Tools/zwierzeta_wyciag.py.
# blender -b --factory-startup -P Tools/zwierzeta.py -- <część> <ile części>  →  Intermediate/Export/folk/<zwierzę>.npz + _c.png + _n.png
import bpy, sys, os, glob, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import przechodnie as H
from przechodnie import unit, ortho, rz, T_, Z, D, OUT, save, lods, pack
def ry(t): c, s = np.cos(t), np.sin(t); return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
def rx(t): c, s = np.cos(t), np.sin(t); return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
inv = np.linalg.inv
class Rig:
    """Szkielet ustawiony w pozie stojącej: przód w stronę +x, miednica w x = y = 0, stopy na ziemi, cm. Macierze ruchu liczą się od tej pozy."""
    def __init__(s, n, act=None, ref=0, tall=None, long=None, face=None):
        z = s.z = np.load(Z + n + '.npz', allow_pickle=True); s.names = [str(x) for x in z['names']]; nb = len(s.names); s.par = z['par'].tolist()
        if 'rest' in z: s.rest = z['rest'].astype(float); s.A = {str(k): z['a_' + str(k)].astype(float) for k in z['acts']}
        else: s.rest = np.tile(np.eye(4), (nb, 1, 1)); s.rest[:, :3, :3] = z['R0']; s.rest[:, :3, 3] = z['P0']; s.A = {}
        R = s.A[act][ref] if act else np.tile(np.eye(4), (nb, 1, 1)); V = np.c_[z['V'], np.ones(len(z['V']))]; s.W = z['W'].astype(float); s.W /= np.maximum(s.W.sum(1, keepdims=True), 1e-6); Sk = np.einsum('vb,bij->vij', s.W, R); X = np.einsum('vij,vj->vi', Sk, V)[:, :3]; J = np.einsum('bij,bj->bi', R, s.rest[:, :, 3])[:, :3]
        p, h = J[s.find('Pelvis', 'Hip', 'Back')], J[s.find('Head')]; d = h - p; yaw = np.arctan2(d[1], d[0]) if face is None else face; G = np.eye(4); G[:3, :3] = rz(-yaw); k = (tall / np.ptp(X[:, 2])) if tall else long / np.ptp(X @ G[:3, :3].T, 0)[0]; G[:3, :3] *= k; G[:3, 3] = -(G[:3, :3] @ np.array([p[0], p[1], 0])); G[2, 3] = -np.percentile((X @ G[:3, :3].T)[:, 2], .3)
        s.G, s.Rf, s.k = G, R, k; s.V = X @ G[:3, :3].T + G[:3, 3]; s.J = J @ G[:3, :3].T + G[:3, 3]; L = np.einsum('vij->vij', Sk)[z['Tv']][:, :3, :3]; s.N = unit(np.einsum('lij,lj->li', L, z['N']) @ (G[:3, :3] / k).T)
    def find(s, *k): return next(i for q in k for i, n in enumerate(s.names) if q.lower() in n.lower())
    def native(s, act): return s.G @ s.A[act] @ inv(s.Rf) @ inv(s.G)
def part(M, a, b, step=1, loop=True, m=12):
    """Wycinek ruchu; w pętli koniec przechodzi płynnie w początek."""
    Q = M[a:b].copy()
    if loop:
        for i in range(m):
            w = (i + .5) / m; w = w * w * (3 - 2 * w)
            if b + i < len(M): Q[i] = M[b + i] * (1 - w) + M[a + i] * w
    return Q[::step]
def cycle(M, a, b, lo, hi):
    """Jedno uderzenie skrzydeł: para klatek o najbardziej podobnej pozie i ruchu."""
    best = (1e9, a, a + lo)
    for i in range(a, b - lo):
        for j in range(i + lo, min(i + hi, b - 1) + 1): d = np.abs(M[j, :, :3, :3] - M[i, :, :3, :3]).sum() + np.abs(M[j + 1, :, :3, :3] - M[i + 1, :, :3, :3]).sum(); best = min(best, (d, i, j))
    _, i, j = best; Q = M[i:j].copy(); n = j - i
    for t in range(n): w = t / n; Q[t] = M[i + t] * (1 - w) + (M[i + t] - (M[j] - M[i])) * w  # resztkowa różnica rozłożona równo
    print('   cykl skrzydeł', i, j, 'różnica', round(best[0], 2)); return Q
class Move:
    """Przeniesienie ruchu: obrót każdej kości względem pozy stojącej, a położenia z długości kości celu."""
    def __init__(s, dst, src, pairs, skip=()):
        s.d, s.s = dst, src; n = len(dst.names); s.m = [-1] * n
        for a, b in pairs.items():
            i = [k for k, x in enumerate(dst.names) if a in x]; j = [k for k, x in enumerate(src.names) if b in x]; assert i and j, (a, b); s.m[i[0]] = j[0]
        s.root = dst.find('Pelvis'); s.par = [dst.par[i] for i in range(n)]
        for i in range(n):
            while s.par[i] >= 0 and any(q in dst.names[s.par[i]] for q in skip): s.par[i] = dst.par[s.par[i]]
        s.order = sorted(range(n), key=s.depth)
    def depth(s, i): k = 0; return 0 if s.par[i] < 0 else 1 + s.depth(s.par[i])
    def up(s, i):  # kość bez pary idzie za najbliższym przodkiem z parą
        while i >= 0 and s.m[i] < 0: i = s.par[i]
        return s.m[i] if i >= 0 else -1
    def rots(s, M): R = np.tile(np.eye(3), (len(M), len(s.d.names), 1, 1)); [R.__setitem__((slice(None), i), ortho(M[:, s.up(i), :3, :3])) for i in range(len(s.d.names)) if s.up(i) >= 0]; return R
    def fk(s, R, root):
        J, P = s.d.J, np.zeros((len(R), len(s.d.names), 3))
        for i in s.order: p = s.par[i]; P[:, i] = root if i == s.root or p < 0 else P[:, p] + np.einsum('tij,j->ti', R[:, p], J[i] - J[p])
        for i in s.order:
            if i != s.root and s.par[i] < 0: P[:, i] = J[i]
        return P
    def pack(s, R, P): M = np.zeros((*R.shape[:2], 4, 4)); M[..., :3, :3] = R; M[..., :3, 3] = P - np.einsum('tbij,bj->tbi', R, s.d.J); M[..., 3, 3] = 1; return M
    def rootpath(s, M, kz=1): j = s.s.J[s.m[s.root]]; q = np.einsum('tij,j->ti', M[:, s.m[s.root]], np.r_[j, 1])[:, :3] - j; return s.d.J[s.root] + q * s.d.J[s.root][2] / j[2] * [1, 1, kz]
def bend(mv, R, chain, ang):  # dodatkowe zgięcie łańcucha (szyi) w dół, rozłożone na stawy; ang: kąt na klatkę
    R = R.copy(); n = len(chain); below = lambda i, c: i == c or (mv.par[i] >= 0 and below(mv.par[i], c))
    for c in chain:
        Q = np.array([ry(a / n) for a in np.broadcast_to(ang, len(R))]); ids = [i for i in range(len(mv.par)) if below(i, c)]; R[:, ids] = np.einsum('tij,tbjk->tbik', Q, R[:, ids])
    return R
def tuck(r, M, hips, ang=1.3):  # w locie nogi schowane pod ogonem
    M = M.copy(); par = r.par; below = lambda i, c: i == c or (par[i] >= 0 and below(par[i], c))
    for h in hips:
        i = r.find(h); ids = [k for k in range(len(par)) if below(k, i)]; J = np.einsum('tij,j->ti', M[:, i], np.r_[r.J[i], 1])[:, :3]; Q = np.tile(np.eye(4), (len(M), 1, 1)); Q[:, :3, :3] = ry(ang); Q[:, :3, 3] = J - J @ ry(ang).T; M[:, ids] = np.einsum('tij,tbjk->tbik', Q, M[:, ids])
    return M
def plant(P, J, feet, mode):  # stopy na ziemi: w chodzie najniższa stopa dotyka ziemi, w postoju wszystkie zostają na miejscu
    o = np.zeros((len(P), 3))
    if mode == 'stoi': o = -(P[:, feet] - J[feet]).mean(1); o[:, 2] = -(P[:, feet, 2] - J[feet, 2]).min(1)
    elif mode == 'chod': o[:, 2] = -(P[:, feet, 2] - J[feet, 2]).min(1)
    elif mode == 'bieg': o[:, 2] = -(P[:, feet, 2] - J[feet, 2]).min()
    return o
def stride(P, feet, fps):  # droga na cykl z prędkości stóp, które stoją na ziemi
    Q = np.concatenate([P, P[:1]]); v = -np.diff(Q[:, feet, 0], axis=0) * fps; z = (Q[:-1, feet, 2] + Q[1:, feet, 2]) / 2; z = z - z.min(0); g = z < np.maximum(np.ptp(z, 0) * .12, .6); v_ = v[g & (v > 0)]; return float(np.median(v_) * len(P) / fps)
def finish(name, rig, clips, tex, masked, ratios=(.5, .2, .07), only=None, width=1024, hand=None):
    used = [i for i in range(len(rig.names)) if rig.W[:, i].max() > .01]; n = len(used); H.NB = n; H.IX['Head'] = 0; rows, meta, at = [], [], 0
    for c, M, fps, loop, move in clips: A = M[:, used, :3, :]; A = np.concatenate([A, A[:1] if loop else A[-1:]]); rows.append(A); meta.append(dict(name=c, row=at, n=len(M), fps=fps, loop=loop, move=move)); at += len(A)
    A = np.concatenate(rows).astype(np.float32); z = rig.z; keep = np.isin(z['Mt'], only) if only is not None else np.ones(len(z['T']), bool); T = z['T'][keep][:, ::-1]; Tv = z['Tv']; uv = np.c_[z['Uv'][:, 0], 1 - z['Uv'][:, 1]].astype(float); uv = uv if uv.min() > -.01 and uv.max() < 1.01 else uv % 1; W = rig.W[:, used].astype(np.float32); out = {}
    res = [pack(rig.V, rig.N, T, Tv, uv, W)]; c = T.ravel(); cv = Tv[c].reshape(-1, 3); u_, inv_ = np.unique(cv, return_inverse=True); res += [pack(*q) for q in lods(rig.V[u_], inv_.reshape(-1, 3), uv[c], None, W[u_], ratios)]
    for i, q in enumerate(res):
        for k in q: out[f'L{i}{k}'] = q[k]
    np.savez(OUT + name + '.npz', anim=A, meta=np.array(meta, dtype=object), tall=rig.V[:, 2].max(), um=0, masked=masked, **out); col, nrm = tex(width); save(col, OUT + name + '_c.png'); save(nrm, OUT + name + '_n.png')
    print('##', name, 'klatek', len(A), 'kości', n, 'trójkąty', [len(q['F']) for q in res], f'{A.nbytes / 1e6:.2f} MB', 'rozmiar', np.ptp(rig.V, 0).round(1), 'ruchy', [(m['name'], m['n'], m['fps'], m['move'] and round(float(m['move']), 1)) for m in meta])
def image(f, w):
    im = bpy.data.images.load(f); W, Hh = im.size; p = np.empty(W * Hh * 4, np.float32); im.pixels.foreach_get(p); p = p.reshape(Hh, W, 4)[::-1].copy(); bpy.data.images.remove(im)
    while p.shape[1] >= 2 * w: p = (p[::2, ::2] + p[1::2, ::2] + p[::2, 1::2] + p[1::2, 1::2]) / 4
    return p
def tex(c, n, alpha, recolor=None):
    def f(w):
        C = image(c, w)
        if not alpha: C[..., 3] = .25
        if recolor: C = recolor(C)
        if n: N = image(n, w); N[..., 3] = 1
        else:  # wypukłość z jasności
            L = C[..., :3].mean(-1); gx, gy = np.gradient(L, axis=1), np.gradient(L, axis=0); N = np.stack([-gx * 3, gy * 3, np.ones_like(L)], -1); N = np.concatenate([unit(N) * .5 + .5, np.ones_like(L)[..., None]], -1)
        return C, N.astype(np.float32)
    return f
G = D + 'Zwierzeta/'; RB = lambda n, k: glob.glob(f'{D}Animals/{n}/Textures/*{k}.tga')[0]
LEG = lambda a, b, s, x: {f'{a}{s} {p}': b(x, q) for p, q in ()}
def fox():
    r = Rig('z_lis', 'Waking_Up', 400, tall=52); k = Rig('z_khronos_fox', 'Survey', 0, tall=52); M = r.native('Waking_Up'); pr = {'Pelvis': 'b_Hip', 'Fox_ Spine_': 'b_Spine01', 'Spine1': 'b_Spine02', 'Fox_ Neck_': 'b_Neck', 'Head': 'b_Head', 'Fox_ Tail_': 'b_Tail01', 'Tail2': 'b_Tail02', 'Tail4': 'b_Tail03'}
    for a, b in (('L', 'Left'), ('R', 'Right')): pr.update({f'{a} UpperArm': f'b_{b}UpperArm', f'{a} Forearm': f'b_{b}ForeArm', f'{a} Hand': f'b_{b}Hand', f'{a} Thigh': f'b_{b}Leg01', f'{a} Calf': f'b_{b}Leg02', f'{a} HorseLink': f'b_{b}Foot01', f'{a} Foot_': f'b_{b}Foot02'})
    mv = Move(r, k, pr); feet = [i for i, x in enumerate(r.names) if ('Finger0' in x or ' Foot' in x) and '_end' not in x]; C = [('lezy', part(M, 10, 110, 2), 15, 1, None), ('stoi', part(M, 300, 520, 2), 15, 1, None), ('wstaje', part(M, 226, 300, 1, False), 30, 0, None)]
    for c, a, mode, f in (('chod', 'Walk', 'chod', 30), ('bieg', 'Run', 'bieg', 30)): S = k.native(a)[:-1]; R = mv.rots(S); P = mv.fk(R, mv.rootpath(S) * [1, 1, 1]); o = plant(P, r.J, feet, mode); o[:, :2] -= P[:, mv.root, :2].mean(0); P += o[:, None]; C.append((c, mv.pack(R, P), f, 1, stride(P, feet, f) * (1.35 if mode == 'bieg' else 1)))
    S = C[1][1]; R = ortho(S[:, :, :3, :3]); P0 = np.einsum('tbij,bj->tbi', S, np.c_[r.J, np.ones(len(r.J))])[..., :3]; neck = [r.find(q) for q in ('Fox_ Neck_', 'Neck1', 'Neck2')]; nose = np.argmax(r.V[:, 0] - r.V[:, 2] * .1); lo = 1.15 + .12 * np.sin(np.arange(len(R)) * 2 * np.pi / len(R) * 4); R = bend(mv, R, neck, lo); C.append(('weszy', mv.pack(R, mv.fk(R, P0[:, mv.root])), 15, 1, None))
    finish('lis', r, C, tex(G + 'lis_Image_0.png', G + 'lis_Image_2.png', False), 0, only=[0])
def deer():
    r = Rig('Deer_Roe_Tabby_01', tall=104); k = Rig('z_q_lania', 'Idle', 0, tall=130, face=None); pr = {'Pelvis': 'Back', 'deer Spine': 'Torso', 'Spine1': 'Torso2', 'Spine2': 'Torso3', 'deer Neck': 'Neck1', 'Neck1': 'Neck2', 'Neck2': 'Neck3', 'Head': 'Head', 'Ear L': 'Ear2.L', 'Ear R': 'Ear2.R'}
    for a in 'LR': pr.update({f'{a} Clavicle': f'FrontShoulder.{a}', f'{a} UpperArm': f'FrontUpperLeg.{a}', f'{a} Forearm': f'FrontUpperLeg.{a}', f'{a} Hand': f'FrontLowerLeg.{a}', f'{a} Finger0': f'FF.{a}', f'{a} Thigh': f'BackLeg.{a}', f'{a} Calf': f'BackUpperLeg.{a}', f'{a} Foot': f'BackLowerLeg.{a}', f'{a} Toe0': f'FFB.{a}'})
    mv = Move(r, k, pr); feet = [i for i, x in enumerate(r.names) if 'Finger0' in x or 'Toe0' in x]; neck = [r.find(q) for q in ('deer Neck', 'Neck1', 'Neck2')]; C = []; J = np.c_[r.J, np.ones(len(r.J))]
    nose = np.argsort(-(r.V[:, 0] - .5 * np.abs(r.V[:, 1])))[:12]; muzzle = lambda M: np.einsum('tij,vj->tvi', M[:, r.find('Head')], np.c_[r.V[nose], np.ones(len(nose))])[..., 2].min(1)
    for c, a, mode, st, b in (('stoi', 'Idle', 'stoi', 2, 101), ('czuwa', 'Idle_2', 'stoi', 2, 101), ('je', 'Eating', 'stoi', 2, 181), ('plosz', 'Idle_HitReact_Left', 'stoi', 1, 15), ('chod', 'Walk', 'chod', 1, 36), ('galop', 'Gallop', 'bieg', 1, 16), ('skok', 'Gallop_Jump', 'bieg', 1, 43)):
        S = k.native(a)[:b]; S = S[:-1] if c != 'plosz' else S; R = mv.rots(S)
        head = r.find('Head'); up = {'stoi': -.55, 'czuwa': -.75, 'chod': -.35, 'galop': -.45, 'skok': -.5}.get(c)
        if up: q = R[:, head].copy(); R = bend(mv, R, neck, up); below = [i for i in range(len(r.par)) if i == head or r.par[i] == head]; R[:, below] = np.einsum('ij,tbjk->tbik', ry(-up * .85), R[:, below])
        if c == 'je': still = mv.rots(k.native('Idle')[:1]); hold = [i for i, x in enumerate(r.names) if not any(q in x for q in ('deer Neck', 'Neck1', 'Neck2', 'Head', 'Ear', 'Xtra'))]; R[:, hold] = still[:, hold]
        if c == 'je':  # szyja sarny jest dłuższa niż w nagraniu: pysk ma sięgnąć trawy, ale nie wejść w ziemię
            S = np.tile(k.native('Idle')[:1], (len(S), 1, 1, 1)); M0 = mv.pack(R, mv.fk(R, mv.rootpath(S))); z0 = muzzle(M0); dn = np.clip((z0.max() - z0) / np.ptp(z0), 0, 1); lo, hi = -1.2, 2.4
            for _ in range(22):
                mid = (lo + hi) / 2; M1 = mv.pack(bend(mv, R, neck, mid * dn), mv.fk(bend(mv, R, neck, mid * dn), mv.rootpath(S))); lo, hi = (mid, hi) if np.percentile(muzzle(M1), 15) > 2.5 else (lo, mid)
            R = bend(mv, R, neck, lo * dn); print('   szyja', round(lo, 2))
        P = mv.fk(R, mv.rootpath(S)); o = plant(P, r.J, feet, mode)
        if mode != 'stoi': o[:, :2] -= P[:, mv.root, :2].mean(0)
        P += o[:, None]; C.append((c, mv.pack(R, P)[::st], 30 / st, int(c not in ('plosz', 'skok')), stride(P, feet, 30) * (1.45 if mode == 'bieg' else 1) if mode != 'stoi' else None))
    finish('sarna', r, C, tex(RB('Deer_Roe_Tabby_01', 'color'), RB('Deer_Roe_Tabby_01', 'bump'), False), 0)
def crowrig(L=48): return Rig('z_kruk', 'TakeOff', 0, long=L)
def crow():
    r = crowrig(); M = r.native('TakeOff'); print('   tabela skrzydeł', np.round(M[205:300:3, r.find('L Forearm'), 2, 1], 2).tolist())
    C = [('stoi', part(M, 106, 138, 1), 24, 1, None), ('dziobie', part(M, 38, 104, 1), 24, 1, None), ('start', part(M, 203, 218, 1, False), 30, 0, None), ('lot', tuck(r, cycle(M, 214, 264, 8, 22), ('L Thigh', 'R Thigh')), 30, 1, None), ('szybuje', tuck(r, part(M, 268, 290, 2, True, 6), ('L Thigh', 'R Thigh')), 15, 1, None)]; finish('kruk', r, C, tex(G + 'kruk_Image_0.png', G + 'kruk_Image_2.png', True), 1)
    def brown(C):  # ten sam ptak jako myszołów: brązowy grzbiet, jasne plamy na piórach
        L = C[..., :3].mean(-1, keepdims=True); L = L / max(1e-3, np.percentile(L, 90)); h, w = L.shape[:2]; y, x = np.mgrid[0:h, 0:w] / h; bars = .5 + .5 * np.sin(np.hypot(x - .31, y - .02) * 130); a = np.array([.20, .125, .075]) * (.55 + .9 * L) + np.array([.34, .27, .19]) * (bars[..., None] * .35 * np.clip(L, 0, 1)); return np.concatenate([np.clip(a, 0, 1), C[..., 3:]], -1).astype(np.float32)
    r = crowrig(56); i = r.find('L Forearm'); finish('jastrzab', r, [('szybuje', tuck(r, part(r.native('TakeOff'), 268, 290, 2, True, 6), ('L Thigh', 'R Thigh')), 15, 1, None), ('lot', tuck(r, cycle(r.native('TakeOff'), 214, 264, 8, 22), ('L Thigh', 'R Thigh')), 30, 1, None)], tex(G + 'kruk_Image_0.png', G + 'kruk_Image_2.png', True, brown), 1)
BIRD = {'Pelvis': 'Pelvis', 'Neck': 'Neck', 'Head': 'Head'}
def perch(r, mv, M, feet, a, b):  # siedzący ptak: ruch kruka, stopy na miejscu
    S = part(M, a, b, 1); R = mv.rots(S); P = mv.fk(R, mv.rootpath(S)); P += plant(P, r.J, feet, 'stoi')[:, None]; return mv.pack(R, P)
def pigeon():
    c = crowrig(); M = c.native('TakeOff'); r = Rig('z_golab', 'Take_001', 0, long=33); N = r.native('Take_001'); pr = {'Pelvis': 'Pelvis', 'Bip01Spine_': 'CROW_ Spine', 'Bip01Neck_': 'Neck', 'Head': 'Head'}
    for s in 'LR': pr.update({f'{s}Calf': f'{s} Calf', f'{s}HorseLink': f'{s} HorseLink', f'{s}Foot': f'{s} Foot', f'{s}UpperArm_0': 'CROW_ Spine', })
    mv = Move(r, c, pr, skip=('Thigh', 'Clavicle')); feet = [i for i, x in enumerate(r.names) if 'Foot' in x]; C = [('stoi', perch(r, mv, M, feet, 106, 138), 24, 1, None), ('dziobie', perch(r, mv, M, feet, 38, 104), 24, 1, None), ('start', part(N, 2, 18, 1, False), 30, 0, None), ('lot', tuck(r, cycle(N, 17, 46, 7, 18), ('LCalf', 'RCalf')), 30, 1, None)]
    Q = C[3][1]; p = r.find('Pelvis'); Q[:, :, :3, 3] -= np.einsum('ij,j->i', Q[:, p].mean(0), np.r_[r.J[p], 1])[:3] - r.J[p]; finish('golab', r, C, tex(G + 'golab_Image_0.png', None, True), 1, width=512); return r, N
def sparrow():
    c = crowrig(); M = c.native('TakeOff'); g = Rig('z_golab', 'Take_001', 0, long=33); N = g.native('Take_001'); r = Rig('Bird_Sparrow_01', long=17); pr = {'Pelvis': 'Pelvis', 'sparrow Spine': 'CROW_ Spine', 'Neck': 'Neck', 'Head': 'Head', 'L Thigh': 'L Thigh', 'R Thigh': 'R Thigh'}
    for s in 'LR': pr.update({f'{s} {q}': f'{s} {q}' for q in ('Calf', 'HorseLink', 'Foot')}); pr[f'{s} Clavicle'] = 'CROW_ Spine'
    mv = Move(r, c, pr); feet = [i for i, x in enumerate(r.names) if x.endswith(' Foot')]; C = [('stoi', perch(r, mv, M, feet, 106, 138), 24, 1, None), ('dziobie', perch(r, mv, M, feet, 38, 104), 24, 1, None)]
    pf = {'Pelvis': 'Pelvis', 'sparrow Spine': 'Spine_', 'Spine1': 'Spine1', 'Neck': 'Neck_', 'Head': 'Head'}
    for s in 'LR': pf.update({f'{s} UpperArm': f'{s}UpperArm_0', f'{s} Forearm': f'{s}UpperArm_1', f'{s} Hand': f'{s}ForeArm', f'{s} Finger0': f'{s}Hand', f'{s} Clavicle': 'Spine1'})
    mf = Move(r, g, pf); S = cycle(N, 17, 46, 7, 18); R = mf.rots(S); C.append(('lot', tuck(r, mf.pack(R, mf.fk(R, np.tile(r.J[mf.root], (len(R), 1)))), ('L Thigh', 'R Thigh')), 30, 1, None)); finish('wrobel', r, C, tex(RB('Bird_Sparrow_01', 'color'), RB('Bird_Sparrow_01', 'bump'), False), 0, width=512)
if __name__ == '__main__':
    bpy.ops.wm.read_factory_settings(use_empty=True); only = os.environ.get('KTO', '').split()
    for n, f in [q for q in (('lis', fox), ('sarna', deer), ('kruk', crow), ('golab', pigeon), ('wrobel', sparrow)) if not only or q[0] in only][H.PART::H.PARTS]: f()
