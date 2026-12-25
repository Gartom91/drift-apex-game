# Barwa obok wzorca: głośność w pasmach 1/3 oktawy, całość i co 0,25 s. python Blendera, Tools/sound-bands.py <folder> <nazwy...>
import sys, numpy as np
d = sys.argv[1]; E = 40 * 2 ** (np.arange(0, 28) / 3)
def bands(x): f = np.fft.rfftfreq(len(x), 1 / 48000); p = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2 / len(x) ** 2; return np.array([p[(f >= a) & (f < b)].sum() for a, b in zip(E[:-1], E[1:])]) + 1e-13
bad = 0
for n in sys.argv[2:]:
    a, b = [np.fromfile(f'{d}/{n}.{e}', np.float32).reshape(-1, 2).mean(1).astype(float) for e in ('ref', 'out')]; T = 10 * np.log10(bands(b) / bands(a)); W = 12000; D = []; w = []
    for i in range(0, len(a) - W, W): x, y = bands(a[i:i + W]), bands(b[i:i + W]); k = x > x.max() * 1e-4; D += list(np.abs(10 * np.log10(y[k] / x[k])))
    A = bands(a); k = A > A.max() * 1e-5; bad += np.abs(T[k]).max() > 1.5; print(f"{n:10} całość: największa różnica pasma {np.abs(T[k]).max():.2f} dB, średnia {np.abs(T[k]).mean():.2f} dB; co 0,25 s: połowa do {np.median(D):.2f} dB, 95% do {np.percentile(D, 95):.2f} dB")
print('BARWA ZGODNA' if not bad else 'BARWA RÓŻNA')
