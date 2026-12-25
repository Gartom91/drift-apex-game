#!/usr/bin/env bash
# Modele wszystkich aut: cztery naraz. bash Tools/cars.sh [auta oddzielone spacją]
cd "$(dirname "$0")/.."; PY="C:/Program Files/Blender Foundation/Blender 5.3/5.3/python/bin/python.exe"; mkdir -p Intermediate/log; export PYTHONUTF8=1
printf '%s\n' ${1:-s13x kumo shogun raijin oni kaiser vento hannya} | xargs -P 4 -I{} sh -c "\"$PY\" Tools/car.py {} > Intermediate/log/car_{}.log 2>&1; echo {}: \$(tail -1 Intermediate/log/car_{}.log)"
