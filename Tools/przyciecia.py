"""Przycięcia widoczne w czasie jazdy, z dziennika próby przelacznik.sh: przyciecia.py <dziennik> [próg ms].
Pomija klatki pod planszą przełączania i te, które zatrzymało samo zdjęcie z próby. Obok podaje potoki, które karta kompilowała tuż przed przycięciem."""
import re, sys
from datetime import datetime

path, limit = sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 40
head = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\]\[ *(\d+)\](.*)')
stamp = lambda s: datetime.strptime(s, '%Y.%m.%d-%H.%M.%S:%f').timestamp()
rows = []
for line in open(path, encoding='utf-8', errors='replace'):
    m = head.match(line)
    if m: rows.append((stamp(m[1]), m[3].strip()))
covers, shots, compiled, state, changed, out, done = [], [], [], '?', 0., [], []
for t, text in rows:
    if m := re.search(r'Render transition: PT=(\d).*total=([\d.]+) ms, max frame=([\d.]+)', text): covers.append((t - float(m[2]) / 1000 - .06, t)); done.append((m[1], float(m[2]), float(m[3])))
    if 'Render transition aborted' in text: print('PRZERWANE', text)
    if ': zdjecie ' in text: shots.append(t)
for t, text in rows:
    if m := re.search(r'Próba menu [\d.]+ s: (?!fps|zdjecie|stan)(.*)', text): state, changed = m[1][:60], t
    if 'new graphics PSO' in text: compiled.append((t, 'obraz'))
    elif 'new ray tracing PSO' in text: compiled.append((t, 'promienie'))
    elif 'new compute PSO' in text: compiled.append((t, 'obliczenia'))
    elif m := re.search(r'Creating RTPSO with .* took ([\d.]+) ms', text): compiled.append((t, f'zestaw promieni {float(m[1]):.0f} ms'))
    m = re.search(r'PRZYCIĘCIE (\d+) ms w ([\d.]+) s: (.*)', text)
    if not m or float(m[1]) < limit: continue
    d = float(m[1]) / 1000; a = t - d
    if any(a < e + .005 and t > b for b, e in covers) or any(-.05 < t - s < d + .25 for s in shots): continue
    near = [k for w, k in compiled if a - .12 < w <= t]; out.append(float(m[1]))
    print(f'{m[1]:>4} ms, {t - changed:5.1f} s po „{state}”; {m[3]}' + (f'; kompilacja: {", ".join(f"{k} ×{near.count(k)}" for k in dict.fromkeys(near))}' if near else ''))
total = [x[1] for x in done]
print(f'przejść {len(done)}' + (f': {min(total) / 1000:.2f}–{max(total) / 1000:.2f} s' if done else '') + f'; widocznych przycięć od {limit:.0f} ms: {len(out)}' + (f', najdłuższe {max(out):.0f} ms' if out else ''))
