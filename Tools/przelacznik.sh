# Przełączanie path tracingu w trakcie jazdy, na spakowanej grze i bez okna: KOPIA=Proba GRA=1 przelacznik.sh <nazwa> <stoi|jazda> "<trasy>" [rywale]
# stoi:  auto stoi na starcie, PT wył. → wł. → wył. → wł. → jakość HIGH → REALISTIC; zdjęcia i czas karty w każdym stanie, więc widać, czy coś zostaje po poprzednim trybie
# jazda: jedzie bot, przełączanie w biegu i przez ekran ustawień, ze zmianą kamery (kabina, z góry), restartem i powrotem do menu
# DROGA=menu: path tracing przełączany jak przez gracza (pauza, ekran ustawień, przycisk), więc z UP=native widać też samoczynną zmianę DLAA na Jakość i z powrotem
# trasy: akiyama alpine canyon frost mud neon storm endless. Dalsze parametry (po liczbie rywali) idą do gry, np. -ini:Engine:[SystemSettings]:NNEDenoiser=0, gdy paczka ma stare ustawienia
cd "$(dirname "$0")/.."; N="$1"; R="$2"; T="$3"; V="${4:-0}"
PT() { echo "DA.save.settings.pt=$1;DA.applySettings()"; }; K() { echo "DA.save.settings.cam=$1;DA.applySettings()"; }; Q() { echo "DA.save.settings.quality='$1';DA.applySettings()"; }
C="1:Math.random=()=>0.3;Object.assign(DA.save.settings,{quality:'REALISTIC',up:'${UP:-quality}',pt:${START:-false},rt:true,cap:'max',fps:true,level:0,cam:4,damage:2});DA.applySettings()"; A=2
stan() { C="$C|$((A+$1)):fps x|$((A+$1+4)):fps $2|$((A+$1+4)):zdjecie ${N}_$2"; A=$((A+$1+5)); }
pt() { if [ "$DROGA" = menu ]; then C="$C|$A:klawisz Escape|$((A+1)):DA.ui.show('settings')|$((A+2)):DA.ui.act('tog','pt')|$((A+5)):klawisz Escape|$((A+6)):DA.resume()"; A=$((A+6)); else C="$C|$A:$(PT $1)"; fi; }
for t in $T; do M=free; K=$t; case $t in endless*) M=endless; K=akiyama; esac; [ "$V" -gt 0 ] && M=race
  C="$C|$A:DA.save.track='$K';DA.save.mode='$M';DA.save.rivals=$V;DA.ui.act('quick')"
  if [ "$R" = stoi ]; then
    stan 9 ${t}_1; pt true; stan 9 ${t}_2pt; pt false; stan 7 ${t}_3; pt true; stan 7 ${t}_4pt; C="$C|$A:$(Q HIGH)"; stan 7 ${t}_5high; C="$C|$A:$(Q REALISTIC)"; stan 7 ${t}_6pt
    C="$C|$A:$(PT false)"; A=$((A+4))
  else
    C="$C|$((A+6)):bot 1"; stan 10 ${t}_1; C="$C|$A:$(PT true)"; stan 10 ${t}_2pt; C="$C|$A:$(K 6)"; stan 3 ${t}_3kabina_pt; C="$C|$A:$(K 0)"; stan 3 ${t}_4gora_pt; C="$C|$A:$(K 4)"
    # przez pauzę i ekran ustawień, tak jak robi to gracz
    C="$C|$A:klawisz Escape|$((A+1)):DA.ui.show('settings')|$((A+2)):DA.ui.act('tog','pt')|$((A+9)):zdjecie ${N}_${t}_5ustawienia|$((A+10)):klawisz Escape|$((A+11)):DA.resume()"; A=$((A+11)); stan 3 ${t}_6
    # dwie zmiany w jednej sekundzie i restart w trakcie przełączania
    C="$C|$A:$(PT true)|$((A+1)):$(PT false)|$((A+2)):$(PT true)|$((A+3)):DA.restart()"; A=$((A+4)); C="$C|$((A+6)):bot 1"; stan 14 ${t}_7pt; C="$C|$A:$(PT false)"; A=$((A+6))
  fi
  C="$C|$A:stan|$((A+1)):klawisz Escape|$((A+2)):DA.ui.act('quit')"; A=$((A+8))
done
LIMIT=${LIMIT:-900} MANY=400 bash Tools/menu-try.sh "$N" "$C|$A:koniec" "${@:5}" > "Intermediate/$N.txt" 2>&1; grep "^kod" "Intermediate/$N.txt"
grep -aE "FPS |Render transition|Obraz: |Stan: |PRZYCIĘCIE|Error: |Fatal|Ensure|Trasa .*instanc" "Saved/Logs/$N.log" | grep -avE "FPS x|NGX|signed|sl_" | sed -E 's/^\[[^]]*\]\[ *[0-9]*\]//; s/LogDrift: Display: //' | cut -c1-240
