#!/usr/bin/env bash
# Wnętrza aut: eksport, obrazy zegarów, materiały i siatki. kabina.sh ["auta oddzielone przecinkiem"]; EKSPORT=0 pomija eksport, SIATKI=0 zostawia siatki
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; cd "$(dirname "$0")/.."; G="$ORYGINAL"
if [ "${EKSPORT:-1}" = 1 ]; then node Tools/export-cabin.mjs "$G" $1 & DAX_PAGE=cabin-tex.cjs node Tools/export-textures.mjs "$G" & wait; bash Tools/ue.sh kab_tex -run=DriftImport -Only=tex "-Tex=cab_*" "-Game=$G" -nullrhi; fi
bash Tools/ue.sh kab_mat -run=DriftImport -Only=wnetrze "-Game=$G" -nullrhi
[ "${SIATKI:-1}" = 1 ] && { n=0; for g in ${1:-s13x,kumo,shogun raijin,oni,kaiser vento,hannya}; do bash Tools/ue.sh kab_$n -run=DriftImport -Only=cabin -Car=$g "-Game=$G" -nullrhi & n=$((n+1)); done; wait; }
grep -h "LogDrift.*\(Error\|Warning\)\|Import, " Intermediate/kab_*.log | cut -c1-220
