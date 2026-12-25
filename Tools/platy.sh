#!/usr/bin/env bash
# Same płaty terenu od nowa (gdy zmienił się ich import, a nie plik świata): platy.sh "<światy>" [ile naraz]. Reszta siatek bez zmian.
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; cd "$(dirname "$0")/.."; W="$ORYGINAL"; S=$SECONDS; N=${2:-3}; export MSYS2_ARG_CONV_EXCL="-Mesh="
one() { LIMIT=1500 bash Tools/ue.sh pl_$1 -run=DriftImport -Only=world -Track=$1 "-Mesh=ground_t*" -Force "-Game=$W" -nullrhi > Intermediate/pl_$1.txt 2>&1; echo "$1: $(head -1 Intermediate/pl_$1.txt), $(grep -ao 'siatek, .*trójkątów' Intermediate/pl_$1.txt | tail -1), błędów $(grep -c 'Error' Intermediate/pl_$1.txt) ($((SECONDS-S)) s)"; }
for t in $1; do while [ $(jobs -rp | wc -l) -ge $N ]; do sleep 1; done; one $t & sleep 2; done; wait; echo "koniec ($((SECONDS-S)) s)"
