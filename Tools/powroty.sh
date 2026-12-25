# Czy z każdej trasy da się wrócić do menu i wjechać na następną, a na końcu wyjść z gry: powroty.sh <nazwa> "<trasy>" [sekund jazdy] ["<ustawienia JS>"]. GRA=1: spakowana gra
cd "$(dirname "$0")/.."; N="$1"; T="$2"; J=${3:-8}; U=${4:-"quality:'REALISTIC',up:'quality',pt:true,cap:'max',fps:true,level:0"}; A=2; C="1:Object.assign(DA.save.settings,{$U});DA.applySettings()"
for t in $T; do M=race; R=$t; [ "$t" = endless ] && { M=endless; R=akiyama; }; C="$C|$A:DA.save.track='$R';DA.save.mode='$M';DA.save.rivals=${RYWALE:-2};DA.ui.act('quick')|$((A+8)):bot 1|$((A+8+J)):klawisz Escape|$((A+9+J)):DA.ui.act('quit')"; A=$((A+14+J)); done
LIMIT=${LIMIT:-560} bash Tools/menu-try.sh "$N" "$C|$A:koniec" > "Intermediate/$N.txt" 2>&1; grep "^kod" "Intermediate/$N.txt"
grep -a "Trasa .*instanc\|Garaż gotowy\|appError\|Preparing to exit\|Error: \|PRZYCIĘCIE" Saved/Logs/$N.log | grep -v "NGX\|signed\|sl_" | sed 's/^\[[^]]*\]\[ *[0-9]*\]//' | cut -c1-170
