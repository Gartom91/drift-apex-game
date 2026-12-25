# Wszystko, co próbka jakości dokłada do danych z oryginalnej gry: auto, drzewa, trawy, głazy, a na końcu kontrola materiałów. Ok. 6 min.
cd "$(dirname "$0")/.."; "/c/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" -X utf8 Tools/car.py | tail -1
bash Tools/ue.sh import-apexmat -run=DriftImport -Only=apexmat -AllowCommandletRendering; bash Tools/ue.sh import-bark -run=DriftImport -Only=bark -AllowCommandletRendering; bash Tools/trees.sh; bash Tools/grass.sh; bash Tools/rocks.sh; bash Tools/ue.sh check -run=DriftImport -Only=check -AllowCommandletRendering | tail -2
"/c/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" -X utf8 Tools/cacti.py | tail -1; bash Tools/ue.sh imp_cacti -run=DriftImport -Only=cacti -nullrhi | tail -2
