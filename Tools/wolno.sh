# Czy ruchome przedmioty wchodzą w karoserię: wolno.sh <trasa...>; każda prędkość osobno, wszystko naraz. Wynik: rodzaj | prędkość: ile prób z rzeczą głębiej niż 18 cm przez ponad 0,2 s.
cd "$(dirname "$0")/.."; O=Intermediate/T; for t in "$@"; do for v in 1.5 3 6 12 25 50; do (timeout ${LIMIT:-80} ./Intermediate/Zderzenia/zderzenia.exe Content/Drift wolno $t $v > $O/w_${t}_$v.txt 2>&1) & done; done; wait
for t in "$@"; do paste -d' ' <(cut -c1-54 $O/w_${t}_1.5.txt) $(for v in 3 6 12 25 50; do cut -c27-54 $O/w_${t}_$v.txt > $O/w_c$v.tmp; echo $O/w_c$v.tmp; done); done
