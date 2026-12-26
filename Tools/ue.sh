# Uruchamia polecenie edytora i wypisuje skrót: ue.sh <nazwa dziennika> <parametry...>
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; N="$1"; shift; cd "$(dirname "$0")/.."; U="$SILNIK/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"; S=$(date +%s)
env "${ZEN[@]}" "$U" 'C:\UE5\DriftApex\DriftApex.uproject' "$@" -unattended -nopause -nosplash -stdout -FullStdOutLogOutput > "Intermediate/$N.log" 2>&1; echo "kod $? po $(( $(date +%s) - S )) s"
grep -E "LogDrift|error X|Error:|Fatal|Failed to compile|Ensure" "Intermediate/$N.log" | sed -E 's/^\[[^]]*\]\[ *[0-9]+\]//' | cut -c1-${WIDE:-420} | awk '!s[$0]++' | head -${MANY:-40}
