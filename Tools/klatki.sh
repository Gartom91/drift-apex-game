# Układa kolejne obrazy z fg.sh na jednym arkuszu: klatki.sh <nazwa> <od> <ile> <kolumny> <szerokość>
cd "$(dirname "$0")/.."; P=C:/UE5/DriftApex/Saved/Bench; L=""; for i in $(seq $2 $(($2 + $3 - 1))); do L="$L $P/fg/$1_$(printf %03d $i).bmp"; done
"/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/sheet.py -- $P/fg_$1.png $4 $5 $L >/dev/null 2>&1; ls Saved/Bench/fg_$1.png
