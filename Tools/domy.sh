# Nowe domy, materiały i zdjęcia domów: eksport wybranych tras, a potem import samych budynków. domy.sh "<trasy>" [siatki]
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; cd "$(dirname "$0")/.."; G="$ORYGINAL"; M="${2:-bldg*}"
for t in $1; do (node Tools/export-world.mjs "$G" $t - 2>&1 | grep -E "deski|przeszkody|trójk" | cut -c1-260) & done; wait
[ "$MATY" = 0 ] || MANY=2 LIMIT=1500 bash Tools/ue.sh imp_mat_akiyama -run=DriftImport "-Only=tex,mat" -Track=akiyama "-Game=$G" -nullrhi | cut -c1-200
for t in $1; do (MANY=2 LIMIT=1500 bash Tools/ue.sh imp_domy_$t -run=DriftImport -Only=world -Track=$t "-Mesh=$M" "-Game=$G" -nullrhi | cut -c1-200) & done; wait
