"""Najdroższe etapy klatki z dziennika (-DriftGpu=sekunda): python Tools/gpu.py nazwa [próg ms]"""
import re, sys
L = open(f'C:/UE5/DriftApex/Saved/Logs/{sys.argv[1]}.log', encoding='utf-8-sig', errors='replace').read().split('\n'); T = float(sys.argv[2]) if len(sys.argv) > 2 else .25
for l in L:
    p = re.split('[┃│]', l)
    if len(p) < 14 or 'ms' not in l: continue
    m = re.findall(r'([\d.]+) ms', l)
    if len(m) < 2: continue
    e = p[-2] if p[-1].strip() == '' else p[-1]; own, inc = float(m[0]), float(m[1])
    if e.strip() == '<root>': print('─' * 40)
    if inc >= T: print(f'{inc:7.2f} {own:6.2f}  {e.rstrip()[:110]}')
