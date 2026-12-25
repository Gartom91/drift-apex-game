# Kroje HUD-u z gry (WOFF) na TTF dla UE: fonts.py <node_modules/@fontsource> <folder docelowy>. Licencja OFL leży obok plików.
import struct, sys, zlib, pathlib, shutil
src, out = map(pathlib.Path, sys.argv[1:3]); out.mkdir(parents=True, exist_ok=True)
def ttf(b):
    sig, flavor, length, n = struct.unpack('>4sIIH', b[:14]); assert sig == b'wOFF'; T = []
    for i in range(n):
        tag, off, comp, orig, chk = struct.unpack('>4sIIII', b[44 + i * 20:64 + i * 20]); d = b[off:off + comp]; T.append((tag, zlib.decompress(d) if comp < orig else d, chk)); assert len(T[-1][1]) == orig
    # UE włącza podcinanie par liter tylko przy tabeli kern; pusta wystarcza, bo wartości i tak bierze z GPOS
    if b'kern' not in [t[0] for t in T] and b'GPOS' in [t[0] for t in T]: k = struct.pack('>HHHHHHHHHHHh', 0, 1, 0, 20, 1, 1, 6, 0, 0, 1, 1, 0); T = sorted(T + [(b'kern', k, sum(struct.unpack(f'>{len(k) // 4}I', k)) & 0xffffffff)]); n += 1
    e = max(k for k in range(16) if 2 ** k <= n); head = struct.pack('>IHHHH', flavor, n, 16 * 2 ** e, e, n * 16 - 16 * 2 ** e); at = 12 + 16 * n; dirs = body = b''
    for tag, d, chk in T: dirs += struct.pack('>4sIII', tag, chk, at + len(body), len(d)); body += d + b'\0' * (-len(d) % 4)
    return head + dirs + body
for fam, weights in (('saira-condensed', (600, 700, 800)), ('barlow-condensed', (500, 600))):
    for w in weights:
        for sub in ('latin', 'latin-ext'):
            f = f'{fam}-{sub}-{w}-normal'; d = ttf((src / fam / 'files' / (f + '.woff')).read_bytes()); (out / f'{fam}-{w}{"-ext" if sub != "latin" else ""}.ttf').write_bytes(d); print(f, len(d))
    for l in ('LICENSE', 'LICENSE.md'):
        if (src / fam / l).exists(): shutil.copy(src / fam / l, out / f'{fam}-LICENSE.txt')
