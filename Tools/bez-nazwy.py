# Usuwa nazwę konta Windows ze ścieżek wpisanych przez kompilator do programu (ta sama długość, więc nic się nie przesuwa): python -I Tools/bez-nazwy.py <plik.exe>
import os, re, sys
u = os.path.basename(os.environ['USERPROFILE']); n = ('budowa' * 4)[:len(u)]; p = sys.argv[1]; b = open(p, 'rb').read(); size = len(b)
w = lambda s: s.encode('utf-16-le')
b, a = re.subn(rb'([Uu]sers[\\/]+)' + re.escape(u.encode()) + rb'(?=[\\/])', lambda m: m.group(1) + n.encode(), b)
b, c = re.subn(re.escape(w('Users')) + rb'((?:[\\/]\x00)+)' + re.escape(w(u)) + rb'(?=[\\/]\x00)', lambda m: w('Users') + m.group(1) + w(n), b)
assert len(b) == size; open(p, 'wb').write(b)
left = len(re.findall(re.escape(u.encode()), b, re.I)) + len(re.findall(re.escape(w(u)), b, re.I)); print(f'podmienione: {a} + {c}, zostało wystąpień samej nazwy: {left}')
for m in list(re.finditer(re.escape(u.encode()), b, re.I))[:8]: print('  ', b[max(0, m.start() - 30):m.end() + 30])
