# Sam teren podanych tras (albo wszystkich), po trzy naraz: bash Tools/teren.sh "<trasy>" [parametry importu]
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; cd "$(dirname "$0")/.."; G="-Game=$ORYGINAL"
one() { bash Tools/ue.sh teren_$1 -run=DriftImport -Only=world -Track=$1 "-Mesh=ground_t*" "$G" -nullrhi "${@:2}" > /dev/null 2>&1; echo "$1: $(grep -o 'Import, trasa: .*' Intermediate/teren_$1.log | tail -1) błędy: $(grep -i 'error:' Intermediate/teren_$1.log | grep -vc UnifiedError)"; }
for t in ${1:-akiyama neon alpine canyon storm frost mud endless}; do while [ $(jobs -rp | wc -l) -ge ${MANY:-3} ]; do wait -n; done; one $t "${@:2}" & sleep 4; done; wait
