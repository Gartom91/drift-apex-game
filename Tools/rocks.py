# Głazy: wielościan ścięty płaszczyznami, z warstwami, pęknięciami i chropowatością, w wymiarach brył z oryginału (r1_0…r1_5).
# "C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" -X utf8 Tools/rocks.py
import json, struct, time, numpy as np
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
def sphere(k):
    g = (1 + 5 ** .5) / 2; P = unit(np.array([[-1, g, 0], [1, g, 0], [-1, -g, 0], [1, -g, 0], [0, -1, g], [0, 1, g], [0, -1, -g], [0, 1, -g], [g, 0, -1], [g, 0, 1], [-g, 0, -1], [-g, 0, 1]], float)); F = np.array([[0, 11, 5], [0, 5, 1], [0, 1, 7], [0, 7, 10], [0, 10, 11], [1, 5, 9], [5, 11, 4], [11, 10, 2], [10, 7, 6], [7, 1, 8], [3, 9, 4], [3, 4, 2], [3, 2, 6], [3, 6, 8], [3, 8, 9], [4, 9, 5], [2, 4, 11], [6, 2, 10], [8, 6, 7], [9, 8, 1]])
    for _ in range(k): E = np.sort(np.r_[F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]], 1); U, inv = np.unique(E, axis=0, return_inverse=True); m = len(P) + inv.ravel().reshape(3, -1); P = np.r_[P, unit(P[U[:, 0]] + P[U[:, 1]])]; a, b, c = F.T; F = np.r_[np.c_[a, m[0], m[2]], np.c_[m[0], b, m[1]], np.c_[m[2], m[1], c], np.c_[m[0], m[1], m[2]]]
    return P, F
def noise(p, seed):
    i = np.floor(p).astype(np.int64); f = p - i; f = f * f * (3 - 2 * f); v = 0
    for k in range(8): o = np.array([k & 1, k >> 1 & 1, k >> 2 & 1]); q = i + o; h = (q[:, 0] * 374761393 + q[:, 1] * 668265263 + q[:, 2] * 2147483647 + seed * 1274126177) & 0xffffffff; h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff; h = (h ^ (h >> 16)) & 0xffff; v = v + h / 65535. * np.prod(np.where(o, f, 1 - f), 1)
    return v * 2 - 1
def fbm(p, seed, n, ridge=False): return sum((1 - 2 * np.abs(noise(p * 2 ** k, seed + k)) if ridge else noise(p * 2 ** k, seed + k)) * .5 ** k for k in range(n))
def rock(seed, lo, hi, k=6):
    r = np.random.default_rng(seed); D, F = sphere(k); size = hi - lo; n = unit(r.normal(0, 1, (13, 3)) * [1, 1, .8]); h = r.uniform(.58, .98, 13); q = np.maximum(D @ n.T, 1e-3) / h; R = 1 / (np.sum(q ** 44, 1) ** (1 / 44) + 1e-6); R = np.minimum(R, 1.35); P = D * R[:, None]
    ax = unit(np.array([r.normal(0, .25), r.normal(0, .25), 1.])); z = P @ ax * r.uniform(4.5, 6.5) + fbm(P * 1.3, seed, 2) * .5; f = z - np.floor(z); lay = np.where(f < .86, f / .86, (1 - f) / .14) * (.4 + .6 * (noise(np.stack([np.floor(z)] * 3, 1) * 1.37, seed + 3) * .5 + .5)); R = R + .016 * lay + .045 * fbm(P * 1.5, seed + 5, 3) + .010 * fbm(P * 6, seed + 9, 3, True) + .007 * fbm(P * 17, seed + 17, 4)
    crack = np.zeros(len(P))
    for _ in range(4): m = unit(r.normal(0, 1, 3)); d = np.abs(P @ m - r.uniform(-.45, .45) + .05 * fbm(P * 3, seed + 31, 3)); w = r.uniform(.010, .022); g = np.exp(-(d / w) ** 2) * np.clip(noise(P * 1.7, seed + 40) * 2.2 + .5, 0, 1); crack = np.maximum(crack, g)
    P = D * (R - .055 * crack)[:, None]; P = (P - P.min(0)) / np.ptp(P, axis=0) * size + lo; e = P[F]; nr = np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]); N = np.zeros_like(P); [np.add.at(N, F[:, j], nr) for j in range(3)]; N = unit(N); N *= np.sign(np.mean(np.sum(N * D, 1)))
    # wklęsłość: różnica względem średniej z sąsiadów na dwóch skalach; w zagłębieniach zbiera się brud
    A = np.zeros(len(P)); X = P.copy(); E = np.r_[F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]; deg = np.bincount(E[:, 0], minlength=len(P))
    for it in range(24): Y = np.stack([np.bincount(E[:, 0], X[E[:, 1], j], len(P)) for j in range(3)], 1) / deg[:, None]; X = Y
    A = np.sum((X - P) * N, 1) / np.mean(size); A = np.clip(.5 - A * 38, 0, 1); return P, N, F, A, crack
SIZE = [((-168.6, -109.7, -62.9), (160., 109.3, 79.)), ((-157., -136.8, -44.5), (158.2, 124.6, 77.9)), ((-100.2, -105.8, -38.6), (101.3, 101.3, 68.2)), ((-87.6, -115.8, -64.5), (106.6, 92.1, 106.3)), ((-131., -93.5, -55.7), (162.3, 83.4, 60.9)), ((-146.1, -90.2, -50.4), (125.6, 116.8, 70.4))]
def main():
    t0 = time.time(); blob, head, at = [], {'meshes': []}, 0
    def put(a): nonlocal at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
    for i, (lo, hi) in enumerate(SIZE):
        P, N, F, A, K = rock(700 + i * 13, np.array(lo), np.array(hi)); w = np.sign(np.sum(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]) * N[F[:, 0]], 1).mean()); F = F[:, ::-1] if w > 0 else F; c = np.c_[A, K, np.zeros(len(A))]; g = lambda x: x.astype(np.float32)
        head['meshes'].append({'name': f'r1_{i}', 'mat': 'boulder', 'v': len(P), 'i': F.size, 'pos': put(g(P)), 'nor': put(g(N)), 'uv': [put(g(np.c_[P[:, 0], P[:, 1]] / 100))], 'col': put(np.c_[np.round(np.sqrt(np.clip(c, 0, 1)) * 255), np.full(len(c), 255)].astype(np.uint8)), 'idx': put(F.astype(np.uint32).ravel())}); print(f'r1_{i} {len(F)} trójkątów, wklęsłość {np.percentile(A, [5, 50, 95]).round(2)}')
    j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open('Intermediate/Export/rocks.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob)); print(f'{at / 1e6:.1f} MB, {time.time() - t0:.1f} s')
if __name__ == '__main__': main()
