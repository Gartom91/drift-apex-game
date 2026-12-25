# Cały Neon od nowa: eksport obu światów, materiały, import. Dzienniki: Intermediate/exp_*.log, Intermediate/ue_*.log
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; cd "$(dirname "$0")/.."; W="$ORYGINAL"; S=$SECONDS
for t in neon endless_neon; do (node --max-old-space-size=12000 Tools/export-world.mjs "$W" $t - > Intermediate/exp_$t.log 2>&1; echo "eksport $t: $(grep -c "$t.dax:" Intermediate/exp_$t.log) ($((SECONDS-S)) s)") & done; wait
grep -q "neon.dax:" Intermediate/exp_neon.log && grep -q "endless_neon.dax:" Intermediate/exp_endless_neon.log || { echo "eksport nieudany"; exit 1; }
for t in neon endless_neon; do LIMIT=600 bash Tools/ue.sh imp_mat_$t -run=DriftImport "-Only=tex,mat" -Track=$t "-Game=$W" -nullrhi > /dev/null 2>&1; echo "materiały $t: kod $? ($((SECONDS-S)) s)"; done
for t in neon endless_neon; do (MANY=1 LIMIT=3600 bash Tools/ue.sh imp_world_$t -run=DriftImport -Only=world -Track=$t "-Game=$W" -nullrhi > Intermediate/iw_$t.log 2>&1; echo "świat $t: kod $? ($((SECONDS-S)) s)") & done; wait
