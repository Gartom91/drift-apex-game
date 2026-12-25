# Arkusz z wycinków w pełnej ostrości: wytnij.sh <wynik> <kolumny> <szerokość> <wysokość> "<zdjęcie> <x> <y>" ... (nazwy bez .png, z Saved/Bench)
cd "$(dirname "$0")/.."; O="$1"; K="$2"; W="$3"; H="$4"; shift 4; R=C:/UE5/DriftApex/Saved/Bench; B="/c/Program Files/Blender Foundation/Blender 5.3/blender.exe"; L=(); I=0
for q in "$@"; do set -- $q; mkdir -p Saved/Bench/wyc; T=$R/wyc/${O}_$I.png; "$B" -b --factory-startup -P Tools/crop.py -- $R/$1.png $T $2 $3 $W $H 1 >/dev/null 2>&1 & L+=($T); I=$((I+1)); done; wait
"$B" -b --factory-startup -P Tools/sheet.py -- $R/$O.png $K $W "${L[@]}" >/dev/null 2>&1; ls Saved/Bench/$O.png
