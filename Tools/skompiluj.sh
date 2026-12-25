# Kompiluje shadery materiałów wskazanych światów na zapas, żeby gra nie robiła tego przy pierwszym uruchomieniu: skompiluj.sh "<światy>" "<wzory nazw>" [ile naraz]
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; cd "$(dirname "$0")/.."; S=$SECONDS; N=${3:-2}
one() { bash Tools/ue.sh "komp_$1_${2%%_*}" -run=DriftImport -Only=check -Track=$1 "-Mats=$2" "-Game=$ORYGINAL" -AllowCommandletRendering > "Intermediate/komp_$1_${2%%_*}.txt" 2>&1; echo "$1 $2: $(grep -o 'Materiały: .*' "Intermediate/komp_$1_${2%%_*}.txt" | tail -1) ($((SECONDS-S)) s)"; grep "Materiał M" "Intermediate/komp_$1_${2%%_*}.txt" | cut -c1-400 | head -5; }
for m in $2; do for t in $1; do while [ $(jobs -rp | wc -l) -ge $N ]; do sleep 1; done; one $t "$m" & sleep 8; done; done; wait; echo "koniec ($((SECONDS-S)) s)"
