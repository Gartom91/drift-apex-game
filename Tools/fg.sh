# Nagrywa kolejne obrazy z ekranu przy generowaniu klatek (gra działa w oknie): fg.sh <nazwa> <ile obrazów> <od której sekundy jazdy> "<x y w h>" [parametry...]
# Obrazy: Saved/Bench/fg/<nazwa>_000.png…, odstępy między nimi: Saved/Bench/fg/<nazwa>.txt
cd "$(dirname "$0")/.."; N="$1"; I="$2"; S="$3"; R="$4"; shift 4; mkdir -p Saved/Bench/fg; rm -f Saved/Bench/fg/${N}_*.png Saved/Bench/fg/$N.txt Saved/Logs/$N.log
OKNO=1 LIMIT=${LIMIT:-130} bash Tools/bench.sh $N $((S + 12)) 4 "-dpcvars=r.Streamline.InitializePlugin=1${CV:+,$CV}" "$@" > Intermediate/T/fg_$N.txt 2>&1 &
for i in $(seq 240); do grep -q "Start po" Saved/Logs/$N.log 2>/dev/null && break; sleep .5; done; sleep "$S"
P=$(powershell -NoProfile -Command "(Get-CimInstance Win32_Process -Filter \"Name='UnrealEditor.exe'\" | Where-Object { \$_.CommandLine -match '-DriftSay=$N ' }).ProcessId" | tr -d '\r' | head -1)
./Intermediate/Okno/okno.exe "$P" $I Saved/Bench/fg/$N ${EACH:-1} $R > Saved/Bench/fg/$N.txt; wait; cat Saved/Bench/fg/$N.txt | cut -c1-900; python Tools/wynik.py $N
