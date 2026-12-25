# Dzieli spakowaną grę na osobne pliki ZIP poniżej limitu GitHuba (2 GiB na plik). Wszystkie rozpakowuje się do jednego folderu.
# python -I Tools/czesci.py <folder z grą> <folder wynikowy> <nazwa, np. DRIFT-APEX-0.5-beta>
import hashlib, os, sys, zipfile
from concurrent.futures import ThreadPoolExecutor
src, out, name = sys.argv[1:4]; LIM = 1_950_000_000; os.makedirs(out, exist_ok=True)
files = []
for d, _, fs in os.walk(src):
    for f in fs:
        p = os.path.join(d, f); r = os.path.relpath(p, src).replace('\\', '/')
        if r.startswith(('DriftApex/Saved/', 'Engine/Saved/')) or r.startswith('Manifest_') or r.endswith('.pdb'): continue
        files.append((r, p, os.path.getsize(p)))
big = sorted(f for f in files if f[0].endswith('.ucas') and f[2] > 300_000_000); small = sorted(f for f in files if f not in big)
bins, cur, tot = [], [], 0  # reszta plików: dzielona po nieskompresowanym rozmiarze, z zapasem na to, że .dat i .hit mocno się zmniejszają
for f in small:
    w = f[2] * (0.35 if f[0].endswith(('.dat', '.hit')) else 1)
    if tot + w > LIM * .95: bins.append(cur); cur, tot = [], 0
    cur.append(f); tot += w
bins.append(cur); bins += [[f] for f in big]; n = len(bins)
def make(a):
    i, b = a; z = os.path.join(out, f'{name}-part{i + 1}of{n}.zip')
    with zipfile.ZipFile(z, 'w', allowZip64=True) as Z:
        for r, p, _ in b: Z.write(p, f'{name}/{r}', zipfile.ZIP_STORED if r.endswith('.ucas') else zipfile.ZIP_DEFLATED, 6)
    h = hashlib.sha256(); s = os.path.getsize(z)
    with open(z, 'rb') as F:
        for c in iter(lambda: F.read(1 << 22), b''): h.update(c)
    assert s < 2 ** 31, (z, s); return os.path.basename(z), s, h.hexdigest(), len(b)
with ThreadPoolExecutor(4) as X: R = list(X.map(make, enumerate(bins)))
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', newline='\n') as F: F.write(''.join(f'{h}  {z}\n' for z, _, h, _ in R))
for z, s, h, k in R: print(f'{z}: {s / 1e9:.2f} GB, plików {k}, {h[:12]}')
print('razem', round(sum(r[1] for r in R) / 1e9, 2), 'GB, po rozpakowaniu', round(sum(f[2] for f in files) / 1e9, 2), 'GB, plików', len(files))
