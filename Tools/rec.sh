# Nagranie klatka po klatce: rec.sh <nazwa> <miejsce w m> <liczba zdjęć> [parametry...]; wynik w Saved/Bench/rec. Dodaj -DriftBot, żeby auto jechało.
N="$1"; A="$2"; K="$3"; shift 3; rm -f "$(dirname "$0")/../Saved/Bench/rec/${N}"_*.png; BOT= bash "$(dirname "$0")/bench.sh" "$N" 0 1 -DriftAt=$A -DriftRec=$K "$@" 2>&1 | grep "kod\|Error"; ls "$(dirname "$0")/../Saved/Bench/rec" | grep -c "^${N}_"
