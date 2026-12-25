# FPS spakowanej gry bez okna, ustępuje graczowi: fps-w-tle.sh <przedrostek> <sekundy> "<trasa:rywale ...>"
cd "$(dirname "$0")/.."; rm -f Intermediate/stop.txt; powershell -NoProfile -ExecutionPolicy Bypass -File Tools/ustap.ps1 & W=$!; sleep 1
for q in $3; do [ -f Intermediate/stop.txt ] && { echo "przerwane, bo gra ruszyła"; break; }; t=${q%:*}; r=${q#*:}; X="-DriftMode=free"; [ $r != 0 ] && X="-DriftMode=race -DriftRivals=$r"; bash Tools/gra-fps.sh $1$r $t $2 -DriftQuality=REALISTIC -DriftUp=quality -DriftPt -DriftWarm=8 $X; done; kill $W 2>/dev/null
