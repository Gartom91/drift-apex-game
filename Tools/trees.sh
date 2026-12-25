# Drzewa od początku do końca: trees.sh. Kształty (kilka s), siatki części, a potem składanie w 4 procesach naraz.
cd "$(dirname "$0")/.."; "/c/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe" Tools/trees.py | tail -1; rm -f Content/Drift/trees/*.uasset # wszystko powstaje od nowa z trees.dax; stare drzewa trzymałyby nadpisywane części
bash Tools/ue.sh trees-0 -run=DriftImport -Only=trees | grep -v "wirtualn"; P=${PROCS:-4}
for i in $(seq 0 $((P - 1))); do bash Tools/ue.sh trees-join$i -run=DriftImport -Only=join -Part=$i -Of=$P & done; wait
