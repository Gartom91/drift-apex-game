# Jedna linia z wyniku pomiaru: python Tools/wynik.py <nazwa...>
import json, sys
sys.stdout.reconfigure(encoding='utf-8')
for n in sys.argv[1:]:
    try: j = json.load(open(f'Saved/Bench/{n}.json', encoding='utf-8-sig'))
    except Exception as e: print(n, 'brak wyniku', e); continue
    f, g = j['frameMs'], j['gpuMs']; sh = j.get('shownFps', j['fps'])
    print(f"{n}: {j['fps']} FPS" + (f" (na ekranie {sh})" if abs(sh - j['fps']) > 1 else '') + f", poniżej 60: {j['below60pct']} %, najgorszy 1 % {f['worst1pct']:.1f} ms, najdłuższa {f['max']:.1f}, karta {g['avg']:.1f} ms, skala {j['screenPercentage']}, dlss {j['dlss']}, do {j['s']} m, powroty {j['returns']}")
    try: b = sum('Building texture' in l for l in open(f'Saved/Logs/{n}.log', encoding='utf-8-sig', errors='replace'))
    except OSError: b = 0
    if b: print(f"    uwaga: edytor w tym czasie {b} razy kompresował tekstury, najdłuższe klatki są zawyżone; w spakowanej grze tego nie ma")
