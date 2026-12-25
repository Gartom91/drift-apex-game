# Głazy od początku do końca: rocks.sh (ok. 25 s)
cd "$(dirname "$0")/.."; "/c/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" -X utf8 Tools/rocks.py | tail -1; bash Tools/ue.sh import-rocks -run=DriftImport -Only=rocks -AllowCommandletRendering
