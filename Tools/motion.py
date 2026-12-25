"""Ruch w nagraniu z Tools/rec.sh: blender -b --factory-startup -P Tools/motion.py -- nazwa [x,y,w,h] [od ktorego zdjecia, dla zdjec okna z Tools/start.ps1]
Dla kratek 40x40 px liczy przesuniecie wzgledem poprzedniego zdjecia (Lucas-Kanade na dwoch skalach) i podaje, ile z tego to spokojne kolysanie, ile drganie (zmiana kierunku z klatki na klatke), a ile roznica miedzy sasiednimi kratkami, czyli skrecanie."""
import bpy, sys, glob, numpy as np
a = sys.argv[sys.argv.index('--') + 1:]; name = a[0]; X, Y, W, H = [int(v) for v in (a[1] if len(a) > 1 else '0,60,1920,560').split(',')]; F = sorted(glob.glob(f'C:/UE5/DriftApex/Saved/Bench/rec/{name}_*.png')) or sorted(glob.glob(f'C:/UE5/DriftApex/Saved/Bench/{name}_*.jpg'))[int(a[2]):]; B = 40
def load(f): i = bpy.data.images.load(f); w, h = i.size; p = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(p); bpy.data.images.remove(i); return (p.reshape(h, w, 4)[::-1, :, :3] @ np.float32([.3, .6, .1]))[Y:Y + H, X:X + W]
def blur(g, n):
    for _ in range(n): g = (np.roll(g, 1, 0) + 2 * g + np.roll(g, -1, 0)) / 4; g = (np.roll(g, 1, 1) + 2 * g + np.roll(g, -1, 1)) / 4
    return g
def grid(v): h, w = v.shape[0] // B * B, v.shape[1] // B * B; return v[:h, :w].reshape(h // B, B, w // B, B).sum((1, 3))
def flow(p, q):
    s = (p + q) / 2; gx = (np.roll(s, -1, 1) - np.roll(s, 1, 1)) / 2; gy = (np.roll(s, -1, 0) - np.roll(s, 1, 0)) / 2; t = q - p; xx, yy, xy, xt, yt = grid(gx * gx) + 1e-4, grid(gy * gy) + 1e-4, grid(gx * gy), grid(gx * t), grid(gy * t); d = xx * yy - xy * xy; return np.stack([-(yy * xt - xy * yt) / d, -(xx * yt - xy * xt) / d], -1), np.minimum(xx, yy)
G = [load(f) for f in F]; S = [blur(g, 3) for g in G]; R = [flow(S[i], S[i + 1]) for i in range(len(S) - 1)]; V = np.stack([r[0] for r in R]); tex = np.mean([r[1] for r in R], 0); ok = tex > .25; rms = lambda v: float(np.sqrt((v ** 2).sum(-1).mean())); pos = np.cumsum(V, 0); pos -= pos.mean(0)
acc = np.diff(V, axis=0); nx = V[:, :, 1:] - V[:, :, :-1]; okx = ok[:, 1:] & ok[:, :-1]; M = np.stack(G); hf = np.abs(M[2:] - 2 * M[1:-1] + M[:-2]).mean(0); hfb = grid(hf) / B / B
print(f'RUCH {name}: kratek {ok.sum()}, kolysanie {rms(pos[:, ok]):.2f} px, predkosc {rms(V[:, ok]):.3f} px/kl., drganie {rms(acc[:, ok]):.3f}, skrecanie {rms(nx[:, okx]):.3f}, migotanie pikseli {100 * hfb[ok].mean():.2f}%')
o = np.kron((np.clip(np.sqrt((acc ** 2).sum(-1).mean(0)) / .6, 0, 1) * ok), np.ones((B, B))); h, w = o.shape; im = np.stack([np.clip(G[0][:h, :w] * .6 + o * .7, 0, 1), G[0][:h, :w] * .6, G[0][:h, :w] * .6, np.ones((h, w))], -1)[::-1].astype(np.float32); q = bpy.data.images.new('o', w, h); q.pixels.foreach_set(im.ravel()); q.filepath_raw = f'C:/UE5/DriftApex/Saved/Bench/ruch_{name}.png'; q.file_format = 'PNG'; q.save()
k = np.unravel_index(np.argsort(-(np.sqrt((acc ** 2).sum(-1).mean(0)) * ok).ravel())[:3], ok.shape)
for y, x in zip(*k): print(f'  najgorsze: x={X + x * B + 20} y={Y + y * B + 20}, tor x:', ' '.join(f'{v:.1f}' for v in pos[::3, y, x, 0]))
