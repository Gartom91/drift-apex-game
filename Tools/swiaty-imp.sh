# Same siatki wskazanych światów, bez eksportu: swiaty-imp.sh "<światy>" [ile naraz]. Budowane są tylko zmienione, na końcu zapis skrótów.
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; cd "$(dirname "$0")/.."; W="$ORYGINAL"; S=$SECONDS; N=${2:-4}
one() { LIMIT=3000 bash Tools/ue.sh sw_$1 -run=DriftImport -Only=world -Track=$1 "-Game=$W" -nullrhi > Intermediate/sw_$1.txt 2>&1; echo "$1: $(head -1 Intermediate/sw_$1.txt), $(grep -o 'bez zmian.*' Intermediate/sw_$1.txt | head -1) $(grep -c 'Error' Intermediate/sw_$1.txt) błędów ($((SECONDS-S)) s)"; }
for t in $1; do while [ $(jobs -rp | wc -l) -ge $N ]; do sleep 1; done; one $t & sleep 3; done; wait; echo "koniec ($((SECONDS-S)) s)"
