# Trawy od początku do końca: grass.sh (kształty i siatki, ok. 30 s)
cd "$(dirname "$0")/.."; "/c/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" -X utf8 Tools/grass.py | tail -1; bash Tools/ue.sh import-grass -run=DriftImport -Only=grass -AllowCommandletRendering
