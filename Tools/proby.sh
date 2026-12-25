# Czas karty dla zestawów poleceń konsoli przy stojącym aucie, średnia z prób: proby.sh <nazwa> <miejsce w m> "<polecenia|polecenia|…>" [parametry...]
cd "$(dirname "$0")/.."; N="$1"; WARM=${WARM:-5} EVERY=${EVERY:-1.5} LIMIT=${LIMIT:-110} bash Tools/try.sh "$@" 2>&1 | grep -E "kod|Error:"; grep -h "Próba" Saved/Logs/$N.log | sed 's/.*Próba/Próba/'
