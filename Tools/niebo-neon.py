# Niebo nad Neonem, tylko w wersji UE: niskie chmury rozświetlone od dołu przez miasto, szaroniebieskie, z łuną przy horyzoncie. Zastępuje fioletowe niebo z oryginału.
# "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/niebo-neon.py ; potem import: bash Tools/ue.sh niebo -run=DriftImport -Only=sky -Track=neon -nullrhi
import os, json, numpy as np
E = 'C:/UE5/DriftApex/Intermediate/Export/neon/'; R = np.random.default_rng(41)
for n in ('sky_view.4096x2048.f16', 'sky_env.1024x512.f16'):
    if not os.path.exists(E + 'oryg_' + n): os.rename(E + n, E + 'oryg_' + n)
def tile(n, k0, p):  # bezszwowy szum o widmie 1/f^p, bez składowych większych niż 1/k0 kafla
    f = np.hypot(*np.meshgrid(np.fft.fftfreq(n) * n, np.fft.fftfreq(n) * n)); a = np.where(f >= k0, np.maximum(f, 1) ** -p, 0); t = np.fft.ifft2(a * np.exp(2j * np.pi * R.random((n, n)))).real; return (t - t.mean()) / t.std()
A, B = tile(2048, 2, 1.75), tile(2048, 3, 1.35)
def at(t, u, v):
    n = t.shape[0]; u = (u % 1) * n; v = (v % 1) * n; i = np.floor(u).astype(int); j = np.floor(v).astype(int); f = u - i; g = v - j; i1 = (i + 1) % n; j1 = (j + 1) % n; i %= n; j %= n
    return (t[j, i] * (1 - f) + t[j, i1] * f) * (1 - g) + (t[j1, i] * (1 - f) + t[j1, i1] * f) * g
def sky(w, h):
    a = ((np.arange(w) + .5) / w - .5) * 2 * np.pi; e = (.5 - (np.arange(h) + .5) / h) * np.pi; a, e = np.meshgrid(a, e); y = np.sin(e); x = np.cos(e) * np.cos(a); z = np.cos(e) * np.sin(a); up = np.maximum(y, 0)
    k = .10 / (up + .13); u = x * k; v = z * k; q = at(B, u * .9 + .3, v * .9) * .02; c = at(A, u + q, v + q) * .62 + at(B, u * 2.1, v * 2.1 + .4) * .38; vis = np.clip(up / .22, 0, 1); d = np.clip(.5 + .28 * c, 0, 1); d = d * d * (3 - 2 * d)
    low = np.exp(-up / .16)[..., None]; hz = np.array([.1750, .1930, .2130]); zn = np.array([.1080, .1230, .1410]); base = zn * (1 - low) + hz * low; m = (.62 + .86 * d)[..., None]; base = base * (1 + (m - 1) * vis[..., None])
    # łuna: kilka jaśniejszych stron nieba, raz cieplejszych, raz chłodnych
    for g, s, col in ((.6, .55, (.052, .040, .028)), (2.5, .45, (.018, .030, .044)), (-1.7, .7, (.036, .034, .036)), (-2.9, .4, (.040, .026, .036))):
        w1 = np.exp(-((np.angle(np.exp(1j * (a - g)))) / s) ** 2) * np.exp(-up / .20) * (.55 + .7 * d); base = base + w1[..., None] * np.array(col)
    gr = np.clip(-y / .05, 0, 1)[..., None]; return base * (1 - gr) + np.array([.030, .031, .034]) * gr
def save(n, c): o = np.ones(c.shape[:2] + (4,), np.float16); o[..., :3] = c; o.tofile(E + n)
V = sky(4096, 2048); V = V + (R.random(V.shape) - .5) * .0006; save('sky_view.4096x2048.f16', np.maximum(V, 0))
O = np.fromfile(E + 'oryg_sky_env.1024x512.f16', np.float16).reshape(512, 1024, 4)[..., :3].astype(float); W = np.cos((.5 - (np.arange(512) + .5) / 512) * np.pi)[:, None, None]; half = lambda c, s: (c * W)[s].sum((0, 1)) / (W[s].sum() * 1024)
N = sky(1024, 512); print('otoczenie z oryginału, góra i dół:', half(O, slice(0, 256)).round(4), half(O, slice(256, 512)).round(4)); L = lambda c: float(np.dot(c, (.2126, .7152, .0722))); N *= 2.3 * L(half(O, slice(0, 256))) / L(half(N, slice(0, 256))); print('otoczenie nowe:', half(N, slice(0, 256)).round(4)); save('sky_env.1024x512.f16', N)
hz = V[1024 - 40:1024 - 12].mean((0, 1)); print('horyzont:', hz.round(4))
F = 'C:/UE5/DriftApex/Content/Drift/sky_neon.json'; J = json.load(open(F)); J.update(haze=[round(float(v), 4) for v in hz], hazeSun=[round(float(v), 4) for v in hz], fog=[10, 0.0100, -40, 0], mist=.62, vol=[1.5, .35, 9000], volCol=[205, 222, 240], neonSat=.55, street=[1, .86, .66, .55], moon=[.80, .90, 1.0, .35], fringe=1.0, star=1.0); json.dump(J, open(F, 'w'), indent=0)
G = 'C:/UE5/DriftApex/Content/Drift/grades.json'; J = json.load(open(G)); J['neon'].update(sat=.94, contrast=1.10, bloom=.15, vignette=.30, lift=[.0010, .0022, .0038], gain=[.955, .985, 1.0]); json.dump(J, open(G, 'w'))
