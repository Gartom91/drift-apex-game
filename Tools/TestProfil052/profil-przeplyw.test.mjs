// Testy przepływu profilu 0.5.2 na prawdziwym kodzie menu (Content/Web/menu.html) z modelem silnika.
// Uruchomienie: node --test Tools/TestProfil052/   (z folderu UE5/DriftApex)
import { test, describe, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { startSession, beginRace, result, tick, toasts } from './harness.mjs';
import { isProfile } from './profile-model.mjs';

const ERR = 'Nie udało się zapisać profilu.';
const sessions = [];
const open = (o) => { const s = startSession(o); sessions.push(s); return s; };
afterEach(() => { while (sessions.length) sessions.pop().cleanup(); });
const saves = (s) => s.engine.count('Save');
const startPayloads = (s) => s.engine.calls.filter((c) => c[0] === 'Start').map((c) => JSON.parse(c[1]));

describe('nagroda na mecie: dokładnie raz', () => {
  test('meta płaci raz i zapisuje od razu, przed ekranem wyników', async () => {
    const s = open(); beginRace(s, { mode: 'time' });
    const before = s.DA.save.credits;
    s.engine.crossFinish(result());
    await tick();
    const paid = s.DA.save.credits - before;
    assert.ok(paid > 0, 'nagroda dodatnia');
    assert.equal(s.DA.result.rewards.cr, paid, 'kredyty = nagroda z ekranu wyniku');
    assert.equal(s.diskJson().credits, before + paid, 'na dysku już przed ekranem wyników');
    assert.equal(saves(s), 1, 'jeden Save, bez czekania na opóźniony zapis');
    assert.equal(s.clock.pending, 0, 'brak zaległego opóźnionego zapisu');
    assert.ok(!s.ui.calls.some((c) => c[0] === 'show' && c[1] === 'result'), 'ekran wyników jeszcze się nie pokazał');
    s.engine.carTick(1.6); // po 1,5 s silnik woła Finish()
    assert.ok(s.ui.calls.some((c) => c[0] === 'show' && c[1] === 'result'), 'ekran wyników pokazany');
    assert.equal(s.DA.save.credits, before + paid, 'ekran wyników nie płaci drugi raz');
    assert.equal(saves(s), 1);
  });

  test('powtórzone CommitResult i Finish nie dopłacają', async () => {
    const s = open(); beginRace(s);
    const before = s.DA.save.credits;
    s.engine.crossFinish(result()); await tick();
    const after = s.DA.save.credits;
    s.DA.commitResult(result({ score: 20000 })); s.engine.crossFinish(result({ score: 20000 }));
    s.engine.carTick(2); s.DA.finish(); s.DA.finish(); await tick();
    assert.equal(s.DA.save.credits, after);
    assert.ok(after > before);
    assert.equal(s.engine.car.commits, 1, 'model Tick: Finish() tylko raz na przejazd');
    assert.equal(saves(s), 1);
    assert.equal(s.ui.calls.filter((c) => c[0] === 'show' && c[1] === 'result').length, 1, 'ekran wyników raz');
  });

  test('finish() bez wyniku (spóźniony komunikat) nic nie robi', () => {
    const s = open(); beginRace(s);
    s.DA.finish();
    assert.equal(s.DA.race.phase, 'run');
    assert.ok(!s.ui.calls.some((c) => c[0] === 'show' && c[1] === 'result'));
  });

  test('wyjście z gry po mecie, przed ekranem wyników: zapis raz, bez podwójnej nagrody', async () => {
    const s = open(); beginRace(s);
    const before = s.DA.save.credits;
    s.engine.crossFinish(result()); await tick();
    const paid = s.DA.save.credits - before;
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, true);
    assert.equal(s.diskJson().credits, before + paid);
    assert.equal(s.DA.save.credits, before + paid);
  });

  test('wyjście do menu po mecie, przed ekranem wyników: nagroda raz, późny Finish ignorowany', async () => {
    const s = open(); beginRace(s);
    const before = s.DA.save.credits;
    s.engine.crossFinish(result()); await tick();
    const paid = s.DA.save.credits - before;
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    assert.equal(s.DA.race, null);
    assert.equal(s.DA.save.credits, before + paid);
    assert.equal(s.diskJson().credits, before + paid);
    s.engine.carTick(2); s.DA.finish(); s.DA.commitResult(result({ score: 30000 })); await tick();
    assert.equal(s.DA.save.credits, before + paid, 'spóźnione wywołania po wyjściu nic nie dodają');
    assert.ok(!s.ui.calls.some((c) => c[0] === 'show' && c[1] === 'result'));
  });

  test('restart przed ekranem wyników: stary Finish nie wraca, drugi przejazd płaci osobno raz', async () => {
    const s = open(); beginRace(s);
    const c0 = s.DA.save.credits;
    s.engine.crossFinish(result({ score: 9000, time: 61.5 })); await tick();
    const c1 = s.DA.save.credits;
    s.DA.restart(); await tick();
    assert.equal(s.DA.race.result, null, 'wynik zerowany po restarcie');
    assert.equal(s.DA.race.phase, 'run');
    assert.equal(s.DA.result, null);
    s.engine.carTick(5); s.DA.finish();
    assert.ok(!s.ui.calls.some((c) => c[0] === 'show' && c[1] === 'result'), 'brak ekranu wyników ze starego przejazdu');
    assert.equal(s.DA.save.credits, c1);
    s.engine.crossFinish(result({ score: 9000, time: 60 })); await tick();
    const c2 = s.DA.save.credits;
    assert.ok(c2 > c1 && c1 > c0);
    s.engine.carTick(1.6);
    assert.equal(s.DA.save.credits, c2);
    assert.equal(saves(s), 2, 'po jednym zapisie na przejazd');
    assert.equal(s.diskJson().credits, c2);
  });

  test('restart z ekranu wyników: kolejny przejazd znów pokazuje wyniki', async () => {
    const s = open(); beginRace(s);
    s.engine.crossFinish(result()); s.engine.carTick(1.6); await tick();
    assert.equal(s.DA.race.phase, 'done');
    s.DA.restart(); await tick();
    assert.equal(s.DA.race.phase, 'run');
    s.engine.crossFinish(result({ time: 59 })); s.engine.carTick(1.6); await tick();
    assert.equal(s.ui.calls.filter((c) => c[0] === 'show' && c[1] === 'result').length, 2);
    assert.equal(s.DA.race.phase, 'done');
  });

  test('restart jest ignorowany, gdy trwa wyjście', async () => {
    const s = open(); beginRace(s);
    s.engine.windowCloseRequested(); // DA.leaving = identyfikator żądania do czasu rozstrzygnięcia
    assert.equal(s.DA.leaving, s.engine.requests.at(-1), 'strona trzyma identyfikator bieżącego żądania');
    const n = s.engine.count('Restart');
    s.DA.restart(); s.DA.resume(); s.DA.quit('main');
    assert.equal(s.engine.count('Restart'), n);
    assert.equal(s.engine.count('Resume'), 0);
    await Promise.all(s.engine.pending);
  });

  test('wydarzenie: medal i bonus tylko raz, kolejny gorszy przejazd nic nie dodaje', async () => {
    const s = open(); const e = s.DA.EVENTS[0];
    beginRace(s, { mode: e.mode, track: e.track, event: e });
    s.engine.crossFinish(result({ score: e.m[0] + 100, finished: true })); await tick();
    const c1 = s.DA.save.credits; const medal = s.DA.save.medals[e.id];
    assert.ok(medal >= 1, 'medal przyznany');
    s.DA.restart(); s.engine.crossFinish(result({ score: e.m[0] + 100, finished: true })); await tick();
    const gain2 = s.DA.save.credits - c1;
    assert.ok(gain2 < e.cr, 'bonus za medal (e.cr) nie wraca przy tym samym medalu');
    assert.equal(s.DA.save.medals[e.id], medal);
  });
});

describe('aktualne rekordy', () => {
  test('rekord czasu: lepszy zastępuje, gorszy i nieukończony nie', async () => {
    const s = open(); beginRace(s, { mode: 'time' });
    s.engine.crossFinish(result({ time: 62, score: 5000, best: 1000 })); await tick();
    const rec = () => s.DA.record('akiyama', 'time');
    assert.equal(rec().time, 62);
    s.DA.restart(); s.engine.crossFinish(result({ time: 70, score: 9999, best: 2000 })); await tick();
    assert.equal(rec().time, 62, 'wolniejszy nie zastępuje');
    assert.equal(rec().best, 2000, 'best rośnie niezależnie od rekordu');
    s.DA.restart(); s.engine.crossFinish(result({ time: 50, finished: false, score: 100, best: 0 })); await tick();
    assert.equal(rec().time, 62, 'nieukończony nie jest rekordem');
    s.DA.restart(); s.engine.crossFinish(result({ time: 58.25, score: 7000, best: 500 })); await tick();
    assert.equal(rec().time, 58.25);
    assert.equal(rec().best, 2000, 'best nie maleje');
    assert.equal(JSON.stringify(s.diskJson().records['akiyama:time']), JSON.stringify(rec()), 'rekord z pamięci = rekord na dysku');
  });

  test('uszkodzony rekord bez czasu (0) jest zastępowany pierwszym ukończonym przejazdem', async () => {
    const s = open(); const base = s.DA.save;
    base.records['akiyama:time'] = { score: 1, best: 1, time: 0, car: 's13x', level: 1 };
    beginRace(s, { mode: 'time' });
    s.engine.crossFinish(result({ time: 90 })); await tick();
    assert.equal(s.DA.record('akiyama', 'time').time, 90);
  });

  test('rekord punktowy (jazda dowolna): wyższy wynik zastępuje, niższy tylko podnosi best', async () => {
    const s = open(); beginRace(s, { mode: 'free' });
    s.engine.crossFinish(result({ finished: false, score: 4000, best: 100 })); await tick();
    s.DA.restart(); s.engine.crossFinish(result({ finished: false, score: 1000, best: 900 })); await tick();
    const r = s.DA.record('akiyama', 'free');
    assert.equal(r.score, 4000); assert.equal(r.best, 900);
  });

  test('nowy rekord trafia do następnego startu trasy', async () => {
    const s = open(); beginRace(s, { mode: 'time' });
    s.engine.crossFinish(result({ time: 61.5 })); await tick();
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    s.engine.sceneReady();
    beginRace(s, { mode: 'time' });
    const p = startPayloads(s).at(-1);
    assert.equal(p.record.time, 61.5, 'Start dostaje świeży rekord');
    assert.equal(p.record.score, 9000);
  });
});

describe('natychmiastowy zapis', () => {
  test('commitResult zapisuje bez 120 ms opóźnienia i czyści zaległy zapis', async () => {
    const s = open(); beginRace(s); // start() planuje opóźniony zapis ustawień trasy
    assert.equal(s.clock.pending, 1);
    s.engine.crossFinish(result());
    assert.equal(saves(s), 1);
    assert.equal(s.clock.pending, 0);
    await s.clock.advance(1000);
    assert.equal(saves(s), 1, 'czas nic już nie zapisuje');
  });

  test('zwykła zmiana ustawień nadal zapisuje z opóźnieniem 120 ms', async () => {
    const s = open();
    s.DA.changed({ cam: 2 });
    assert.equal(saves(s), 0);
    await s.clock.advance(119); assert.equal(saves(s), 0);
    await s.clock.advance(2); assert.equal(saves(s), 1);
    assert.equal(s.diskJson().settings.cam, 2);
  });

  test('bez silnika (podgląd w przeglądarce) nie ma błędu ani komunikatu', async () => {
    const s = open(); s.win.ue = undefined; beginRace(s);
    s.DA.commitResult(result()); await tick();
    assert.deepEqual(toasts(s.ui), []);
    assert.ok(s.win.localStorage.getItem('drift-apex-v1'), 'kopia robocza w localStorage');
  });
});

describe('jazda dowolna: brak nieaktualnego snapshotu po restarcie', () => {
  const quitWith = async (s, live) => { s.engine.car.liveFree = live; s.DA.quit('main'); await Promise.all(s.engine.pending); };

  test('wyjście bierze wynik bieżącego przejazdu z silnika, a nie sprzed restartu', async () => {
    const A = open(); beginRace(A, { mode: 'free' });
    const a0 = A.DA.save.credits;
    A.engine.car.liveFree = result({ finished: false, score: 5000, best: 200 }); // stary przejazd
    A.DA.restart(); await tick();                                                   // restart: ResetRun, nowy przejazd
    await quitWith(A, result({ finished: false, score: 100, best: 50 }));
    const B = open(); beginRace(B, { mode: 'free' });
    const b0 = B.DA.save.credits;
    await quitWith(B, result({ finished: false, score: 100, best: 50 }));
    assert.equal(A.DA.save.credits - a0, B.DA.save.credits - b0, 'ta sama nagroda jak bez wcześniejszego przejazdu');
    assert.equal(A.DA.save.records['akiyama:free'].score, 100, 'rekord ze 100, nie z 5000');
    assert.equal(A.diskJson().credits, A.DA.save.credits);
  });

  test('wyjście po zakończonym przejeździe nie płaci drugi raz z "live"', async () => {
    const s = open(); beginRace(s, { mode: 'free' });
    const c0 = s.DA.save.credits;
    const fin = result({ finished: false, score: 3000, best: 100 });
    s.engine.crossFinish(fin); await tick();
    const paid = s.DA.save.credits - c0; assert.ok(paid > 0);
    await quitWith(s, fin);
    assert.equal(s.DA.save.credits - c0, paid);
    assert.equal(s.diskJson().credits, c0 + paid);
  });

  test('po restarcie wynik zerowy nie daje nagrody, ale zapis i wyjście działają', async () => {
    const s = open(); beginRace(s, { mode: 'free' });
    const c0 = s.DA.save.credits;
    await quitWith(s, result({ finished: false, score: 0, best: 0 }));
    assert.equal(s.DA.save.credits, c0);
    assert.equal(s.DA.race, null);
    assert.equal(s.engine.travelled, 1);
    assert.ok(!('akiyama:free' in s.DA.save.records));
  });

  test('wyjście z gry (Esc / zamknięcie okna) w jeździe dowolnej zapisuje punkty z live', async () => {
    const s = open(); beginRace(s, { mode: 'free' });
    const c0 = s.DA.save.credits;
    s.engine.car.liveFree = result({ finished: false, score: 4500, best: 10 });
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, true);
    assert.ok(s.diskJson().credits > c0, 'punkty zapisane na dysku');
    assert.equal(s.diskJson().records['akiyama:free'].score, 4500);
  });

  test('nieudany zapis przy wyjściu nie wlicza nagrody do stanu w pamięci (ponowna próba nie dubluje)', async () => {
    const s = open({ dialog: 'No' }); beginRace(s, { mode: 'free' });
    const c0 = s.DA.save.credits;
    s.store.mutexBusy = true; // zapis się nie uda
    s.engine.car.liveFree = result({ finished: false, score: 4500, best: 10 });
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    assert.equal(s.DA.save.credits, c0, 'stan w pamięci bez nagrody z nieudanej próby');
    assert.notEqual(s.DA.race, null, 'gra trwa dalej');
    assert.ok(!s.DA.leaving); assert.equal(s.DA.busy, false);
    s.store.mutexBusy = false;
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    const once = s.DA.save.credits - c0; assert.ok(once > 0);
    const s2 = open(); beginRace(s2, { mode: 'free' }); const d0 = s2.DA.save.credits;
    s2.engine.car.liveFree = result({ finished: false, score: 4500, best: 10 }); s2.DA.quit('main'); await Promise.all(s2.engine.pending);
    assert.equal(once, s2.DA.save.credits - d0, 'nagroda taka sama jak przy pierwszej udanej próbie');
  });
});

describe('odpowiedź na błąd zapisu', () => {
  test('nieudany zapis po mecie: ostrzeżenie na ekranie wyniku zamiast toasta, kredyty w pamięci, następny zapis je czyści', async () => {
    const s = open(); beginRace(s); s.store.mutexBusy = true;
    const c0 = s.DA.save.credits;
    s.engine.crossFinish(result()); await tick();
    assert.equal(s.DA.result.saveFailed, true);
    assert.deepEqual(toasts(s.ui), [], 'przy wyniku na ekranie nie ma toasta');
    assert.ok(s.ui.calls.some((c) => c[0] === 'updateResultSaveWarning'), 'ekran wyniku odświeżony');
    assert.ok(s.DA.save.credits > c0, 'pamięć trzyma nagrodę');
    assert.equal(fs.existsSync(s.file), false, 'profilu jeszcze nie ma na dysku');
    s.store.mutexBusy = false;
    s.DA.changed({ cam: 3 }); await s.clock.advance(130);   // retry przy następnej zmianie
    assert.equal(s.DA.result.saveFailed, false, 'udany zapis zdejmuje ostrzeżenie');
    assert.equal(s.diskJson().credits, s.DA.save.credits, 'dysk dogonił pamięć');
    assert.equal(s.diskJson().settings.cam, 3);
  });

  test('nieudany zapis bez ekranu wyniku: toast raz, następny zapis go nie powtarza', async () => {
    const s = open(); s.store.mutexBusy = true;
    s.DA.changed({ cam: 2 }); await s.clock.advance(130);
    assert.deepEqual(toasts(s.ui), [ERR]);
    s.store.mutexBusy = false; s.DA.changed({ cam: 3 }); await s.clock.advance(130);
    assert.equal(toasts(s.ui).length, 1); assert.equal(s.diskJson().settings.cam, 3);
  });

  test('odrzucona obietnica Save (błąd mostu): flaga wyniku, a bez wyniku toast; błąd w konsoli', async () => {
    const s = open(); beginRace(s);
    s.engine.drift.save = () => Promise.reject(new Error('most'));
    s.engine.crossFinish(result()); await tick(); await tick();
    assert.equal(s.DA.result.saveFailed, true);
    assert.ok(s.win.__errors.some((e) => e.includes('Save')), 'błąd zalogowany do konsoli menu');
    const t = open(); t.engine.drift.save = () => Promise.reject(new Error('most'));
    t.DA.persistNow(); await tick(); await tick();
    assert.deepEqual(toasts(t.ui), [ERR]);
  });

  test('tylko dokładnie true oznacza zapis (1, "true", undefined to błąd)', async () => {
    for (const bad of [1, 'true', undefined, null, {}]) {
      const s = open(); s.engine.drift.save = () => bad;
      s.DA.persistNow(); await tick();
      assert.deepEqual(toasts(s.ui), [ERR], `odpowiedź ${String(bad)}`);
    }
  });

  test('nieaktualna odpowiedź Save (nowszy zapis już trwa) jest ignorowana', async () => {
    const s = open(); const pend = [];
    s.engine.drift.save = () => new Promise((r) => pend.push(r));
    s.DA.persistNow(); s.DA.persistNow(); await tick();
    pend[0](false); await tick();                 // starszy zapis kończy się błędem po starcie nowszego
    assert.deepEqual(toasts(s.ui), [], 'bez toasta od zapisu, który został wyprzedzony');
    pend[1](false); await tick();
    assert.deepEqual(toasts(s.ui), [ERR], 'błąd bieżącego zapisu jest pokazany');
    const t = open(); const q = [];
    t.engine.drift.save = () => new Promise((r) => q.push(r));
    t.DA.persistNow(); t.DA.persistNow(); await tick();
    q[1](true); await tick(); q[0](false); await tick();
    assert.deepEqual(toasts(t.ui), [], 'spóźniony błąd starszego zapisu nie psuje udanego nowszego');
  });

  test('ekran wyniku zniknął (restart) przed odpowiedzią: zwykły toast zamiast ostrzeżenia na ekranie', async () => {
    const s = open(); beginRace(s); const pend = [];
    s.engine.drift.save = () => new Promise((r) => pend.push(r));
    s.engine.crossFinish(result()); await tick();
    const old = s.DA.result;
    s.DA.restart(); await tick();
    assert.equal(s.DA.result, null);
    pend[0](false); await tick();
    assert.notEqual(old.saveFailed, true, 'stary wynik nie dostaje flagi');
    assert.deepEqual(toasts(s.ui), [ERR], 'błąd i tak jest widoczny');
  });

  test('bez komunikatu, gdy stan zmienił się w trakcie zapisu (zapisze następny zapis)', async () => {
    const s = open(); beginRace(s);
    s.engine.drift.save = () => { s.DA.save.credits += 1; return Promise.resolve(false); };
    s.DA.persistNow(); await tick();
    assert.deepEqual(toasts(s.ui), []);
  });

  test('Save zwracające undefined (brak funkcji w silniku) traktowane jak błąd', async () => {
    const s = open(); beginRace(s);
    s.engine.drift.save = () => undefined;
    s.DA.persistNow(); await tick();
    assert.deepEqual(toasts(s.ui), [ERR]);
  });

  test('wyjście do menu: nieudany zapis → pytanie; "Nie" zostaje w grze i odpauzowuje', async () => {
    const s = open({ dialog: 'No' }); beginRace(s); s.store.mutexBusy = true;
    s.DA.quit('main');
    await Promise.all(s.engine.pending);
    assert.equal(s.engine.car.pauseEvents, 1, 'silnik wstrzymał jazdę na czas zapisu');
    assert.equal(s.engine.dialogs.length, 1);
    assert.equal(s.engine.car.paused, false, 'jazda wznowiona');
    assert.notEqual(s.DA.race, null); assert.equal(s.engine.travelled, 0); assert.ok(!s.DA.leaving);
  });

  test('wyjście do menu: nieudany zapis, "Tak" wychodzi bez zapisu', async () => {
    const s = open({ dialog: 'Yes' }); beginRace(s); s.store.mutexBusy = true;
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    assert.equal(s.DA.race, null); assert.equal(s.engine.travelled, 1);
    assert.equal(fs.existsSync(s.file), false);
  });

  test('wyjście z gry: nieudany zapis → "Nie" nie zamyka, "Tak" zamyka', async () => {
    const N = open({ dialog: 'No' }); N.store.mutexBusy = true;
    N.engine.windowCloseRequested(); await Promise.all(N.engine.pending);
    assert.equal(N.engine.exited, false);
    const Y = open({ dialog: 'Yes' }); Y.store.mutexBusy = true;
    Y.engine.windowCloseRequested(); await Promise.all(Y.engine.pending);
    assert.equal(Y.engine.exited, true);
  });

  test('wyjście zwraca błąd strony: komunikat i odblokowanie wyjścia po stronie strony', async () => {
    const s = open(); beginRace(s);
    s.engine.drift.leavesaved = () => Promise.reject(new Error('most'));
    s.DA.quit('main'); await Promise.all(s.engine.pending); await tick();
    assert.deepEqual(toasts(s.ui), [ERR]);
    assert.ok(!s.DA.leaving);
    assert.notEqual(s.DA.race, null);
  });
});

describe('uszkodzony JSON przy starcie', () => {
  test('uszkodzony profil: gra startuje domyślnym zapisem, ostrzeżenie ze ścieżką, plik nietknięty, zapis zablokowany', async () => {
    const s = open({ files: { profil: '{"credits": 99, "car": ' } });
    const orig = fs.readFileSync(s.file, 'utf8');
    assert.equal(s.store.blocked, true);
    assert.equal(s.DA.save.credits, 2500, 'domyślny profil');
    assert.equal(s.DA.scr.profileWarning, 'Nie można odczytać profilu. Plik zachowano, zapis jest zablokowany.');
    assert.equal(s.DA.scr.profilePath, s.file);
    assert.deepEqual(toasts(s.ui), [], 'ostrzeżenie startowe idzie do menu głównego, nie do toasta');
    s.DA.changed({ cam: 1 }); await s.clock.advance(130);
    assert.deepEqual(toasts(s.ui), [ERR], 'każda próba zapisu zgłasza błąd');
    assert.equal(fs.readFileSync(s.file, 'utf8'), orig, 'oryginał bez zmian');
    assert.deepEqual(fs.readdirSync(s.dir), ['profil.json'], 'bez .tmp i bez profil-uszkodzony.json');
  });

  test('uszkodzony profil: wyjście z gry pyta, nie nadpisuje i po "Tak" zamyka', async () => {
    const s = open({ files: { profil: 'NIE-JSON' }, dialog: 'Yes' });
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.dialogs.length, 1); assert.equal(s.engine.exited, true);
    assert.equal(fs.readFileSync(s.file, 'utf8'), 'NIE-JSON');
  });

  test('poprawny JSON, ale nie profil, jest traktowany jak uszkodzony', async () => {
    for (const bad of ['{}', '[]', 'null', '{"credits":1,"car":"x","owned":[]}', '{"credits":"1","car":"x","owned":["x"]}', '{"credits":1,"car":"x","owned":[1]}', '{"credits":1,"car":"x","owned":["x"],"records":[]}']) {
      const s = open({ files: { profil: bad } });
      assert.equal(s.store.blocked, true, bad);
      assert.equal(fs.readFileSync(s.file, 'utf8'), bad);
    }
  });
});

describe('profil z gry spełnia walidator zapisu (umowa JS ↔ C++ IsProfile)', () => {
  test('domyślny profil nowego gracza przechodzi IsProfile i zapisuje się', async () => {
    const s = open();
    assert.ok(isProfile(JSON.stringify(s.DA.save)), 'domyślny zapis odrzucony przez IsProfile: nowy gracz nie mógłby zapisać profilu');
    s.DA.changed({ cam: 2 }); await s.clock.advance(130);
    assert.deepEqual(toasts(s.ui), []);
    assert.equal(s.diskJson().settings.cam, 2);
  });

  test('profil po przejeździe, zakupach i wipe() nadal przechodzi IsProfile', async () => {
    const s = open(); beginRace(s); s.engine.crossFinish(result()); await tick();
    assert.ok(isProfile(JSON.stringify(s.DA.save)));
    s.DA.wipe(); await s.clock.advance(130);
    assert.ok(isProfile(s.disk()), 'po wipe() zapis ma poprawny kształt');
    assert.deepEqual(toasts(s.ui), []);
  });

  test('zapis z jednej sesji wczytuje się w następnej', async () => {
    const A = open(); beginRace(A); A.engine.crossFinish(result()); await tick();
    const credits = A.DA.save.credits;
    const B = open({ base: A.base });
    assert.equal(B.DA.save.credits, credits);
    assert.equal(B.DA.save.records['akiyama:time'].time, 61.5);
    assert.deepEqual(toasts(B.ui), []);
  });
});

describe('migracja i nowszy zapis', () => {
  const legacyProfile = (credits) => JSON.stringify({ credits, owned: ['s13x'], car: 's13x', track: 'akiyama', tunes: {}, rivals: 3, tv: 0, records: {}, medals: {}, settings: { level: 1 } });

  test('stary zapis z folderu gry wczytuje się i trafia do katalogu użytkownika; oryginał zostaje', async () => {
    const s = open({ legacy: { saved: legacyProfile(7777) } });
    assert.equal(s.DA.save.credits, 7777);
    assert.equal(s.store.warning, false);
    assert.equal(JSON.parse(s.disk()).credits, 7777, 'skopiowany do nowego miejsca');
    assert.equal(fs.existsSync(`${s.legacyDirs[0]}/profil.json`), true, 'oryginał zachowany');
    assert.deepEqual(toasts(s.ui), []);
  });

  test('nowszy zapis użytkownika wygrywa ze starym przenośnym i nie jest nadpisywany', async () => {
    const s = open({ files: { profil: legacyProfile(9000) }, legacy: { saved: legacyProfile(100), project: legacyProfile(50) } });
    assert.equal(s.DA.save.credits, 9000);
    s.DA.changed({ cam: 5 }); await s.clock.advance(130);
    assert.equal(s.diskJson().credits, 9000);
    assert.equal(JSON.parse(fs.readFileSync(`${s.legacyDirs[0]}/profil.json`, 'utf8')).credits, 100, 'przenośny nietknięty');
  });

  test('dwie sesje: starsza nie podmienia profilu zapisanego przez nowszą', async () => {
    const A = open({ files: { profil: legacyProfile(1000) } });
    const B = open({ base: A.base });
    B.DA.save.credits = 5000; B.DA.persistNow(); await tick();
    assert.equal(B.diskJson().credits, 5000);
    A.DA.save.credits = 1200; A.DA.persistNow(); await tick();
    assert.equal(A.diskJson().credits, 5000, 'zapis starszej sesji odrzucony');
    assert.deepEqual(toasts(A.ui), [ERR], 'starsza sesja dostaje komunikat');
    assert.equal(A.store.leftovers().length, 0);
  });
});

describe('CancelLeave: błąd strony nie blokuje silnika (regresja po poprawce Sola)', () => {
  const free = (s, score = 1000) => { s.engine.car.liveFree = result({ finished: false, score, best: 10 }); };
  const broken = (s) => { s.DA.reward = () => { throw new Error('reward'); }; };
  const fixed = (s) => { delete s.DA.reward; };
  const engineIdle = (s) => { assert.equal(s.engine.bLeaving, false, 'silnik: bLeaving'); assert.equal(s.engine.bExitAfterSave, false, 'silnik: bExitAfterSave'); assert.equal(s.engine.carPausedForLeave, null, 'silnik: carPausedForLeave'); assert.ok(!s.DA.leaving, 'strona: leaving'); };

  test('wyjątek przed LeaveSaved: jedno CancelLeave, silnik i strona odblokowane, jazda wznowiona, komunikat', async () => {
    const s = open(); beginRace(s, { mode: 'free' }); broken(s); free(s);
    const c0 = s.DA.save.credits;
    s.DA.quit('main'); await Promise.all(s.engine.pending); await tick();
    assert.equal(s.engine.count('LeaveSaved'), 0, 'wyjątek wystąpił przed LeaveSaved');
    assert.equal(s.engine.count('CancelLeave'), 1);
    engineIdle(s);
    assert.equal(s.engine.car.pauseEvents, 1); assert.equal(s.engine.car.paused, false, 'jazda wznowiona');
    assert.deepEqual(toasts(s.ui), [ERR]);
    assert.notEqual(s.DA.race, null); assert.equal(s.DA.save.credits, c0);
    assert.equal(fs.existsSync(s.file), false, 'nic nie zapisano');
  });

  test('po CancelLeave kolejna próba wyjścia działa i płaci nagrodę raz', async () => {
    const s = open(); beginRace(s, { mode: 'free' }); broken(s); free(s, 4500);
    const c0 = s.DA.save.credits;
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    fixed(s);
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    assert.equal(s.DA.race, null); assert.equal(s.engine.travelled, 1);
    const once = s.DA.save.credits - c0; assert.ok(once > 0);
    assert.equal(s.diskJson().credits, c0 + once);
    assert.equal(s.engine.count('CancelLeave'), 1, 'drugie wyjście bez kolejnego CancelLeave');
  });

  test('ponowienia zamknięcia okna po błędzie strony: za pierwszym razem anulowane, za drugim zamyka', async () => {
    const s = open(); beginRace(s, { mode: 'free' }); broken(s); free(s);
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, false); engineIdle(s);
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, false); engineIdle(s);
    assert.equal(s.engine.count('CancelLeave'), 2);
    fixed(s);
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, true);
    assert.ok(s.diskJson().credits > 2500, 'punkty zapisane przy udanym zamknięciu');
  });

  test('anulowane wyjście z gry nie zostawia flagi exit: późniejsze wyjście do menu nie zamyka gry', async () => {
    const s = open(); beginRace(s, { mode: 'free' }); broken(s); free(s);
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    fixed(s);
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, false, 'nie wyszło z gry');
    assert.equal(s.engine.travelled, 1); assert.equal(s.DA.race, null);
  });

  test('odrzucona obietnica LeaveSaved: CancelLeave odblokowuje silnik, a ponowne zamknięcie działa', async () => {
    const s = open(); beginRace(s);
    const real = s.engine.drift.leavesaved;
    s.engine.drift.leavesaved = () => Promise.reject(new Error('most'));
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending); await tick();
    assert.equal(s.engine.count('CancelLeave'), 1);
    engineIdle(s); assert.equal(s.engine.car.paused, false); assert.equal(s.engine.exited, false);
    assert.deepEqual(toasts(s.ui), [ERR]);
    s.engine.drift.leavesaved = real;
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, true);
  });

  test('odrzucona obietnica przy wyjściu do menu: gra trwa dalej, kolejne "Wyjdź" przechodzi', async () => {
    const s = open(); beginRace(s);
    const real = s.engine.drift.leavesaved;
    s.engine.drift.leavesaved = () => Promise.reject(new Error('most'));
    s.DA.quit('main'); await Promise.all(s.engine.pending); await tick();
    assert.notEqual(s.DA.race, null); engineIdle(s); assert.equal(s.DA.busy, false);
    s.engine.drift.leavesaved = real;
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    assert.equal(s.DA.race, null); assert.equal(s.engine.travelled, 1);
  });

  test('odpowiedź niebędąca wartością logiczną (undefined) to brak odpowiedzi: CancelLeave i komunikat', async () => {
    const s = open(); beginRace(s);
    s.engine.drift.leavesaved = () => undefined;
    s.DA.quit('main'); await Promise.all(s.engine.pending); await tick();
    assert.equal(s.engine.count('CancelLeave'), 1); engineIdle(s);
    assert.deepEqual(toasts(s.ui), [ERR]); assert.notEqual(s.DA.race, null);
  });

  test('wcześniejsza pauza (menu pauzy): anulowanie nie wznawia jazdy, bo silnik nie pauzował jej na czas zapisu', async () => {
    for (const how of ['nie-udal-zapis-nie', 'odrzucona-obietnica', 'wyjatek-strony']) {
      const s = open({ dialog: 'No' }); beginRace(s, { mode: 'free' }); free(s);
      s.engine.car.paused = true; s.engine.bPaused = true;
      if (how === 'nie-udal-zapis-nie') s.store.mutexBusy = true;
      if (how === 'odrzucona-obietnica') s.engine.drift.leavesaved = () => Promise.reject(new Error('most'));
      if (how === 'wyjatek-strony') broken(s);
      s.DA.quit('main'); await Promise.all(s.engine.pending); await tick();
      assert.equal(s.engine.car.pauseEvents, 0, `${how}: silnik nie pauzował drugi raz`);
      assert.equal(s.engine.car.paused, true, `${how}: pauza z menu zostaje`);
      engineIdle(s); assert.notEqual(s.DA.race, null);
    }
  });

  test('wyjście po mecie (wynik już na ekranie, bTold): anulowanie nie rusza stanu jazdy', async () => {
    const s = open({ dialog: 'No' }); beginRace(s);
    s.engine.crossFinish(result()); s.engine.carTick(2); await tick();
    assert.equal(s.engine.car.told, true);
    s.store.mutexBusy = true;
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.car.pauseEvents, 0); engineIdle(s); assert.equal(s.engine.exited, false);
    assert.equal(s.DA.race.phase, 'done', 'ekran wyników dalej aktywny');
  });

  test('odmowa w oknie "wyjść bez zapisu?": silnik anuluje sam, strona nie woła CancelLeave ani nie pokazuje błędu', async () => {
    const s = open({ dialog: 'No' }); beginRace(s); s.store.mutexBusy = true;
    s.DA.quit('main'); await Promise.all(s.engine.pending);
    assert.equal(s.engine.count('CancelLeave'), 0); assert.deepEqual(toasts(s.ui), []);
    engineIdle(s); assert.equal(s.engine.car.paused, false);
  });

  test('wielokrotna odmowa i późniejszy udany zapis: każde zamknięcie czyste, na końcu wychodzi', async () => {
    const s = open({ dialog: 'No' }); beginRace(s); s.store.mutexBusy = true;
    for (let i = 1; i <= 3; i++) {
      s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
      assert.equal(s.engine.dialogs.length, i); assert.equal(s.engine.exited, false); engineIdle(s); assert.equal(s.engine.car.paused, false);
    }
    s.store.mutexBusy = false;
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, true); assert.equal(s.engine.dialogs.length, 3);
  });

  test('powtórne żądanie zamknięcia w trakcie wychodzenia jest ignorowane (jedno LeaveSaved, jedno okno)', async () => {
    const s = open({ dialog: 'No' }); beginRace(s); s.store.mutexBusy = true;
    const real = s.engine.drift.leavesaved; let release, asked = 0;
    s.engine.drift.leavesaved = (req, json) => { asked++; return new Promise((r) => { release = () => r(real(req, json)); }); };
    s.engine.windowCloseRequested(); s.engine.windowCloseRequested(); s.engine.windowCloseRequested();
    await tick();
    assert.equal(asked, 1, 'jedno wyjście w toku');
    assert.equal(s.engine.pending.length, 1, 'DA.leave wywołane raz, kolejne żądania silnik ignoruje');
    release(); await Promise.all(s.engine.pending); await tick();
    assert.equal(s.engine.dialogs.length, 1); engineIdle(s);
    s.store.mutexBusy = false; s.engine.drift.leavesaved = real;
    s.engine.windowCloseRequested(); await Promise.all(s.engine.pending);
    assert.equal(s.engine.exited, true);
  });

  test('wyjątek po odpowiedzi silnika (po LeaveSaved=true): CancelLeave dotyczy zakończonego żądania i niczego nie psuje', async () => {
    const s = open(); beginRace(s);
    s.DA.garage.setCar = () => { throw new Error('garage'); };
    s.DA.quit('main'); await Promise.all(s.engine.pending); await tick();
    assert.ok(s.engine.count('CancelLeave') <= 1, 'najwyżej jedno, i tak bez skutku (żądanie zakończone)'); assert.equal(s.engine.travelled, 1); engineIdle(s);
  });

  test('błąd samego CancelLeave: strona i tak się odblokowuje i zgłasza błąd', async () => {
    const s = open(); beginRace(s, { mode: 'free' }); broken(s); free(s);
    s.engine.drift.cancelleave = () => Promise.reject(new Error('most'));
    s.DA.quit('main'); await Promise.all(s.engine.pending); await tick();
    assert.ok(!s.DA.leaving); assert.deepEqual(toasts(s.ui), [ERR]);
    assert.ok(s.win.__errors.some((e) => e.includes('CancelLeave')), 'błąd CancelLeave zalogowany');
  });

  test('CancelLeave poza wychodzeniem jest nieszkodliwy (nie zdejmuje cudzej pauzy)', async () => {
    const s = open(); beginRace(s);
    s.engine.car.paused = true; s.engine.carPausedForLeave = s.engine.car; // stan, który nie powinien się zdarzyć bez bLeaving
    s.engine.cancelLeave('dowolne');
    assert.equal(s.engine.car.paused, true, 'bez bLeaving nic nie robi');
  });
});
