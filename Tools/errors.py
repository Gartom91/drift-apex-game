# Skrót błędów kompilacji: errors.py <dziennik> [ile]
import re, sys
sys.stdout.reconfigure(encoding='utf8'); L = open(sys.argv[1], 'rb').read().decode('cp1250', 'replace').splitlines(); n = int(sys.argv[2]) if len(sys.argv) > 2 else 40; seen = []
for i, s in enumerate(L):
    if re.search(r'error C\d+|error LNK|fatal error|error:|Error:|Result:|Total execution|warning C\d+', s):
        t = s.replace('C:\\UE5\\DriftApex\\Source\\', '')[:300]
        if 'INCLUDE\\' in t or 'Engine\\Source' in t: t += ''.join('\n      <- ' + x.replace('C:\\UE5\\DriftApex\\Source\\', '').strip()[:260] for x in L[i+1:i+40] if 'DriftApex\\Source' in x)[:900]
        if t not in seen: seen.append(t)
print(len(seen), 'wpisów'); print('\n'.join(seen[:n]))
