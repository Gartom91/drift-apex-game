"""Co zajmuje wątki podczas najdłuższych klatek: zryw.py <plik .utrace> [ile klatek] [od której sekundy od końca]. Wypisuje dla nich etapy z największym czasem własnym."""
import csv, os, subprocess, sys
T = sys.argv[1].replace('\\', '/'); N = int(sys.argv[2]) if len(sys.argv) > 2 else 4; Z = float(sys.argv[3]) if len(sys.argv) > 3 else 20; D = os.path.dirname(T) + '/'; X = os.environ.get('SILNIK', 'C:/Program Files/Epic Games/UE_5.8') + '/Engine/Binaries/Win64/UnrealInsights.exe'
def run(cmds):
    open(D + 'eks.rsp', 'w').write('\n'.join(cmds) + '\n'); subprocess.run([X, '-OpenTraceFile=' + T, '-NoUI', '-AutoQuit', '-ExecOnAnalysisCompleteCmd=@=' + D + 'eks.rsp', '-ABSLOG=' + D + 'ins.log'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=150)
run([f'TimingInsights.ExportTimingEvents {D}klatki.csv -columns=StartTime,Duration,TimerName -threads=GameThread* -timers=FEngineLoop::Tick'])
E = [(float(r['StartTime']), float(r['Duration'])) for r in csv.DictReader(open(D + 'klatki.csv', encoding='utf-8-sig'))]; end = E[-1][0]; E = sorted((e for e in E if e[0] > end - Z), key=lambda e: -e[1])[:N]
run([f'TimingInsights.ExportThreads {D}watki.csv'] + [f'TimingInsights.ExportTimerStatistics {D}{n}{i}.csv{w} -startTime={s:.3f} -endTime={s+d:.3f} -maxTimerCount=9000' for i, (s, d) in enumerate(E) for n, w in (('zryw', ''), ('zrywg', ' -threads=GPU*'))])
for i, (s, d) in enumerate(E):
    G = list(csv.DictReader(open(D + f'zrywg{i}.csv', encoding='utf-8-sig'))) if os.path.exists(D + f'zrywg{i}.csv') else []; print('karta:', ', '.join(f"{float(r['Excl'])*1e3:.1f} {r['Name'][:50]}" for r in sorted(G, key=lambda r: -float(r['Excl']))[:9]))
    L = [(float(r['Excl']) * 1e3, float(r['Incl']) * 1e3, r['Count'], r['Name']) for r in csv.DictReader(open(D + f'zryw{i}.csv', encoding='utf-8-sig'))]; print(f'== klatka {d*1e3:.0f} ms, {end - s:.1f} s przed końcem')
    for e, n, c, k in sorted((q for q in L if not any(w in q[3] for w in ('Wait', 'Idle', 'Sleep'))), reverse=True)[:14]: print(f'{e:7.1f} ms własne, {n:7.1f} łącznie, {c}x  {k[:100]}')
