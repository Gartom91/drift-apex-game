# Różnica między zdjęciami: blender -b --factory-startup -P Tools/diff.py -- a.png b.png …  (każde względem ostatniego; średnia i odsetek pikseli różnych o ponad 20/255)
import bpy, sys, numpy as np
def load(f): i = bpy.data.images.load(f); w, h = i.size; a = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(a); return a.reshape(h, w, 4)[::-1, :, :3]
L = sys.argv[sys.argv.index('--') + 1:]; R = load('C:/UE5/DriftApex/Saved/Bench/' + L[-1])
for f in L[:-1]:
    d = np.abs(load('C:/UE5/DriftApex/Saved/Bench/' + f) - R).max(-1); q = [d[y:y + 400, x:x + 640] for y in (0, 400, 800) for x in (0, 640, 1280)]; print('ROZNICA', f, f'srednia {d.mean() * 255:.2f}, powyzej 20: {(d > 20 / 255).mean() * 100:.2f}%', 'pola', [round(float((x > 20 / 255).mean() * 100), 1) for x in q])
