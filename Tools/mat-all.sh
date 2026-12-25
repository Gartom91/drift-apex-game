# Materiały (i tekstury) wszystkich klimatów naraz, a potem wybrane siatki podanych tras: mat-all.sh "<trasy do eksportu i importu>" "<siatki>"
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; cd "$(dirname "$0")/.."; G="$ORYGINAL"; I() { n="$1"; shift; (MANY=1 LIMIT=1500 bash Tools/ue.sh $n -run=DriftImport "$@" "-Game=$G" -nullrhi | cut -c1-200; grep "Error: " Intermediate/$n.log | head -5 | cut -c1-200); }
if [ -n "$1" ]; then for t in $1; do (node Tools/export-world.mjs "$G" $t - 2>&1 | grep -E "elementy|rror" | cut -c1-260) & done; wait; fi
if [ "$MATY" != 0 ]; then I imp_mat_akiyama "-Only=${CO:-mat}" -Track=akiyama; for t in alpine storm canyon mud neon frost; do I imp_mat_$t "-Only=${CO:-mat}" -Track=$t & done; wait; fi
if [ -n "$1" ]; then for t in $1; do I imp_wyb_$t -Only=world -Track=$t "-Mesh=$2" & done; wait; fi
