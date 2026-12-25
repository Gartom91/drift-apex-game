# Średnia barwa obrazów w pasach: blender -b --factory-startup -P Tools/jasnosc.py -- a.png b.png [...]; pierwszy jest wzorem, dalsze pokazują różnicę w procentach
import bpy, sys, numpy as np
P = sys.argv[sys.argv.index('--') + 1:]; R = []
for p in P:
    i = bpy.data.images.load(p); w, h = i.size; a = np.empty(w * h * i.channels, np.float32); i.pixels.foreach_get(a); a = a.reshape(h, w, i.channels)[::-1, :, :3] ** 2.2; G = a[:h // 6 * 6, :w // 8 * 8].reshape(6, h // 6, 8, w // 8, 3).mean((1, 3)); R.append(G)
for p, G in zip(P[1:], R[1:]):
    D = (G.sum(2) / R[0].sum(2) - 1) * 100; print('JASNOSC', p.split('/')[-1], 'średnio %+.1f %%' % ((G.sum() / R[0].sum() - 1) * 100)); [print('JASNOSC ', ' '.join('%+6.1f' % x for x in r)) for r in D]
