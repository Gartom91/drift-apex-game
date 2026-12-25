# Pomiar spakowanej gry na wielu trasach, po jednej linii na wynik: gra-fps.sh <przedrostek> "<trasy albo pusto>" <sekundy> [parametry...]
P="$1"; T="${2:-akiyama neon alpine canyon storm frost mud endless}"; S="$3"; shift 3; cd "$(dirname "$0")/.."
for t in $T; do LIMIT=200 bash Tools/bench-game.sh ${P}_$t -DriftBot -DriftBench=$S -DriftTrack=$t "$@" > Intermediate/gra_$t.txt 2>&1; W=$(grep -o "pamięć do [0-9]* MB" Intermediate/gra_$t.txt); echo "$(python Tools/wynik.py ${P}_$t | head -1), $W"; grep -i "error:\|fatal\|Długa klatka" Intermediate/gra_$t.txt | head -3; done
