# Równość ruchu przy generowaniu klatek, na całym ekranie i w wyścigu (ok. 1,5 min): rytm.sh <nazwa> <trasa> "<układ|...>" [sekund na układ]
# Układ to „nazwa;synchronizacja 0/1;tryb 1 stały, 3 dopasowany;ile dodatkowych klatek" (nazwa bez spacji); sama nazwa zostawia to, co ustawiło menu (AUTO). Na końcu każdego układu okno.exe zapisuje odstępy między obrazami, które pojawiły się na ekranie.
cd "$(dirname "$0")/.."; N="$1"; T="$2"; J=${4:-4}; D="Build/${KOPIA:-Gra}/Windows/DriftApex/Saved"; L="Saved/Logs/$N.log"; mkdir -p "$D" Saved/Bench/rytm; echo -n 1 > "$D/klatki_proba.txt"; rm -f "$L" Saved/Bench/rytm/$N.*
C="1:Object.assign(DA.save.settings,{quality:'REALISTIC',up:'quality',pt:${PT:-true},cap:'max',fps:true,fg:true,fgx:4,level:0});DA.applySettings()|2:DA.save.track='$T';DA.save.mode='race';DA.save.rivals=3;DA.ui.act('quick')|9:bot 1"; A=12; K=""
IFS='|' read -ra Q <<< "$3"; for q in "${Q[@]}"; do IFS=';' read -r n v m k <<< "$q"; K="$K $n"; [ -n "$v" ] && C="$C|$A:silnik r.VSync $v|$A:silnik r.Streamline.DLSSG.Enable $m|$A:silnik r.Streamline.DLSSG.FramesToGenerate $k"; C="$C|$((A+2)):silnik drift.FgPace $n;$J"; A=$((A+5+J)); done
( for i in $(seq 200); do grep -qa "Próba menu 9" "$L" 2>/dev/null && break; sleep .5; done
  P=$(powershell -NoProfile -Command "(Get-CimInstance Win32_Process -Filter \"Name='DriftApex.exe'\" | Where-Object { \$_.CommandLine -match 'Logs.+$N\.log' } | Sort-Object WorkingSetSize | Select-Object -Last 1).ProcessId" | tr -d '\r')
  for n in $K; do for i in $(seq 200); do grep -qa "Rytm $n: gra" "$L" && break; sleep .1; done; echo "$n $(timeout 6 ./Intermediate/Okno/okno.exe "$P" 260 Saved/Bench/rytm/x 1 0 0 16 16 2>&1 | head -1)" >> Saved/Bench/rytm/$N.txt; done ) &
GRA=1 OKNO=1 PELNY=1 LIMIT=${LIMIT:-150} bash Tools/menu-try.sh "$N" "$C|$A:koniec" -dpcvars=r.Streamline.InitializePlugin=1 > "Intermediate/$N.txt" 2>&1; wait; rm -f Saved/Bench/rytm/x_*.bmp; grep "^kod" "Intermediate/$N.txt"; grep -a "Rytm \|Fatal\|appError\|DRS VSync\|NVCPL" "$L" | sed 's/^\[[^]]*\]\[ *[0-9]*\]//;s/LogStreamlineAPI.*RSYNC/NVIDIA/' | awk '!s[$0]++' | cut -c1-330
python - "Saved/Bench/rytm/$N.txt" <<'PY'
import re,sys,statistics as st
H=165.0
for l in open(sys.argv[1],encoding='utf-8',errors='replace'):
    n=l.split()[0]; v=[float(x) for x in re.findall(r'\d+\.\d+',l.split('ms:')[-1])] if 'ms:' in l else []
    if len(v)<20: print(n,'brak nagrania:',l.strip()[:120]); continue
    q=[round(x*H/1000) for x in v]; c={k:sum(1 for x in q if x==k)*100/len(q) for k in sorted(set(q))}
    print(f"{n}: na ekranie {1000/st.mean(v):.0f} obrazów/s, odstępy w odświeżeniach (165 Hz): "+', '.join(f"{k}: {p:.0f}%" for k,p in c.items() if p>=.5)+f"; odchylenie {st.pstdev(v):.1f} ms, najdłuższy {max(v):.0f} ms")
PY
