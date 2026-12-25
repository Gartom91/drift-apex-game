# Pojedyncze liście klonu, grudki ziemi i kępki trawy z korzeniami: siatki do efektów spod kół.
# PYTHONUTF8=1 "C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" Tools/fx.py
import json, struct, sys, os, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from trees import leaf_maple, leaf_oval, unit; from rocks import sphere, fbm
C = np.array([[0, 0, 1.], [-1, 0, 0], [0, 1, 0]])
def normals(P, F): n = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); N = np.zeros_like(P); [np.add.at(N, F[:, k], n) for k in range(3)]; return unit(N)
def finer(P, F):  # podział trójkątów, żeby blaszka dała się wygiąć
    E = np.sort(np.r_[F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]], 1); U, inv = np.unique(E, axis=0, return_inverse=True); m = len(P) + inv.ravel().reshape(3, -1); a, b, c = F.T; return np.r_[P, (P[U[:, 0]] + P[U[:, 1]]) / 2], np.r_[np.c_[a, m[0], m[2]], np.c_[m[0], b, m[1]], np.c_[m[2], m[1], c], np.c_[m[0], m[1], m[2]]]
def leaf(shape, curl, twist, size):
    P, F = finer(*shape); uv = np.c_[P[:, 0] * .5 + .5, P[:, 1]]; x, y = P[:, 0], P[:, 1] - .45; z = P[:, 2] + curl * x * x + .30 * curl * y * y + twist * x * y; S = np.linspace(0, 1, 5); w = .012; st = np.array([[s * q, -.42 * k, .10 * k * k] for k in S for s, q in ((-1, w), (1, w))]); sf = np.array([[2 * k, 2 * k + 1, 2 * k + 3] for k in range(4)] + [[2 * k, 2 * k + 3, 2 * k + 2] for k in range(4)]); n = len(P)
    Q = np.r_[np.c_[x, P[:, 1], z], st] - [0, .4, 0]; F = np.r_[F, sf + n]; Q = np.c_[Q[:, 0], Q[:, 2], -Q[:, 1]] * size; N = normals(Q, F); N *= np.sign(N[:, 1].mean()) or 1; Q[:, 1] -= Q[:, 1].min(); wood = np.r_[np.zeros(n), np.ones(len(st))]; return Q, N, np.r_[uv, np.zeros((len(st), 2))], np.c_[wood, np.full(len(Q), .5)], np.where(wood[:, None] > 0, [.20, .12, .07], [.36, .36, .26]), F
def lump(seed, k=2):
    D, F = sphere(k); R = 1 + .26 * fbm(D * 1.7, seed, 3) + .12 * fbm(D * 5, seed + 9, 2, True); P = D * R[:, None] * [1.15, .8, 1]; F = F if np.sum(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]) * D[F[:, 0]]) > 0 else F[:, ::-1]; c = np.clip(.95 + .5 * fbm(D * 4, seed + 3, 2), .5, 1.0)[:, None] * [1, 1, 1]; return P, normals(P, F), D[:, :2] * .5 + .5, np.zeros((len(P), 2)), c, F
def tuft(seed):
    r = np.random.default_rng(seed); P, N, uv, w, c, F = lump(seed); P = P * [.7, .5, .7]; c = c * [.55, .36, .22]; Ps, Ns, Us, Ws, Cs, Fs, k = [P], [N], [uv], [w], [c], [F], len(P)
    for i in range(17):
        a = r.uniform(0, 6.28); l = r.uniform(1.4, 3.1); s = r.uniform(.045, .085); b = r.uniform(.3, .95); d, e = np.array([np.cos(a), 0, np.sin(a)]), np.array([-np.sin(a), 0, np.cos(a)]); t = np.linspace(0, 1, 5); mid = d * (.12 + r.uniform(0, .3) + b * t ** 2)[:, None] + np.array([0, 1., 0]) * (.15 + l * (t - .32 * b * t ** 2.4))[:, None]; W = s * (1 - t ** 1.6)[:, None] + .004; p = np.stack([mid - e * W, mid + e * W], 1).reshape(-1, 3); f = np.array([q for j in range(4) for q in ([2 * j, 2 * j + 1, 2 * j + 3], [2 * j, 2 * j + 3, 2 * j + 2])]); Ps.append(p); Ns.append(np.broadcast_to(unit(d * .4 + [0, .9, 0]), p.shape)); Us.append(np.repeat(np.c_[t, t], 2, 0)); Ws.append(np.zeros((len(p), 2))); Cs.append(np.repeat((.55 + .45 * t)[:, None], 2, 0) * [1, 1, .92]); Fs.append(f + k); k += len(p)
    return [np.concatenate(x) for x in (Ps, Ns, Us, Ws, Cs, Fs)]
blob, head, at = [], {'meshes': []}, 0
def put(a): global at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
f32 = lambda x: np.asarray(x).astype(np.float32); M = leaf_maple(); O = leaf_oval(.33, .5, 5, .12)
for name, mat, (P, N, uv, w, c, F) in [('leaf_0', 'fx_leaf', leaf(M, .55, .25, .088)), ('leaf_1', 'fx_leaf', leaf(M, -.42, -.4, .078)), ('leaf_2', 'fx_leaf', leaf(O, .9, .5, .072)), ('lump', 'fx_clod', lump(5)), ('tuft', 'fx_clod', tuft(8))]:
    col = np.c_[np.round(np.sqrt(np.clip(c, 0, 1)) * 255), np.full(len(c), 255)].astype(np.uint8) # zamiana układów sama odwraca kolejność wierzchołków
    head['meshes'].append({'name': name, 'mat': mat, 'v': len(P), 'i': int(F.size), 'pos': put(f32(P @ C.T * 100)), 'nor': put(f32(N @ C.T)), 'uv': [put(f32(uv)), put(f32(w))], 'col': put(col), 'idx': put(F.astype(np.uint32).ravel())}); print(name, len(F), 'trójkątów, rozmiar', np.ptp(P, axis=0).round(3))
j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open('Intermediate/Export/fx.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob))
