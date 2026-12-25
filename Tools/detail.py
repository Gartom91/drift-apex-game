# Warstwy detali rysowane od zera, bez zdjęć: pęknięcia i łatany asfalt, luźny żwir, ocynk z rysami i rdzą, drobne ziarno.
# Każda kafelkuje się bez szwu. Wynik: Intermediate/Export/tex/<nazwa>.png i <nazwa>_a.png, a stamtąd bierze je importer.
# PYTHONUTF8=1 "C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" Tools/detail.py roadwear|loose|metalwear|grain
import os, sys, struct, zlib, time, numpy as np
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'Intermediate', 'Export', 'tex'); F = np.float32; T0 = time.time()
def png(name, a):
    a = np.ascontiguousarray(a); h, w, c = a.shape; raw = np.zeros((h, 1 + w * c), np.uint8); raw[:, 1:] = a.reshape(h, -1); k = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(os.path.join(OUT, name + '.png'), 'wb').write(b'\x89PNG\r\n\x1a\n' + k(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, {1: 0, 3: 2}[c], 0, 0, 0)) + k(b'IDAT', zlib.compress(raw.tobytes(), 1)) + k(b'IEND', b''))
def save(name, *ch): a = (np.clip(np.stack(ch, -1), 0, 1) * 255 + .5).astype(np.uint8)[::-1]; png(name, a[..., :3]); png(name + '_a', a[..., 3:]); print(f'{name}: {a.shape[1]}×{a.shape[0]}, {time.time() - T0:.0f} s')
def step(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def noise(n, lo, hi, beta, seed):
    """Szum o widmie 1/f^beta między lo a hi okresami na kafel: średnia 0, odchylenie 1."""
    r = np.random.default_rng(seed); fy = np.fft.fftfreq(n, 1 / n)[:, None]; fx = np.arange(n // 2 + 1)[None]; f = np.hypot(fx, fy); A = np.where((f >= lo) & (f <= hi), 1 / np.maximum(f, 1) ** beta, 0); s = np.fft.irfft2(A * np.exp(2j * np.pi * r.random(A.shape)), (n, n)); return ((s - s.mean()) / s.std()).astype(F)
def cells(X, Y, gx, gy, seed, jit=.85):
    """Komórki Woronoja na kaflu 1×1. Zwraca odległość od granicy (w jednostkach kafla), los komórki, los granicy i odległość od środka."""
    r = np.random.default_rng(seed); px, py, idc = r.random((3, gy, gx)).astype(F); px = (px - .5) * jit + .5; py = (py - .5) * jit + .5; out = [np.empty(X.shape, F) for _ in range(4)]
    for s in range(0, X.shape[0], 256):
        x, y = X[s:s + 256] * gx, Y[s:s + 256] * gy; ix, iy = np.floor(x).astype(np.int32), np.floor(y).astype(np.int32); d1 = np.full(x.shape, 1e9, F); d2 = d1.copy(); q = [np.zeros(x.shape, F) for _ in range(6)]
        for oy in (-1, 0, 1):
            for ox in (-1, 0, 1):
                cx, cy = ix + ox, iy + oy; mx, my = cx % gx, cy % gy; ax, ay = (cx + px[my, mx]) / gx, (cy + py[my, mx]) / gy; d = (X[s:s + 256] - ax) ** 2 + (Y[s:s + 256] - ay) ** 2; h = idc[my, mx]; a = d < d1; b = ~a & (d < d2)
                for k, v in enumerate((ax, ay, h)): q[k + 3] = np.where(a, q[k], np.where(b, v, q[k + 3])); q[k] = np.where(a, v, q[k])
                d2 = np.where(a, d1, np.where(b, d, d2)); d1 = np.where(a, d, d1)
        out[0][s:s + 256] = (d2 - d1) / (2 * np.sqrt((q[0] - q[3]) ** 2 + (q[1] - q[4]) ** 2) + 1e-9); out[1][s:s + 256] = q[2]; out[2][s:s + 256] = np.modf((q[2] + q[5]) * 917.31 + q[2] * q[5] * 5711.)[0]; out[3][s:s + 256] = np.sqrt(d1)
    return out
def slope(H, size): n = H.shape[0]; k = n / size / 2; return (np.roll(H, 1, 1) - np.roll(H, -1, 1)) * k, (np.roll(H, 1, 0) - np.roll(H, -1, 0)) * k
def grid(n): a = ((np.arange(n) + .5) / n).astype(F); return np.meshgrid(a, a)
def roadwear(n=4096, L=6.):
    """R, G: nachylenie; B: pęknięcia (im wyższa wartość, tym poważniejsze, więc próg w shaderze steruje zużyciem); A: smoła, którą je zalano."""
    X, Y = grid(n); w1, w2 = noise(n, 2, 90, 1.7, 1), noise(n, 2, 90, 1.7, 2); r1, r2 = noise(n, 90, 900, 1.1, 3), noise(n, 90, 900, 1.1, 4); area, fine, sp = noise(n, 2, 12, 1.2, 5), noise(n, 20, 1500, .7, 6), noise(n, 150, 1800, .6, 7); crack = np.zeros((n, n), F); H = np.zeros((n, n), F)
    for gx, gy, warp, rough, wide, keep, mask, seed in ((4, 3, .055, .0024, .0042, .55, None, 11), (11, 9, .024, .0017, .0026, .42, area - .1, 12), (46, 42, .0055, .0011, .0017, .85, area * 1.2 - 1.35, 13), (30, 34, .008, .0013, .0019, .8, -area * 1.2 - 1.5, 14)):
        e, _, k, _ = cells(X + (w1 * warp + r1 * rough) / 3, Y + (w2 * warp + r2 * rough) / 3, gx, gy, seed); e = np.maximum(e, 0) * L; k = np.clip((k - (1 - keep)) / keep, 0, 1); k = np.where(k > 0, .35 + .65 * k, 0); k = k * (1 if mask is None else step(0, .5, mask)); wd = wide * (.55 + .45 * step(-1, 1, fine)) * (.4 + .9 * k)
        c = step(wd, wd * .35, e) * k; H -= .0045 * step(wd * 1.5, wd * .4, e) * k + .0016 * step(.016, .002, e + sp * .004) * k * step(.1, .9, sp); crack = np.maximum(crack, np.maximum(c, .45 * k * step(.55, 1.3, sp) * step(.013, .003, e)))
    e, _, k, _ = cells(X + (w2 * .04 + r1 * .001) / 3, Y + (w1 * .06 + r2 * .001) / 3, 3, 2, 21); band = .024 + .007 * noise(n, 6, 60, .8, 22) + .002 * fine; tar = step(band, band - .004, e * L) * (k > .62) * step(-1.6, -.9, noise(n, 3, 20, 1, 23)); H = H * (1 - tar * .8) + tar * (.0016 + .0005 * noise(n, 30, 300, 1, 24)); dx, dy = slope(H, L); save('roadwear', dx * .5 + .5, dy * .5 + .5, crack * (1 - .8 * tar), tar)
def loose(n=4096, L=2.):
    """Luźny żwir. R, G: nachylenie; B: jasność kamyka, a między nimi zacienienie; A: los kamyka (0 = brak), próg w shaderze steruje gęstością."""
    r = np.random.default_rng(31); H = np.zeros((n, n), F); I = np.zeros((n, n), F); C = np.ones((n, n), F); sh = np.zeros((n, n), F); k = n / L
    for cnt, a, b in ((15000, .0014, .0032), (3600, .0032, .0070), (420, .0070, .0125)):
        for _ in range(cnt):
            R = r.uniform(a, b) * k; cx, cy = r.random(2) * n; m = int(R * 1.9) + 2; ix, iy = int(cx), int(cy); g = np.arange(-m, m + 1); xs, ys = (ix + g) % n, (iy + g) % n; x, y = np.meshgrid(g - (cx - ix), g - (cy - iy)); an = r.random() * 6.283; st = r.uniform(.62, 1); u, v = (x * np.cos(an) + y * np.sin(an)) / R, (y * np.cos(an) - x * np.sin(an)) / R / st; h = np.full(u.shape, r.uniform(.42, .72))
            for t in np.sort(r.random(r.integers(6, 10))) * 6.283: s = r.uniform(.55, 1.9); h = np.minimum(h, (r.uniform(.78, 1.05) - u * np.cos(t) - v * np.sin(t)) * s)
            for _ in range(2): t = r.random() * 6.283; s = r.uniform(.15, .45); h = np.minimum(h, r.uniform(.40, .62) - s * (u * np.cos(t) + v * np.sin(t)))
            q = np.ix_(ys, xs); hm = h * R / k; o = (h > 0) & (hm > H[q]); H[q] = np.where(o, hm, H[q]); I[q] = np.where(o, .12 + .88 * r.random(), I[q]); C[q] = np.where(o, r.uniform(.25, .95), C[q]); sh[q] = np.maximum(sh[q], np.exp(-np.maximum(np.hypot(u, v) - .9, 0) * 3.2))
    H += (H > 0) * noise(n, 300, 2000, .4, 32) * .00012; dx, dy = slope(H, L); save('loose', np.clip(dx * .35, -.5, .5) + .5, np.clip(dy * .35, -.5, .5) + .5, np.where(I > 0, C, 1 - .75 * sh), I)
def metalwear(n=2048, L=1.):
    """R: kryształy ocynku; G: rysy; B: rdza i odpryski (do progowania); A: wgłębienia i nacieki."""
    X, Y = grid(n); w1, w2 = noise(n, 8, 200, 1.4, 41), noise(n, 8, 200, 1.4, 42); e, c, _, d = cells(X + w1 * .0022, Y + w2 * .0022, 62, 62, 43, 1.); an = c * 57.; sp = .5 + .42 * (c - .5) * 2 + .10 * np.sin((X * np.cos(an) + Y * np.sin(an)) * 1900) * step(.0004, .002, e); r = np.random.default_rng(44); S = np.zeros((n, n), F)
    for _ in range(5200):
        l = r.exponential(.045) + .006; t = r.normal(0, .10) if r.random() < .75 else r.uniform(0, np.pi); m = int(l * n / .7) + 2; q = np.linspace(-.5, .5, m); x, y = (r.random() + q * l * np.cos(t)) * n, (r.random() + q * l * np.sin(t) + r.normal(0, .004) * q * q * 4) * n; a = r.uniform(.15, 1) ** 2 * (1 - np.abs(q * 2) ** 3); ix, iy = np.floor(x).astype(int), np.floor(y).astype(int); fx, fy = x - ix, y - iy
        for ox, oy, w in ((0, 0, (1 - fx) * (1 - fy)), (1, 0, fx * (1 - fy)), (0, 1, (1 - fx) * fy), (1, 1, fx * fy)): np.maximum.at(S, ((iy + oy) % n, (ix + ox) % n), (a * w * 1.4).astype(F))
    ru = .5 + .17 * noise(n, 3, 40, 1.1, 45) + .10 * noise(n, 40, 900, .75, 46); pit = step(.012, .004, cells(X + w2 * .003, Y + w1 * .003, 40, 40, 47)[3] / (.3 + cells(X, Y, 40, 40, 47)[1])); save('metalwear', sp, S, ru, .5 + .16 * noise(n, 2, 30, 1.6, 48) + .05 * noise(n, 60, 700, .8, 49) - .25 * pit)
def grain(n=2048, L=.5):
    """Drobne ziarno do każdej szorstkiej powierzchni. R, G: nachylenie; B: jasność; A: zagłębienia."""
    X, Y = grid(n); w1, w2 = noise(n, 10, 400, 1.2, 51), noise(n, 10, 400, 1.2, 52); H = np.zeros((n, n), F); V = np.zeros((n, n), F)
    for g, amp, seed in ((90, .0010, 53), (190, .0006, 54)): e, c, _, d = cells(X + w1 * .0016, Y + w2 * .0016, g, g, seed, 1.); e = step(0, .34 / g, e); H += amp * e * (.35 + .65 * c); V += (c - .5) * e
    hole = cells(X, Y, 26, 26, 55, 1.); pit = step(.0090, .0045, hole[3] / (.15 + hole[1])); H += .00022 * noise(n, 60, 1000, .5, 56) - .0012 * pit; dx, dy = slope(H, L); save('grain', dx * .4 + .5, dy * .4 + .5, .5 + .30 * V + .07 * noise(n, 20, 900, .6, 57), np.clip(.25 + H / .0018, 0, 1))
for k in sys.argv[1:]: {'roadwear': roadwear, 'loose': loose, 'metalwear': metalwear, 'grain': grain}[k]()
