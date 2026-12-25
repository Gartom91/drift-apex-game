# Czy gra zależy od FPS: ten sam zapis klawiszy przy różnych limitach klatek, porównanie co sekundę: tempo.sh <nazwa> "<limity>" [parametry...]
cd "$(dirname "$0")/.."; N="$1"; L="$2"; shift 2; P=${PILOT:-"0:g|2.4:gl|2.7:gp|3.3:gl|3.6:g|4.2:lr|4.7:h|6.5:g|8:gp|8.4:h"}
for f in $L; do BOT=" " LIMIT=${LIMIT:-60} bash Tools/bench.sh ${N}_$f 12 3 -DriftQuality=LOW -DriftUp=perf "-DriftPilot=$P" "-ExecCmds=t.MaxFPS $f" "$@" > Intermediate/T/${N}_$f.txt 2>&1; python Tools/wynik.py ${N}_$f; done
for f in $L; do echo "== $f"; grep -h "TEMPO" Saved/Logs/${N}_$f.log | sed 's/.*TEMPO/TEMPO/' | head -13; done
