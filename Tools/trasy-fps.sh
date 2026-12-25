# FPS na kolejnych trasach z ustawieniami gry: trasy-fps.sh <przedrostek> "<trasy>" <sekundy> [parametry...]; wynik: linia na trasę
P="$1"; T="${2:-akiyama neon alpine canyon storm frost mud}"; S="${3:-25}"; shift 3; cd "$(dirname "$0")/.."
for t in $T; do LIMIT=$((S + 75)) bash Tools/bench.sh ${P}_$t $S 6 -DriftTrack=$t -DriftBot "$@" > /dev/null 2>&1; python Tools/wynik.py ${P}_$t
done
