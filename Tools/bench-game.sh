# Pomiar wersji bez edytora: bench-game.sh <nazwa> [parametry...]. Wynik, pamięć karty i dziennik.
N="$1"; shift; cd "$(dirname "$0")/.."; X="Build/${KOPIA:-Gra}/Windows/DriftApex.exe"; O="Build/${KOPIA:-Gra}/Windows/DriftApex/Saved/Bench"; mkdir -p Saved/Bench "$O"; rm -f "$O/$N.json" "$O/${N}"_[0-9][0-9].png; S=$(date +%s)
( nvidia-smi --query-gpu=memory.used,power.draw,clocks.gr,temperature.gpu --format=csv,noheader,nounits -l 2 > "Intermediate/$N.smi" ) & M=$!
timeout ${LIMIT:-110} "$X" -ResX=1920 -ResY=1200 -windowed -ForceRes -WinX=0 -WinY=0 -DriftSay=$N -unattended $([ -n "$OKNO" ] || echo -RenderOffScreen) "-abslog=C:\\UE5\\DriftApex\\Saved\\Logs\\$N.log" "$@" > /dev/null 2>&1; K=$?; [ $K = 124 ] && powershell -NoProfile -ExecutionPolicy Bypass -File Tools/zamknij.ps1 -Nazwa $N; echo "== $N: kod $K po $(( $(date +%s) - S )) s"; kill $M 2>/dev/null
cp "$O/$N"* Saved/Bench/ 2>/dev/null; python - "$N" <<'PY'
import json,sys,os
n=sys.argv[1]; p=f'Saved/Bench/{n}.json'
if os.path.exists(p):
    d=json.load(open(p)); f=d['frameMs']; g=d['gpuMs']; print(f"{d['width']}x{d['height']} skala {d['screenPercentage']:.0f}%: średnio {d['fps']:.1f} FPS, 1% najwolniejszych {1000/f['worst1pct']:.1f} FPS, najdłuższa klatka {f['max']:.1f} ms, poniżej 60 FPS {d['below60pct']:.2f}% klatek, GPU {g['avg']:.2f} ms (95%: {g['p95']:.2f}), klatek {d['frames']}, powroty {d['returns']}, do s={d['s']:.0f} m")
r=[list(map(float,l.split(','))) for l in open(f'Intermediate/{n}.smi') if l.count(',')==3 and 'N/A' not in l]
if r: print(f"karta: pamięć do {max(x[0] for x in r):.0f} MB, moc do {max(x[1] for x in r):.0f} W, zegar do {max(x[2] for x in r):.0f} MHz, {max(x[3] for x in r):.0f} st. C")
PY
grep -aE "LogDrift|Error:|Fatal|Ensure" "Saved/Logs/$N.log" | sed -E 's/^\[[^]]*\]\[ *[0-9]+\]//' | grep -v "POMIAR\|STAN" | cut -c1-330 | awk '!s[$0]++' | head -${MANY:-10}
