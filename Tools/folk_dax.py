# Składa postacie z Intermediate/Export/folk/*.npz w Intermediate/Export/folk.dax (siatki, kości, ruch) i Source/DriftApex/DriftFolk.inl (spis ruchów dla gry).
# <python Blendera> Tools/folk_dax.py   Przedtem Tools/przechodnie.py i Tools/zwierzeta.py.
import os, json, struct, numpy as np
H = os.path.abspath(os.path.join(os.path.dirname(__file__), '..')).replace('\\', '/') + '/'; E = H + 'Intermediate/Export/'
MEN = 'k_skora k_marynarka k_sweter k_kardigan k_zakiet k_bluzka k_biuro m_plaszcz m_kaptur m_kamizelka m_kurtka m_dres m_dzins m_bluza m_garnitur m_biuro'.split(); BEASTS = 'kruk wrobel golab jastrzab sarna lis'.split()
REACH = dict(kruk=80, wrobel=45, golab=70, jastrzab=150, sarna=190, lis=130); FLIP = {'lis', 'kruk', 'jastrzab', 'golab'}  # promień granic w cm (z rozpostartymi skrzydłami i zapasem dla śledzenia promieni); mapy wypukłości z zielonym w górę
ROUGH = dict(kruk=.55, wrobel=.72, golab=.66, jastrzab=.7, sarna=.84, lis=.86); KIND = dict(kruk=2, wrobel=2, golab=2, jastrzab=2, sarna=1, lis=1)
unit = lambda v: v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-9); st = lambda a, b, x: np.clip((x - a) / (b - a), 0, 1) ** 2 * (3 - 2 * np.clip((x - a) / (b - a), 0, 1))
SG = -1  # kolejność wierzchołków trójkąta, jakiej oczekuje import: normalna wychodzi z tej strony, z której biegną zgodnie z zegarem
blob, at, head, inl = [], 0, {'meshes': [], 'folk': []}, []
def put(a, t):
    global at; b = np.ascontiguousarray(a).astype(t).tobytes(); b += b'\0' * (-len(b) % 16); o = at; blob.append(b); at += len(b); return o
def pigeon(P):  # miejski gołąb: łupkowa głowa, mieniąca się szyja, jasne skrzydła z dwiema pręgami, ciemny koniec ogona
    x, y, z = P.T; c = np.tile([.25, .28, .33], (len(P), 1)); side = np.abs(y); neck = st(8, 11, x) * (1 - st(13.5, 15.5, x)) * st(8, 14, z); hd = st(13.5, 15.5, x); c = c * (1 - hd[:, None]) + np.array([.14, .16, .21]) * hd[:, None]; g = .5 + .5 * np.sin(z * 1.6 + y); c = c * (1 - neck[:, None]) + (np.array([.07, .24, .16]) * g[:, None] + np.array([.22, .11, .25]) * (1 - g[:, None])) * neck[:, None]
    wing = st(3.6, 5, side) * (1 - st(6, 9, x)); c = c * (1 - wing[:, None]) + np.array([.33, .36, .41]) * wing[:, None]
    for a, w in ((-3.5, 1.7), (-8., 1.9)): k = wing * (1 - st(w * .6, w, np.abs(x - a))); c = c * (1 - k[:, None]) + .07 * k[:, None]
    t = (1 - st(-15.5, -13.5, x)); c = c * (1 - t[:, None]) + .10 * t[:, None]; leg = 1 - st(3, 5, z); return (c / .72) * (1 - leg[:, None]) + leg[:, None]
def clips(z): return [dict(m) for m in z['meta']]
hop = {}
for name in MEN + BEASTS:
    z = np.load(E + 'folk/' + name + '.npz', allow_pickle=True); man = name in MEN; um = int(z['um']); A = z['anim'].astype(np.float64); nb = A.shape[1]; mid = 95. if man else float(z['tall']) * .5; c = np.array([0, 0, mid]); A[:, :, :, 3] += np.einsum('tbij,j->tbi', A[:, :, :, :3], c) - c
    M = clips(z); T = np.zeros((len(A), nb * 3, 4), np.float32); T[:] = A.reshape(len(A), nb * 3, 4); Lo = []
    for i in range(4):
        P, N, uv, B, W, F = (z[f'L{i}{k}'] for k in ('P', 'N', 'uv', 'B', 'W', 'F')); F = F.reshape(-1, 3).astype(np.int64); s = np.sign((np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]) * (N[F[:, 0]] + N[F[:, 1]] + N[F[:, 2]])).sum(1)); G = np.sign(s.sum()); F = F if G * SG > 0 else F[:, ::-1]
        t = uv[F].mean(1); soft = ((t[:, 0] > .5) & (t[:, 1] > .5625) & ((t[:, 1] < .9375) | bool(um))) if man else np.full(len(F), bool(int(z['masked']))); F = np.concatenate([F[~soft], F[soft]]); col = np.full((len(P), 4), 127, np.uint8)
        if name == 'golab': col[:, :3] = np.clip(np.round(pigeon(P) * 127.5), 0, 255)
        Lo.append(dict(v=len(P), i=int(F.size), cut=int((~soft).sum() * 3), pos=put(P, np.float32), nor=put(unit(N), np.float32), uv=[put(uv, np.float32), put(B, np.float32), put(W, np.float32)], col=put(col, np.uint8), idx=put(F, np.uint32)))
    reach = 190 if man else REACH[name]
    head['folk'].append(dict(name=name, man=int(man), um=um, w=nb * 3, h=len(A), anim=put(T, np.float16), lods=Lo, mid=mid, head=5 if man else -1, neck=[float(q) for q in z['neck']] if man else [0, 0, 0], reach=reach, flip=int(name in FLIP), rough=.7 if man else ROUGH[name], kind=0 if man else KIND[name]))
    row = lambda m: '{%d, %d, %.1ff, %s, %.4ff}' % (m['row'], m['n'], m['fps'], 'true' if m['loop'] else 'false', 0 if m['move'] is None or np.ndim(m['move']) else float(m['move']) / 100)
    inl.append(f'static const FFolkClip Clip_{name}[] = {{' + ', '.join(map(row, M)) + '};')
    if man: [hop.setdefault(k + name[0], next(m for m in M if m['name'] == c)['move']) for k, c in (('Hop_', 'odskok'), ('Duck_', 'kuli'))]
    else: inl.append(f'namespace Folk_{name} {{ enum {{ ' + ', '.join(m['name'] for m in M) + ' }; }')
    print(name, 'rzędów', len(A), 'kości', nb, 'trójkąty', [q['i'] // 3 for q in Lo], 'miękkie', [(q['i'] - q['cut']) // 3 for q in Lo])
z = np.load(E + 'folk/' + MEN[0] + '.npz', allow_pickle=True); out = ['// Plik pisze Tools/folk_dax.py: rzędy tekstur ruchu (rząd, klatek, klatek na sekundę, pętla, droga na cykl w metrach).', 'struct FFolkClip { int32 Row, N; float Fps; bool bLoop; float Way; };', 'namespace Folk_man { enum { ' + ', '.join(m['name'] for m in clips(z)) + ' }; }'] + inl
out.append('struct FFolkMan { const TCHAR* Mesh; const FFolkClip* Clips; bool bHer, bBrolly; };'); out.append('static const FFolkMan FolkMen[] = {' + ', '.join('{TEXT("%s"), Clip_%s, %s, %s}' % (q, q, str(q[0] == 'k').lower(), str(bool(next(f for f in head['folk'] if f['name'] == q)['um'])).lower()) for q in MEN) + '};')
for k, v in hop.items(): out.append(f'/** Droga odskoku i kucnięcia klatka po klatce (w przód, w prawo), metry. */ static const float Folk{k}[][2] = {{' + ', '.join('{%.3ff, %.3ff}' % (q[0] / 100, q[1] / 100) for q in np.asarray(v)) + '};')
open(H + 'Source/DriftApex/DriftFolk.inl', 'w', encoding='utf-8', newline='\n').write('\n'.join(out) + '\n')
j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open(E + 'folk.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob)); print(f'{at / 1e6:.1f} MB, kierunek {SG}')
