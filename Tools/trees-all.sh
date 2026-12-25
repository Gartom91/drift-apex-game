# Drzewa razem z materiałami i skompilowanymi shaderami: trees-all.sh. Najpierw materiały (siatki trzymają ich pliki otwarte), potem reszta równolegle.
cd "$(dirname "$0")/.."; bash Tools/ue.sh import-bark -run=DriftImport -Only=bark -AllowCommandletRendering; bash Tools/ue.sh check -run=DriftImport -Only=check -AllowCommandletRendering > Intermediate/check.out 2>&1 & 
wait; bash Tools/trees.sh 2>&1 | grep -v "^Shell"; tail -4 Intermediate/check.out
