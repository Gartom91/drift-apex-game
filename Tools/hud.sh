# Wszystkie stany HUD-u obok wzorca: hud.sh <nazwa>
cd "$(dirname "$0")/.."; WARM=${WARM:-3} EVERY=.6 bash Tools/try.sh $1 2200 "drift.Hud idle|drift.Hud drift|drift.Hud count|drift.Hud wrong|drift.Hud load" 2>&1 | grep -E "kod|Próba|Error" ; "/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/hud-diff.py -- $1 2>&1 | grep -E "blad|Error|rozmiar"
