# Zdjęcia łączeń odcinków trasy bez końca: laczenia.sh "<trasy>" <ziarno> [parametry...]; zdjęcia Saved/Bench/lk_<trasa>_NN.png, arkusz lk_sheet.png (wiersz na trasę: z drogi, z góry, z góry, od tyłu)
cd "$(dirname "$0")/.."; T="$1"; S="$2"; shift 2; F=()
for t in $T; do
  read -ra L <<< "$(./Intermediate/Petla/petla.exe miejsca $t $S | head -1)"; j() { echo "${L[$1]#*:}"; }; A=$(j ${J1:-2}); B=$(j ${J2:-4}); C=$(j ${J3:-6}); D=$(j ${J4:-8})
  Q="drift.Eye $((A-32));1;1.8;$((A+15));0;.6;62|drift.Eye $((B-70));0;38;$((B+10));0;0;70|drift.Eye $((C-70));0;38;$((C+10));0;0;70|drift.Eye $((D+36));1;1.8;$((D-8));0;.6;62"
  WARM=${WARM:-5} EVERY=${EVERY:-2} LIMIT=${LIMIT:-150} bash Tools/try.sh lk_$t $((A-40)) "$Q" -DriftTrack=$t -DriftMode=endless -DriftRoad=$S "$@" 2>&1 | grep "kod\|Error\|Trasa \|Rozst\|Ruchome\|Start\|GPU" | cut -c1-260; for i in 0 1 2 3; do F+=("C:/UE5/DriftApex/Saved/Bench/lk_${t}_0$i.png"); done
done
"/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/sheet.py -- C:/UE5/DriftApex/Saved/Bench/lk_sheet.png 4 720 "${F[@]}" 2>&1 | grep -iE "error"; ls -la Saved/Bench/lk_sheet.png
