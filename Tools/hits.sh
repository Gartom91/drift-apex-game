#!/bin/bash
# Kompiluje samodzielne porównanie i sprawdza zderzenia; bez udanej kompilacji nic nie uruchamia. bash Tools/hits.sh [ile linii różnic]
cd "$(dirname "$0")/.."; cmd //c "Tools\\compare.cmd build" > Intermediate/cb.log 2>&1; if grep -q "error" Intermediate/cb.log; then grep "error" Intermediate/cb.log | head; exit 1; fi
./Intermediate/Compare/compare.exe Tools/reference.bin -p zderzenia > Intermediate/hits.md; echo "różnych: $(grep -c '<!--' Intermediate/hits.md)"; grep '<!--' Intermediate/hits.md | cut -c1-330 | head -${1:-12}; grep -v '<!--' Intermediate/hits.md
