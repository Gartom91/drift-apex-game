#!/bin/bash
# Próba przenikania na wszystkich trasach naraz: bash Tools/przejazd.sh [ile przeszkód każdego rodzaju] [trasy…]
cd /c/UE5/DriftApex; N=${1:-60}; shift; T=${*:-akiyama neon alpine canyon storm frost mud}; [ -n "$NOBUILD" ] || cmd //c "Tools\\przejazd.cmd" 2>&1 | grep -i "error" | head -5
for t in $T; do ./Intermediate/Przejazd/przejazd.exe Content/Drift/$t.hit $t $N x > Intermediate/prj_$t.txt & done; wait; for t in $T; do grep "^    \|prób.*rodz" Intermediate/prj_$t.txt | cut -c1-${SZER:-330}; done
