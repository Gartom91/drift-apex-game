"""Co zajmuje wątek rysowania w wolnych chwilach: slad.py <plik .utrace>. Porównuje średni czas etapów w najwolniejszych i zwykłych oknach po 0,4 s."""
import csv, os, subprocess, sys
WHO = sys.argv[2] if len(sys.argv) > 2 else 'RenderThread*'; T = sys.argv[1].replace('\\', '/'); D = os.path.dirname(T) + '/'; X = os.environ.get('SILNIK', 'C:/Program Files/Epic Games/UE_5.8') + '/Engine/Binaries/Win64/UnrealInsights.exe'
def run(cmds):
    open(D + 'eks.rsp', 'w').write('\n'.join(cmds) + '\n'); subprocess.run([X, '-OpenTraceFile=' + T, '-NoUI', '-AutoQuit', '-ExecOnAnalysisCompleteCmd=@=' + D + 'eks.rsp', '-ABSLOG=' + D + 'ins.log'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=100)
run([f'TimingInsights.ExportTimingEvents {D}klatki.csv -columns=StartTime,Duration,TimerName -threads=RenderThread* -timers=FDeferredShadingSceneRenderer_Render'])
E = [(float(r['StartTime']), float(r['Duration'])) for r in csv.DictReader(open(D + 'klatki.csv', encoding='utf-8-sig'))]; end = E[-1][0]; E = [e for e in E if e[0] > end - 22]
W = {}
for s, d in E: W.setdefault(int(s / .4), []).append(d)
M = sorted(((sum(v) / len(v), k) for k, v in W.items() if len(v) > 5), reverse=True); slow, fast = M[1][1] * .4, M[len(M) // 2][1] * .4; print(f'wolne okno {slow:.1f} s: {M[1][0]*1e3:.1f} ms, zwykłe {fast:.1f} s: {M[len(M)//2][0]*1e3:.1f} ms')
run([f'TimingInsights.ExportTimerStatistics {D}{n}.csv -threads={WHO} -startTime={t:.3f} -endTime={t+.4:.3f} -maxTimerCount=5000' for n, t in (('wolne', slow), ('zwykle', fast))])
R = {}
for n in ('wolne', 'zwykle'):
    L = list(csv.DictReader(open(D + n + '.csv', encoding='utf-8-sig'))); f = max(1, sum(1 for s, d in E if (slow if n == 'wolne' else fast) <= s < (slow if n == 'wolne' else fast) + .4))
    for r in L: q = R.setdefault(r['Name'], {}); q[n] = (float(r['Incl']) / f * 1e3, float(r['Excl']) / f * 1e3)
O = sorted(R.items(), key=lambda q: -(q[1].get('wolne', (0, 0))[1] - q[1].get('zwykle', (0, 0))[1])); print('na klatkę: wolne ms | zwykłe ms (czas własny), w nawiasie łączny; wątki: ' + WHO)
for k, v in O[:16]: a, b = v.get('wolne', (0, 0)), v.get('zwykle', (0, 0)); print(f'{a[1]:7.2f} | {b[1]:6.2f}  ({a[0]:.2f} | {b[0]:.2f})  {k[:90]}')
