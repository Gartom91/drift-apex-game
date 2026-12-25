# Gdzie dźwięk odbiega od wzorca: python Blendera, Tools/sound-diff.py <folder> <nazwa> [okno s]
import sys, numpy as np
d, n = sys.argv[1:3]; w = float(sys.argv[3]) if len(sys.argv) > 3 else .25; a, b = [np.fromfile(f'{d}/{n}.{e}', np.float32).reshape(-1, 2)[:, 0].astype(float) for e in ('ref', 'out')]; W = int(48000 * w); o = []
for i in range(0, len(a) - W, W):
    x, y = a[i:i + W], b[i:i + W]; f = np.fft.irfft(np.fft.rfft(x, 2 * W).conj() * np.fft.rfft(y, 2 * W)); k = np.r_[f[-400:], f[:400]]; j = int(np.abs(k).argmax()) - 400; o.append(f"{i / 48000:.2f}: rms {x.std():.3f}/{y.std():.3f} zg {np.corrcoef(x, y)[0, 1]:+.3f} przes. {j:+d} (zg {k[j + 400] / (np.linalg.norm(x) * np.linalg.norm(y) + 1e-9):+.3f})")
print('\n'.join(o))
