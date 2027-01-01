// Kontrakt źródeł 0.5.2: czy kod C++ i JS nadal robią to, co zakłada model w profile-model.mjs / harness.mjs.
// Silnik UE5.8 jest niedostępny, więc to sprawdzenie tekstowe (nie kompilacja). Gdy ktoś zmieni logikę zapisu w C++, test ma pęknąć i przypomnieć o modelu.
import { test, describe } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { ROOT, startSession } from './harness.mjs';

const rd = (...p) => fs.readFileSync(path.join(ROOT, ...p), 'utf8').replace(/\r\n/g, '\n');
const menuCpp = rd('Source', 'DriftApex', 'DriftMenu.cpp'), menuH = rd('Source', 'DriftApex', 'DriftMenu.h'), carCpp = rd('Source', 'DriftApex', 'DriftCar.cpp');
const menuJs = rd('Web', 'menu.js'), bundle = rd('Content', 'Web', 'menu.html');
const count = (text, re) => (text.match(re) || []).length;
const fn = (text, startRe, endRe) => { const a = text.search(startRe); assert.ok(a >= 0, `nie znaleziono ${startRe}`); const rest = text.slice(a); const b = rest.slice(1).search(endRe); return b < 0 ? rest : rest.slice(0, b + 1); };

describe('DriftMenu.cpp: Save', () => {
  const save = fn(menuCpp, /^bool UDriftMenu::Save\(/m, /^bool UDriftMenu::WindowCloseRequested/m);

  test('zapis idzie przez plik tymczasowy z GUID, Flush(true) i podmianę z WRITE_THROUGH', () => {
    assert.match(save, /FGuid::NewGuid\(\)/); assert.match(save, /TEXT\("\.tmp"\)/);
    assert.match(save, /Flush\(true\)/); assert.match(save, /MOVEFILE_WRITE_THROUGH/);
    assert.match(save, /MoveFileExW\(\*Temp, \*Target, Flags\)/);
  });
  test('MOVEFILE_REPLACE_EXISTING tylko, gdy profil był wczytany z dysku (bReplace); pierwszy zapis nie nadpisuje', () => {
    assert.match(save, /bReplace = ProfileOnDisk\.IsSet\(\)/);
    assert.match(save, /MOVEFILE_WRITE_THROUGH \| \(bReplace \? MOVEFILE_REPLACE_EXISTING : 0\)/);
    assert.match(save, /Files\.Move\(\*Target, \*Temp, false\)/, 'wariant nie-Windows bez podmiany');
  });
  test('przed podmianą porównuje plik z tym, co wczytano (nowszy zapis innej sesji)', () => {
    assert.match(save, /Current\.Equals\(ProfileOnDisk\.GetValue\(\), ESearchCase::CaseSensitive\)/);
    assert.match(save, /Profil zmienił się poza grą/);
  });
  test('mutex zapisu jest osobny dla każdego pliku profilu (CRC ścieżki), z oczekiwaniem 100 ms', () => {
    assert.match(save, /FString::Printf\(TEXT\("Local\\\\DriftApexProfileSave-%08x"\), FCrc::StrCrc32\(\*Target\.ToLower\(\)\)\)/);
    assert.match(save, /CreateMutexW\(nullptr, false, \*MutexName\)/);
    assert.match(save, /WaitForSingleObject\(Mutex, 100\)/);
  });
  test('walidacja przed zapisem i blokada po uszkodzonym profilu', () => {
    assert.match(save, /Target\.IsEmpty\(\) \|\| bProfileBlocked \|\| !IsProfile\(Json\)\) return false/);
  });
  test('po błędzie usuwa plik tymczasowy, a ProfileOnDisk ustawia tylko po sukcesie', () => {
    assert.match(save, /if \(bSaved\) ProfileOnDisk = Json;/);
    assert.match(save, /Files\.Delete\(\*Temp, false, false, true\)/);
  });
  test('docelowy plik nigdy nie jest otwierany do zapisu bezpośrednio', () => {
    assert.doesNotMatch(save, /OpenWrite\(\*Target\)/); assert.doesNotMatch(save, /SaveStringToFile\(Json, \*Target/);
  });
  test('Save, LeaveSaved i CancelLeave mają w API strony identyfikator żądania i zwracają bool tam, gdzie strona czeka na odpowiedź', () => {
    assert.match(menuH, /UFUNCTION\(\) bool Save\(const FString& Json\)/);
    assert.match(menuH, /UFUNCTION\(\) bool LeaveSaved\(const FString& Request, const FString& Json\)/);
    assert.match(menuH, /UFUNCTION\(\) void CancelLeave\(const FString& Request\)/);
    assert.match(menuH, /UFUNCTION\(\) void Leave\(bool bExit\)/);
  });
});

describe('DriftMenu.cpp: wczytanie, uszkodzony JSON, migracja, próby', () => {
  const load = fn(menuCpp, /^FString UDriftMenu::LoadProfile\(/m, /^void UDriftMenu::Initialize/m);
  const isProfile = fn(menuCpp, /^static bool IsProfile\(/m, /^\/\/ Klucz liczbowy/m);
  const profile = fn(menuCpp, /^FString UDriftMenu::Profile\(\) const/m, /^static bool IsProfile/m);
  const releases = fn(menuCpp, /^\/\/ Klucz liczbowy/m, /^FString UDriftMenu::LoadProfile\(/m);

  test('profil gracza leży w katalogu użytkownika (UserSettingsDir), nie obok gry', () => {
    assert.match(profile, /FPlatformProcess::UserSettingsDir\(\)/); assert.match(profile, /DriftApex\/Saved\/profil\.json/);
    assert.match(profile, /if \(Local\.IsEmpty\(\)\) return FString\(\);/, 'brak katalogu: pusta ścieżka = blokada');
  });
  test('próba menu ma własny katalog Saved/MenuTrials/<guid>, chyba że podano -UserDir', () => {
    assert.match(profile, /if \(bTrial\)/); assert.match(profile, /TEXT\("MenuTrials"\) \/ TrialId\.ToString\(EGuidFormats::Digits\)/);
    assert.match(profile, /FParse::Value\(FCommandLine::Get\(\), TEXT\("UserDir="\), UserDir, false\) \|\| UserDir\.IsEmpty\(\)/);
    assert.match(profile, /TEXT\("proba\.json"\)/);
    assert.match(menuCpp, /if \(bTrial\) TrialId = FGuid::NewGuid\(\);/);
  });
  test('próba jest "świeża" tylko przy pierwszym starcie (po przeładowaniu strony czyta własny zapis) i nigdy nie migruje', () => {
    assert.match(load, /bFreshTrial = bTrial && !bBooted && !FParse::Param\(FCommandLine::Get\(\), TEXT\("DriftKeep"\)\)/);
    const iTrial = load.indexOf('if (bTrial) return FString();'), iLegacy = load.indexOf('TArray<FString> LegacyPaths');
    assert.ok(iTrial > 0 && iLegacy > iTrial, 'próba kończy przed listą starych zapisów');
  });
  test('wczytanie zeruje stan (przeładowanie strony widzi poprawiony plik)', () => {
    assert.match(load, /ProfileOnDisk\.Reset\(\);\s*ProfileWarningPath\.Reset\(\);\s*bProfileBlocked = bProfileWarning = false;/);
  });
  test('stare miejsca: ProjectSavedDir, potem ProjectDir/Saved, dopiero potem starsze paczki; własna ścieżka pomijana', () => {
    assert.match(load, /LegacyPaths = \{FPaths::ProjectSavedDir\(\) \/ TEXT\("profil\.json"\), ProjectDir \/ TEXT\("Saved\/profil\.json"\)\};\s*AddPreviousReleaseProfiles\(ProjectDir, LegacyPaths\);/);
    assert.match(load, /FPaths::IsSamePath\(Legacy, Target\) \|\| !Exists\(Legacy\)/);
  });
  test('zapis użytkownika ma pierwszeństwo przed każdym starszym; ReadTarget, gdy cel istnieje albo pojawił się w trakcie migracji', () => {
    const iTarget = load.indexOf('if (Exists(Target)) return ReadTarget();'), iLegacy = load.indexOf('for (const FString& Legacy');
    assert.ok(iTarget > 0 && iLegacy > iTarget);
    assert.match(load, /if \(!SaveProfile\(Text\)\)\s*\{[^}]*if \(Exists\(Target\)\) return ReadTarget\(\);/s);
  });
  test('uszkodzony plik jest zachowany: brak przenoszenia/kasowania, tylko blokada zapisu', () => {
    assert.doesNotMatch(menuCpp, /profil-uszkodzony/); assert.doesNotMatch(load, /Files\.(Move|Delete)\(/);
    assert.match(load, /Plik został zachowany/);
    assert.match(load, /ProfileWarningPath = Target;\s*bProfileWarning = bProfileBlocked = true;/, 'uszkodzony cel: blokada i ścieżka');
  });
  test('uszkodzony starszy plik jest pomijany: blokada dopiero, gdy żaden starszy nie jest czytelny; ostrzeżenie wskazuje pierwszy uszkodzony', () => {
    assert.match(load, /if \(!Read\(Legacy, Text\)\)\s*\{\s*if \(FirstUnreadable\.IsEmpty\(\)\) FirstUnreadable = Legacy;\s*continue;/);
    assert.match(load, /ProfileWarningPath = FirstUnreadable;\s*bProfileWarning = bProfileBlocked = !FirstUnreadable\.IsEmpty\(\);\s*return FString\(\);/);
  });
  test('nieudana kopia = ostrzeżenie ze ścieżką oryginału, profil zostaje w sesji', () => {
    assert.match(load, /bProfileWarning = true;\s*ProfileWarningPath = Legacy;/); assert.match(load, /return Text;\s*\}\s*ProfileWarningPath = FirstUnreadable/);
  });
  test('próba menu nie kasuje pliku przy starcie (Initialize)', () => {
    assert.doesNotMatch(fn(menuCpp, /^void UDriftMenu::Initialize/m, /^void UDriftMenu::Deinitialize|^void UDriftMenu::Open/m), /Delete\(\*Profile\(\)/);
  });
  test('IsProfile wymaga dokładnie tego, co zakłada model: credits, car, owned (niepusta lista tekstów), obiekty opcjonalne', () => {
    assert.match(isProfile, /HasTypedField<EJson::Number>\(TEXT\("credits"\)\)/);
    assert.match(isProfile, /HasTypedField<EJson::String>\(TEXT\("car"\)\)/);
    assert.match(isProfile, /TryGetArrayField\(TEXT\("owned"\), Owned\)[^;]*IsEmpty\(\)/s);
    assert.match(isProfile, /Car->Type != EJson::String/);
    assert.match(isProfile, /TEXT\("records"\), TEXT\("medals"\), TEXT\("settings"\), TEXT\("tunes"\)/);
  });
  test('wersje starszych paczek: 2–3 człony, cyfry, ≤5 znaków, ≤ MAX_uint16, brak patcha = 0; tylko starsze od bieżącej', () => {
    assert.match(releases, /Parts\.Num\(\) < 2 \|\| Parts\.Num\(\) > 3/); assert.match(releases, /ParseIntoArray\(Parts, TEXT\("\."\), false\)/, 'puste człony nie są pomijane');
    assert.match(releases, /Part\.IsEmpty\(\) \|\| Part\.Len\(\) > 5/); assert.match(releases, /Digit < '0' \|\| Digit > '9'/); assert.match(releases, /Number > MAX_uint16/);
    assert.match(releases, /Key = \(Key << 16\) \| static_cast<uint64>\(Number\)/); assert.match(releases, /Parts\.Num\(\) == 2 \? Key << 16 : Key/);
    assert.match(releases, /Older\.GetValue\(\) >= Current\.GetValue\(\)\) continue;/);
    assert.match(releases, /TEXT\("DRIFT-APEX-"\)/); assert.match(releases, /TEXT\("-beta"\)/);
    assert.match(releases, /TEXT\("ProjectVersion"\), Version, GGameIni/);
  });
  test('kolejność starszych paczek: wersja malejąco, nowszy plik, ścieżka; własna paczka pominięta; tylko sąsiednie katalogi', () => {
    assert.match(releases, /if \(A\.Version != B\.Version\) return A\.Version > B\.Version;\s*if \(A\.Modified != B\.Modified\) return A\.Modified > B\.Modified;\s*return A\.Path < B\.Path;/);
    assert.match(releases, /FPaths::IsSamePath\(Package, Install\)\) continue;/);
    assert.match(releases, /FindFiles\(Dirs, \*\(Parent \/ \(Prefix \+ TEXT\("\*"\) \+ Suffix\)\), false, true\)/, 'tylko katalogi, bez rekurencji');
    assert.match(releases, /Package \/ TEXT\("DriftApex\/Saved\/profil\.json"\)|Parent \/ Dir;[\s\S]*DriftApex\/Saved\/profil\.json/);
  });
  test('ostrzeżenie startowe idzie na stronę jako profileWarning/profilePath (oba teksty zgodne z tym, co testuje strona)', () => {
    assert.match(menuCpp, /Nie można odczytać profilu\. Plik zachowano, zapis jest zablokowany\./);
    assert.match(menuCpp, /Nie udało się przenieść profilu\. Oryginał zachowano\./);
    assert.match(menuCpp, /profileWarning:%s,profilePath:%s,/); assert.match(menuCpp, /\*Quote\(Warning\), \*Quote\(ProfileWarningPath\)/);
  });
});

describe('wyjście, restart i nagroda na mecie (silnik)', () => {
  const leaveFn = (name, next) => fn(menuCpp, new RegExp(`^${name}`, 'm'), next);
  test('Leave: żądanie z identyfikatorem i limitem 2,5 s czasu aktywnego, ticker timeoutu, eskalacja do wyjścia z gry, DA.leave tylko gdy strona gotowa', () => {
    const leave = leaveFn('void UDriftMenu::Leave\\(bool bExit\\)', /^void UDriftMenu::ResetLeave/m);
    assert.match(leave, /if \(!bBooted \|\| bLeaveDialog \|\| \(!bExit && !bRace\)\) return;/);
    assert.match(leave, /if \(bLeaving\)\s*\{\s*if \(!bExit \|\| bExitAfterSave\) return;\s*ResetLeave\(true\);\s*\}/);
    assert.match(leave, /LeaveRequest = FGuid::NewGuid\(\)\.ToString\(EGuidFormats::Digits\);/);
    assert.match(leave, /LeaveTickAt = FPlatformTime::Seconds\(\);\s*LeaveWaited = 0;/);
    assert.match(leave, /AddTicker\(FTickerDelegate::CreateUObject\(this, &UDriftMenu::CheckLeaveTimeout\)\)/);
    assert.match(leave, /if \(\(!Car->bPause \|\| bReleaseRenderPause\) && !Car->bTold\)\s*\{\s*CarPausedForLeave = Car;\s*Car->Pause\(true\);/);
    assert.match(leave, /if \(bReady\) Js\(FString::Printf\(TEXT\("DA\.leave\(%s,%s,%s\)"\), \*Quote\(LeaveRequest\), bExit \? TEXT\("true"\) : TEXT\("false"\), \*Live\)\);/);
  });
  test('ResetLeave: zdejmuje ticker i stan, wznawia tylko jazdę wstrzymaną przez Leave', () => {
    const r = leaveFn('void UDriftMenu::ResetLeave\\(bool bResumeCar\\)', /^void UDriftMenu::CancelLeave/m);
    assert.match(r, /FTSTicker::RemoveTicker\(LeaveTick\)/); assert.match(r, /LeaveRequest\.Reset\(\);/); assert.match(r, /LeaveTickAt = LeaveWaited = 0;/);
    assert.match(r, /bLeaving = false;\s*bExitAfterSave = false;/); assert.match(r, /if \(bResumeCar && CarPausedForLeave\.IsValid\(\) && !bPaused\)\s*\{\s*if \(RenderChange\) bReleaseRenderPause = true;\s*else CarPausedForLeave->Pause\(false\);\s*\}\s*CarPausedForLeave\.Reset\(\);/);
  });
  test('CancelLeave: tylko dla bieżącego żądania i poza pytaniem', () => {
    const c = leaveFn('void UDriftMenu::CancelLeave\\(const FString& Request\\)', /^bool UDriftMenu::ConfirmLeaveWithoutSave/m);
    assert.match(c, /if \(!bLeaving \|\| bLeaveDialog \|\| !Request\.Equals\(LeaveRequest, ESearchCase::CaseSensitive\)\) return;\s*ResetLeave\(true\);\s*FinishRenderChange\(\);/);
  });
  test('natywne pytanie: domyślnie Nie (MB_DEFBUTTON2), w trybie bez nadzoru Nie, a w czasie pytania bLeaveDialog blokuje resztę', () => {
    const q = leaveFn('bool UDriftMenu::ConfirmLeaveWithoutSave', /^bool UDriftMenu::CheckLeaveTimeout/m);
    assert.match(q, /TGuardValue<bool> InDialog\(bLeaveDialog, true\)/);
    assert.match(q, /MB_YESNO \| MB_DEFBUTTON2 \| MB_ICONWARNING/); assert.match(q, /== IDYES/);
    assert.match(q, /if \(FApp::IsUnattended\(\) \|\| GIsRunningUnattendedScript\) return false;/);
    assert.match(q, /FMessageDialog::Open\(EAppMsgType::YesNo, EAppReturnType::No, FText::FromString\(Text\)\) == EAppReturnType::Yes/);
    assert.match(q, /const FString Text = T\(Message\);/, 'pytanie jest tłumaczone');
  });
  test('timeout: czeka na zamknięcie pytania; zamykanie gry pyta "Menu nie odpowiada…", w pozostałych przypadkach anuluje i informuje stronę', () => {
    const t = leaveFn('bool UDriftMenu::CheckLeaveTimeout', /^bool UDriftMenu::LeaveSaved/m);
    assert.match(t, /LeaveWaited \+= FMath::Min\(Now - LeaveTickAt, \.25\);\s*LeaveTickAt = Now;\s*if \(bLeaveDialog \|\| LeaveWaited < 2\.5\) return true;/);
    assert.match(t, /bExitAfterSave && ConfirmLeaveWithoutSave\(TEXT\("Menu nie odpowiada\. Czy wyjść bez zapisywania\?"\)\)/);
    assert.match(t, /if \(Request == LeaveRequest\) CompleteLeave\(\);/);
    assert.match(t, /ResetLeave\(true\);\s*if \(bReady\) Js\(FString::Printf\(TEXT\("DA\.leaveCancelled\(%s\)"\), \*Quote\(Request\)\)\);/);
    assert.match(t, /return false;\s*\}\s*$/);
  });
  test('LeaveSaved: odrzuca cudze, spóźnione i trwające-pytanie żądania; zapis, potem ewentualnie pytanie; odmowa = ResetLeave(true)', () => {
    const ls = leaveFn('bool UDriftMenu::LeaveSaved', /^void UDriftMenu::CompleteLeave/m);
    assert.match(ls, /if \(!bLeaving \|\| bLeaveDialog \|\| !Request\.Equals\(LeaveRequest, ESearchCase::CaseSensitive\)\) return false;/);
    assert.doesNotMatch(ls, /FPlatformTime/, 'o spóźnieniu decyduje tylko licznik czasu aktywnego w CheckLeaveTimeout');
    assert.match(ls, /Save\(Json\) \|\| ConfirmLeaveWithoutSave\(TEXT\("Nie udało się zapisać profilu\. Czy wyjść bez zapisywania\?"\)\)/);
    assert.match(ls, /if \(!Request\.Equals\(LeaveRequest, ESearchCase::CaseSensitive\)\) return false;/);
    assert.match(ls, /if \(bProceed\) CompleteLeave\(\);\s*else\s*\{\s*ResetLeave\(true\);\s*FinishRenderChange\(\);\s*\}\s*return bProceed;/);
    assert.ok(ls.indexOf('Save(Json)') < ls.indexOf('CompleteLeave'));
  });
  test('CompleteLeave: wyjście z gry (RequestExit) albo powrót do garażu; jedyne RequestExit w menu', () => {
    const c = leaveFn('void UDriftMenu::CompleteLeave', /^void UDriftMenu::Strings/m);
    assert.match(c, /const bool bExit = bExitAfterSave;\s*ResetLeave\(false\);\s*AfterRender = EAfterRender::None;\s*bReleaseRenderPause = bPtFallbackRestartNotice = false;\s*if \(bExit\) FPlatformMisc::RequestExit\(false\);/);
    assert.match(c, /bRace = false;\s*bPaused = false;/); assert.match(c, /TravelIn = \.25;/);
    assert.equal(count(menuCpp, /RequestExit\(/g), 1, 'jedyne wyjście z gry idzie przez CompleteLeave');
  });
  test('przeładowanie strony: PageLoading odcina Js, Ready zeruje wychodzenie i przejazd', () => {
    assert.match(menuCpp, /void UDriftMenu::PageLoading\(\)\s*\{\s*bReady = false;\s*\}/);
    assert.match(menuCpp, /if \(bBooted\)\s*\{\s*ResetLeave\(true\);[\s\S]*?if \(bRace\)\s*\{\s*bRace = bScene = bPaused = false;\s*if \(Car\.IsValid\(\)\) Car->Pause\(true\);/);
    assert.match(menuCpp, /OnLoadStarted_UObject\(this, &UDriftMenu::PageLoading\)/);
    assert.match(menuCpp, /else if \(!bBooted\) Late\.Add\(Code\);/, 'po starcie wywołania na niegotową stronę przepadają, nie czekają w kolejce');
  });
  test('Deinitialize sprząta wychodzenie bez wznawiania jazdy', () => { assert.match(fn(menuCpp, /^void UDriftMenu::Deinitialize/m, /^void UDriftMenu::Open/m), /ResetLeave\(false\);/); });
  test('strona: DA.leave(request, exit, live), odpowiedź tylko dla bieżącego żądania, CancelLeave z identyfikatorem tylko przy wyjątku, leaveCancelled', () => {
    assert.match(menuJs, /async leave\(request, exit, live\) \{\s*this\.leaving = request;/);
    assert.match(menuJs, /await call\('LeaveSaved', request, JSON\.stringify\(draft\)\)/);
    assert.match(menuJs, /if \(this\.leaving !== request\) return;/);
    assert.match(menuJs, /if \(typeof proceed !== 'boolean'\) throw new Error/);
    assert.match(menuJs, /if \(this\.leaving === request\) \{\s*Promise\.resolve\(call\('CancelLeave', request\)\)/);
    assert.match(menuJs, /leaveCancelled\(request\) \{\s*if \(this\.leaving === request\) this\.leaving = null;/);
    assert.match(menuJs, /\} finally \{\s*this\.leaveCancelled\(request\);/);
    assert.ok(bundle.includes('CancelLeave') && bundle.includes('leaveCancelled'));
  });
  test('zamknięcie okna jest przechwycone; polecenie próby "koniec" idzie przez Leave(true)', () => {
    assert.match(menuCpp, /OnWindowCloseRequested\(\)\.BindUObject\(this, &UDriftMenu::WindowCloseRequested\)/);
    assert.match(menuCpp, /Q == TEXT\("koniec"\)\) Leave\(true\)/);
    assert.doesNotMatch(menuH, /void Exit\(\)/);
  });
  test('Restart i Pause są ignorowane w czasie wychodzenia', () => {
    assert.match(menuCpp, /void UDriftMenu::Restart\(\)\s*\{\s*if \(!bRace \|\| !bScene\) return;\s*if \(RenderChange \|\| bLeaving\) \{ AfterRender = EAfterRender::Restart; return; \}/);
    assert.match(menuCpp, /void UDriftMenu::Resume\(\)\s*\{\s*if \(!bRace \|\| !bScene\) return;\s*if \(RenderChange \|\| bLeaving\)/);
    assert.match(menuCpp, /void UDriftMenu::Pause\(\) \{ if \(bLeaving \|\|/);
  });
  test('silnik: wynik idzie do strony na mecie raz (CommitResult w Finish), ekran wyników bez wyniku, ResetRun przy restarcie', () => {
    assert.equal(count(carCpp, /M->CommitResult\(/g), 1);
    assert.equal(count(carCpp, /M->Finish\(\)/g), 1);
    assert.equal(count(carCpp, /M->Finish\(ResultJson/g), 0, 'stare Finish(wynik) usunięte');
    assert.equal(count(carCpp, /M->ResetRun\(\)/g), 1);
    assert.match(carCpp, /if \(Run->finished && !Run->done\) \{ Finish\(\); if \(!bMenu\) \{ Again\(\); bSnap = true; \} else Run->done = true; \}/, 'Finish() tylko dopóki !Run->done');
    assert.match(carCpp, /Countdown\(\); if \(UDriftMenu\* M = UDriftMenu::Get\(this\)\) M->ResetRun\(\); \}/, 'Again() kończy się ResetRun');
    const fin = fn(carCpp, /^void ADriftCar::Finish\(\)/m, /^\S.*\n/m);
    assert.match(carCpp, /if \(bMenu\)\s*\{\s*if \(bNew\)\s*\{[^}]*Best = std::round\(Score\);/s, 'rekord w pamięci silnika odświeżany od razu');
    assert.ok(fin.length > 0);
  });
  test('Js: CommitResult / Finish / ResetRun wołają właściwe metody strony', () => {
    assert.match(menuCpp, /DA\.commitResult\(%s\)/); assert.match(menuCpp, /Js\(TEXT\("DA\.finish\(\)"\)\)/); assert.match(menuCpp, /Js\(TEXT\("DA\.resetRun\(\)"\)\)/);
  });
});

describe('strona JS: kontrakt z silnikiem', () => {
  test('wszystkie call(...) strony mają odpowiadający UFUNCTION w DriftMenu.h', () => {
    const called = new Set([...menuJs.matchAll(/call\('([A-Za-z]+)'/g)].map((m) => m[1]));
    assert.ok(called.size >= 10);
    for (const f of called) assert.match(menuH, new RegExp(`UFUNCTION\\(\\)[^;]*\\b${f}\\(`), `brak UFUNCTION ${f}`);
    assert.ok(!called.has('Exit') && !called.has('Quit'), 'stare Exit/Quit nie są już wołane');
  });
  test('wszystkie DA.xxx wołane z C++ istnieją na stronie (prawdziwy kod z paczki)', () => {
    const names = new Set([...menuCpp.matchAll(/DA\.([A-Za-z_]+)\(/g)].map((m) => m[1]));
    const s = startSession(); try { for (const n of names) assert.equal(typeof s.DA[n], 'function', `DA.${n} nie istnieje w paczce menu`); } finally { s.cleanup(); }
    assert.ok(names.has('leave') && names.has('commitResult') && names.has('resetRun') && names.has('finish'));
  });
  test('menu.js: zapis czekany (await), wyjście przez Leave/LeaveSaved, bez starego Quit/Exit', () => {
    assert.match(menuJs, /saved = await call\('Save', json\) === true;/); assert.match(menuJs, /await call\('LeaveSaved'/);
    assert.match(menuJs, /const attempt = \+\+this\.saveAttempt, result = this\.result;/);
    assert.match(menuJs, /if \(attempt !== this\.saveAttempt\) return;/);
    assert.match(menuJs, /result\.saveFailed = !saved;\s*this\.ui\.updateResultSaveWarning\(\);/);
    assert.match(menuJs, /quit: \(\) => call\('Leave', true\)/);
  });
  test('paczka Content/Web/menu.html jest świeża względem Web/*.js i zawiera nowy kod', () => {
    for (const k of ['LeaveSaved', 'commitResult', 'resetRun', 'persistNow', 'profileError', '0.5.2 beta']) assert.ok(bundle.includes(k), `paczka nie zawiera "${k}": uruchom Tools/menu.mjs`);
    const t = (...p) => fs.statSync(path.join(ROOT, ...p)).mtimeMs;
    const newest = Math.max(t('Web', 'menu.js'), t('Web', 'screens.js'), t('Web', 'strings.js'), t('Web', 'menu.css'));
    assert.ok(t('Content', 'Web', 'menu.html') >= newest - 1, 'Content/Web/menu.html starsza niż źródła w Web/: zbuduj ponownie Tools/menu.mjs');
  });
});

describe('Web/screens.js: ostrzeżenia o profilu', () => {
  const screens = rd('Web', 'screens.js');
  test('tekst i ścieżka trafiają do DOM przez textContent, nie przez HTML', () => {
    assert.match(screens, /notice\.textContent = T\(profileWarning\);/); assert.match(screens, /path\.textContent = profilePath;/);
    assert.doesNotMatch(screens, /\$\{profileWarning\}|\$\{profilePath\}/, 'dane profilu nie są wstawiane do szablonu HTML');
    assert.match(screens, /dir="ltr"/, 'ścieżka zawsze od lewej do prawej, także w językach RTL');
  });
  test('ekran wyniku ma ostrzeżenie o zapisie (ukryte domyślnie) i odświeżanie bez toasta', () => {
    assert.match(screens, /<div class="profile-warning" role="alert" hidden><\/div>/);
    assert.match(screens, /notice\.hidden = !this\.app\.result\?\.saveFailed;/);
    assert.match(screens, /updateResultSaveWarning\(s = this\.screens\.result\)/);
    for (const k of ['profile-warning', 'updateResultSaveWarning', 'profileWarning']) assert.ok(bundle.includes(k), `paczka bez "${k}"`);
  });
});

describe('numer wersji 0.5.2', () => {
  test('DefaultGame.ini, screens.js i skrypt wydania mówią to samo', () => {
    assert.match(rd('Config', 'DefaultGame.ini'), /^ProjectVersion=0\.5\.2$/m);
    assert.match(rd('Web', 'screens.js'), /const WERSJA = '0\.5\.2 beta';/);
    assert.match(rd('Tools', 'package-wydanie.cmd'), /DRIFT-APEX-0\.5\.2-beta/);
  });
});
