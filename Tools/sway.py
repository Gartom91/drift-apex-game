"""Kołysanie w kadrze ze stałej kamery (zdjęcia z Tools/shots.sh): blender -b --factory-startup -P Tools/sway.py -- nazwa x,y,w,h ; podaje przesunięcie wycinka w pikselach względem ostatniego zdjęcia (korelacja fazowa)."""
import bpy, sys, glob, numpy as np
a = sys.argv[sys.argv.index('--') + 1:]; X, Y, W, H = [int(v) for v in a[1].split(',')]; F = sorted(glob.glob(f'C:/UE5/DriftApex/Saved/Bench/{a[0]}_[0-9][0-9][a-z].png'))
def load(f): i = bpy.data.images.load(f); w, h = i.size; p = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(p); bpy.data.images.remove(i); g = (p.reshape(h, w, 4)[::-1, :, :3] @ np.float32([.3, .6, .1]))[Y:Y + H, X:X + W]; g = g - g.mean(); return np.fft.fft2(g * np.outer(np.hanning(H), np.hanning(W)))
R = load(F[-1]); out = []
for f in F:
    c = load(f) * np.conj(R); k = np.real(np.fft.ifft2(c / (np.abs(c) + 1e-6))); k = np.fft.fftshift(k); w = 60; m = k[H // 2 - w:H // 2 + w + 1, W // 2 - w:W // 2 + w + 1]; y, x = np.unravel_index(m.argmax(), m.shape); out.append((x - w, y - w, m.max()))
print('W BOK', ' '.join(str(o[0]) for o in out)); print('W PION', ' '.join(str(o[1]) for o in out)); print('PEWNOŚĆ', ' '.join(f'{o[2]:.2f}' for o in out))
