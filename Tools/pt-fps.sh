# FPS kilku tras w tych samych ustawieniach, po kolei i bez okna: pt-fps.sh <przedrostek> "<trasy>" <sekundy> [parametry...]
cd "$(dirname "$0")/.."; P="$1"; L="$2"; B="$3"; shift 3; for t in $L; do LIMIT=${LIMIT:-160} bash Tools/bench.sh ${P}_$t $B 5 -DriftTrack=$t "$@" > Intermediate/T/${P}_$t.txt 2>&1; python Tools/wynik.py ${P}_$t; done
