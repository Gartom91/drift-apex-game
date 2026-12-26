// Sprawdza, czy zrodla w UE (ktorych nie da sie tu skompilowac) zawieraja wyrazenia, na ktorych opieraja sie lustra w test052_main.cpp (MixThrottle) i dax-valid.mjs (load).
// Uzycie (z folderu projektu): node Tools/Test052/zrodla.mjs
import fs from 'node:fs';
let pass = 0, fail = 0; const check = (c, m) => { if (c) pass++; else { fail++; console.log('  FAIL ' + m); } };
const src = (f) => fs.readFileSync(f, 'utf8').replace(/\r\n/g, '\n'); const squash = (s) => s.replace(/\s+/g, ' ');
const car = squash(src('Source/DriftApex/DriftCar.cpp')), dax = squash(src('Source/DriftApex/DaxFile.cpp')), daxh = squash(src('Source/DriftApex/DaxFile.h')), actor = squash(src('Source/DriftApex/DriftTrackActor.cpp')), drive = squash(src('Source/DriftCore/Private/Drive.cpp')), driveh = squash(src('Source/DriftCore/Public/Drift/Drive.h'));
const has = (t, s, m) => check(t.includes(squash(s)), m + '  <- brak: ' + squash(s).slice(0, 110));
console.log('[zrodla] spusty i pedaly (DriftCar.cpp ReadInput)');
has(car, 'Run->keyThrottle += clampd((Up ? 1 : 0) - Run->keyThrottle, -9 * Dt, 7 * Dt);', 'rampa gazu klawiatury na stanie z Run');
has(car, 'Run->keyBrake += clampd((Dn ? 1 : 0) - Run->keyBrake, -10 * Dt, 6 * Dt);', 'rampa hamulca klawiatury na stanie z Run');
has(car, 'In.throttle = !Up && G > 0 ? G : std::max(Run->keyThrottle, G);', 'gaz = spust albo max(klawisz, spust) - lustro MixThrottle');
has(car, 'In.brake = !Dn && H > 0 ? H : std::max(Run->keyBrake, H);', 'hamulec = spust albo max(klawisz, spust)');
check(!/In\.throttle \+= clampd/.test(car) && !/In\.brake \+= clampd/.test(car), 'stara rampa na In.throttle/In.brake zostala w kodzie (zapis po spuscie nadpisywalby rampe)');
console.log('[zrodla] zegar wyscigu i rywale');
check(!/Update\(Dt, (true|false), S\.s, All, Run->time\)/.test(car), 'rywale dostaja jeszcze Run->time (zamrozony po mecie)'); check((car.match(/All, Run->RaceTime\(\)\)/g) || []).length === 2, 'oczekiwano dwoch wywolan Rival::Update z Run->RaceTime() (Duel i Rivals)');
has(driveh, 'double RaceTime() const { return n * kDt; }', 'RaceTime = n * kDt'); has(driveh, 'uint64_t n = 0;', 'licznik krokow 64-bitowy'); has(drive, 'const bool stopped = finished || done;', 'stan stopped'); has(drive, 'if (!stopped) time = RaceTime();', 'zegar gracza stoi po mecie'); has(driveh, 'wounds.Wreck(sim.car, h, 1, RaceTime())', 'Wreck uzywa zegara wyscigu');
console.log('[zrodla] punkty i powrot');
has(drive, 'const bool contact = !sim.air && (!c.body.on || c.body.wheels > 0);', 'kontakt z podlozem'); has(drive, 'const bool ok = contact && c.speed > 25 / 3.6', 'kontakt wchodzi do warunku driftu'); has(drive, 'void Run::Respawn() { if (!finished && !done && back.Start()) score.Fail("RESET"); }', 'Respawn blokowany po mecie'); has(drive, 'keys.v = keyThrottle = keyBrake = 0;', 'Restart zeruje pedaly');
console.log('[zrodla] DAX');
has(daxh, 'bool Load(const FString& File, bool bTrack = false);', 'podpis Load'); has(actor, 'F.Load(FPaths::ProjectContentDir() / TEXT("Drift") / Track + TEXT(".dat"), /*bTrack=*/true)', 'tor wczytuje DAX z bTrack=true');
has(dax, 'const uint8* Size = Bytes.GetData() + 4;', 'dlugosc czytana bajt po bajcie'); has(dax, 'if (Len >= uint32(MAX_int32) || int64(Len) > Bytes.Num() - 8)', 'granica dlugosci naglowka'); has(dax, 'TryGetArrayField(TEXT("place"), Places)', 'wymagana tablica place'); has(dax, 'At->Num() != 3', 'place.at ma 3 liczby'); has(dax, '!FMath::IsFinite(Axis->AsNumber())', 'liczby skonczone'); has(dax, 'Axis->Type != EJson::Number', 'tylko liczby'); has(dax, 'Head = MoveTemp(Parsed);', 'Head ustawiany dopiero po walidacji'); has(dax, 'Head.Reset();', 'Head czyszczony na wejsciu');
const others = ['Source/DriftApexEditor/DriftImportCommandlet.cpp'].map((f) => src(f)).join('\n'); check(!/\.Load\([^)]*,\s*(true|\/\*bTrack)/.test(others), 'edytor wola Load z bTrack=true dla plikow, ktore nie sa trasami');
console.log('[zrodla] punkty kontrolne w UE (DriftCar.cpp/.h)');
{
  const carRaw = src('Source/DriftApex/DriftCar.cpp'), carH = squash(src('Source/DriftApex/DriftCar.h'));
  const at = (t, x) => t.indexOf(squash(x));
  const iBefore = at(car, 'const size_t SplitsBefore = Run->Splits().size();'), iStep = at(car, 'Run->Step(); Steps++;'), iShow = at(car, 'if (Splits.size() > SplitsBefore) ShowCheckpoint(int32(Splits.size()) - 1, Splits.back());'), iRules = at(car, 'if (!Run->done) Rules(Dt);');
  check(iBefore > 0 && iStep > iBefore && iShow > iStep && iRules > iShow, `kolejnosc w Tick: SplitsBefore(${iBefore}) < Step(${iStep}) < ShowCheckpoint(${iShow}) < Rules(${iRules})`);
  check((car.match(/ShowCheckpoint\(/g) || []).length === 2, 'ShowCheckpoint ma byc wolane z jednego miejsca (plus definicja)');
  const body = squash((carRaw.match(/void ADriftCar::ShowCheckpoint[\s\S]*?\n}\n/) || [''])[0]); check(body.length > 100, 'nie znaleziono ShowCheckpoint');
  const iD = body.indexOf('Say(TEXT("delta")'), iU = body.indexOf('Ui("ok")'), iT = body.indexOf('Say(TEXT("toast")'); check(iD > 0 && iU > iD && iT > iU, `ShowCheckpoint: kolejnosc delta(${iD}) < dzwiek(${iU}) < toast(${iT})`);
  check((body.match(/Ui\("ok"\)/g) || []).length === 1 && (car.match(/Ui\("ok"\)/g) || []).length === 1, 'dzwiek "ok" ma byc dokladnie jeden w calym DriftCar.cpp (jeden na wywolanie)');
  check(body.includes('BestSplits.IsValidIndex(Index)') && body.includes('Time - BestSplits[Index]'), 'delta = czas kroku - rekord, tylko dla istniejacego indeksu'); check(!body.includes('Run->time'), 'ShowCheckpoint czyta Run->time zamiast czasu zapisanego w kroku'); check(body.includes('FromInt(Index + 1)') && body.includes('FloorToInt32(Time * 1000)'), 'numer i czas w toascie z Index/Time');
  const rules = squash((carRaw.match(/void ADriftCar::Rules[\s\S]*?\n}\n/) || [''])[0]); check(rules.length > 100 && !/Cps|Cpi|Splits\.Add|Splits/.test(rules), 'Rules nadal liczy punkty kontrolne (Cps/Cpi/Splits)');
  check(!/\bCps\b|\bCpi\b/.test(carH) && !/TArray<double>[^;]*\bSplits\b/.test(carH), 'DriftCar.h zostawil stare Cps/Cpi/Splits'); check(!/\bCpi\b|\bCps\b/.test(car), 'DriftCar.cpp uzywa jeszcze Cpi/Cps');
  const countdown = squash((carRaw.match(/void ADriftCar::Countdown[^\n]*/) || [''])[0]); check(countdown.length > 20 && !/Splits|Cpi/.test(countdown), 'Countdown nadal resetuje punkty (robi to Run::Restart)');
  const again = squash((carRaw.match(/void ADriftCar::Again[^\n]*/) || [''])[0]); check(again.indexOf('Run->Restart();') > 0 && again.indexOf('Run->Restart();') < again.indexOf('Countdown();') && again.includes('M->ResetRun()'), 'Again: Run->Restart() przed Countdown(), potem ResetRun');
  const fin = squash((carRaw.match(/void ADriftCar::Finish[\s\S]*?\n}\n/) || [''])[0]); check(/BestSplits\.Reset\(\);\s*for \(double Split : Run->Splits\(\)\) BestSplits\.Add\(Split\);/.test(fin), 'RecordSplits ma zastepowac BestSplits (Reset + Add z Run->Splits())'); check((fin.match(/RecordSplits\(\)/g) || []).length === 2 && fin.includes('for (double V : Run->Splits())'), 'Finish: rekord splitow w obu galeziach i w rekordy.json z Run->Splits()');
  check(squash(carRaw).includes('for (double V : Run->Splits()) W->WriteValue(V);'), 'ResultJson pisze splits z Run->Splits()');
  console.log('  UWAGA (obserwacja, nie blad testu): gdy jeden krok/klatka dopisze kilka punktow naraz (np. wjazd za kilka progow po powrocie z off), Tick wola ShowCheckpoint tylko dla ostatniego: wczesniejsze nie dostaja delty ani toastu; dzwiek jest jeden.');
}
console.log('[zrodla] wersja (informacyjnie)');
const ini = src('Config/DefaultGame.ini'); check(/ProjectVersion=0\.5\.2/.test(ini), 'DefaultGame.ini nie ma 0.5.2'); check(/0\.5\.2-beta/.test(src('Tools/package-wydanie.cmd')), 'package-wydanie.cmd nie ma 0.5.2');
console.log(`\n${fail ? 'BLEDY' : 'OK'}: ${pass} sprawdzen OK, ${fail} bledow`); process.exit(fail ? 1 : 0);
