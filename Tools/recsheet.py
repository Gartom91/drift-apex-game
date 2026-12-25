"""Wycinek nagrania w kolejnych chwilach: blender -b --factory-startup -P Tools/recsheet.py -- nazwa x,y,w,h co ile kolumny powiekszenie"""
import bpy, sys, numpy as np
n, r, st, k, c, z = sys.argv[sys.argv.index('--') + 1:]; x, y, w, h = [int(v) for v in r.split(',')]; st, k, c, z = int(st), int(k), int(c), int(z); L = []
for i in range(k):
    q = bpy.data.images.load(f'C:/UE5/DriftApex/Saved/Bench/rec/{n}_{i * st:03d}.png'); W, H = q.size; p = np.empty(W * H * 4, np.float32); q.pixels.foreach_get(p); a = p.reshape(H, W, 4)[::-1][y:y + h, x:x + w].copy(); a[:2] = 1; a[:, :2] = 1; L.append(np.kron(a, np.ones((z, z, 1), np.float32)))
while len(L) % c: L.append(np.zeros_like(L[0]))
o = np.concatenate([np.concatenate(L[i:i + c], 1) for i in range(0, len(L), c)], 0); q = bpy.data.images.new('o', o.shape[1], o.shape[0]); q.pixels.foreach_set(o[::-1].astype(np.float32).ravel()); q.filepath_raw = 'C:/UE5/DriftApex/Saved/Bench/rec_arkusz.png'; q.file_format = 'PNG'; q.save()
