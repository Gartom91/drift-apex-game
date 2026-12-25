#!/bin/bash
# Porównuje dźwięk z oryginałem. bash Tools/sound.sh <folder gry> [ref = nagraj wzorzec od nowa]
cd "$(dirname "$0")/.."; G="$1"; D='C:/UE5/DriftApex/Intermediate/sound'; mkdir -p Intermediate/sound
if [ "$2" = ref ] || [ ! -f Intermediate/sound/muzyka.ref ]; then env -u ELECTRON_RUN_AS_NODE DAX_SOUND="[\"$G\",\"$D\"]" timeout 110 ./Intermediate/electron/dist/electron.exe Tools/sound-ref.cjs 2>&1 | grep -v "ERROR:\|^$" | cut -c1-600 & fi
cmd //c "Tools\\sound.cmd" > Intermediate/sb.log 2>&1; R=$?; wait; if [ $R != 0 ]; then grep "error" Intermediate/sb.log | head; exit 1; fi; ./Intermediate/sound/sound.exe Intermediate/sound; PYTHONUTF8=1 "C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" Tools/sound-bands.py Intermediate/sound silnik v8 opony tunel zdarzenia muzyka
