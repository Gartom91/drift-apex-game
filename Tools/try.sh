# Zdjęcia porównawcze przy stojącym aucie: try.sh <nazwa> <miejsce na trasie w m> "<polecenia,...|polecenia,...>" [parametry...]
N="$1"; A="$2"; T="$3"; shift 3; BOT= bash "$(dirname "$0")/bench.sh" "$N" 0 ${WARM:-12} -DriftAt=$A "-DriftTry=$T" -DriftEvery=${EVERY:-2} "$@"
