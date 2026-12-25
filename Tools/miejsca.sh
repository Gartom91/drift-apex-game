# Te same miejsca trasy w nowej wersji i w oryginale: miejsca.sh <trasa> <s1,s2,...> [parametry gry...]   ORYG=1: zdjęcia oryginału, NOWA=0: bez nowej wersji
# Zdjęcia: Saved/Bench/m_<trasa>_NN.png i o_<trasa>_NN.png, arkusz obok siebie: m_<trasa>.png
T="$1"; P="$(tr , "\n" <<< "$2" | sort -n | paste -sd,)"; shift 2; # gra jedzie po miejscach rosnąco
 cd "$(dirname "$0")/.."; IFS=, read -ra L <<< "$P"
if [ -n "$ORYG" ]; then C="0.2:A.race.setCam(${KAM:-4});A.ui.hud(false)"; t=1; for i in "${!L[@]}"; do n=$(printf %02d $i); C="$C|$t:const R=A.race;R.sim.place(${L[$i]});await R.world.prewarm(...R.ahead());R.updateCamera(0,true)|$((t+${CZEKAJ:-4})):zdjecie o_${T}_$n"; t=$((t+${CZEKAJ:-4}+1)); done; LIMIT=${LIMIT:-200} bash Tools/oryg.sh "auto&q=ULTRA&track=$T&mode=$([ "$T" = endless ] && echo endless || echo free)" "$C" | grep -v "^zdjęcie"; fi
if [ "$NOWA" != 0 ]; then rm -f Saved/Bench/m_${T}_[0-9][0-9].png; BOT= LIMIT=${LIMIT:-200} bash Tools/bench.sh m_$T 0 ${WARM:-3} -DriftTrack=$T -DriftMode=$([ "$T" = endless ] && echo endless || echo free) -DriftPlaces=$P "$@"; fi
F=(); for i in "${!L[@]}"; do n=$(printf %02d $i); for k in o m; do [ -f Saved/Bench/${k}_${T}_$n.png ] && F+=("C:/UE5/DriftApex/Saved/Bench/${k}_${T}_$n.png"); done; done
"/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/sheet.py -- C:/UE5/DriftApex/Saved/Bench/m_$T.png ${KOLUMNY:-2} ${SZER:-960} "${F[@]}" 2>&1 | grep -iE "error|zapis" ; ls -la Saved/Bench/m_$T.png
