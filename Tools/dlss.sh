# Porównanie trybów obrazu na tym samym odcinku: dlss.sh "<nazwa> <DLSS 0/1> <skala> [parametry]" ...
cd "$(dirname "$0")/.."; for v in "$@"; do set -- $v; N=$1; D=$2; P=$3; shift 3; LIMIT=80 MANY=0 bash Tools/bench.sh $N 8 ${WARM:-4} -DriftAt=${AT:-2110} "-dpcvars=r.NGX.DLSS.Enable=$D,r.ScreenPercentage=$P" "$@" > /dev/null 2>&1; python - $N <<'PY'
import json,sys; n=sys.argv[1]
try: j=json.load(open(f'Saved/Bench/{n}.json')); f=j['frameMs']; g=j['gpuMs']; print(f"{n}: {j['fps']} FPS, klatka śr. {f['avg']:.1f} ms, najgorszy 1 % {f['worst1pct']:.1f}, najdłuższa {f['max']:.1f}, poniżej 60: {j['below60pct']} %, karta {g['avg']:.1f} ms, dlss {j['dlss']}, skala {j['screenPercentage']}")
except Exception as e: print(n, 'brak wyniku', e)
PY
done
