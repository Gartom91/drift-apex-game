// Kontrakt wychodzenia po poprawkach Opusa: DA.leave(request, exit, live), LeaveSaved(request, json), CancelLeave(request), DA.leaveCancelled(request),
// timeout 2,5 s, niezależne stare odpowiedzi, przeładowanie strony, natywne pytanie (domyślnie "Nie"), widoczność komunikatów i migracja ze starszych paczek.
// Prawdziwy kod menu z Content/Web/menu.html + prawdziwy Web/screens.js na atrapie DOM + model silnika (harness.mjs).
import { test, describe, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { startSession, beginRace, result, tick, toasts, visibleWarning } from './harness.mjs';
import { isProfile } from './profile-model.mjs';

const ERR = 'Nie udało się zapisać profilu.';
const ASK_SAVE = 'Nie udało się zapisać profilu. Czy wyjść bez zapisywania?';
const ASK_HANG = 'Menu nie odpowiada. Czy wyjść bez zapisywania?';
const WARN_BLOCK = 'Nie można odczytać profilu. Plik zachowano, zapis jest zablokowany.';
const WARN_COPY = 'Nie udało się przenieść profilu. Oryginał zachowano.';
const sessions = [];
const open = (o) => { const s = startSession(o); sessions.push(s); return s; };
afterEach(() => { while (sessions.length) sessions.pop().cleanup(); });
const prof = (credits, extra = {}) => JSON.stringify({ credits, owned: ['s13x'], car: 's13x', track: 'akiyama', tunes: {}, rivals: 3, tv: 0, records: {}, medals: {}, settings: { level: 1 }, ...extra });
const idle = (s) => { assert.equal(s.engine.bLeaving, false, 'silnik: bLeaving'); assert.equal(s.engine.carPausedForLeave, null, 'silnik: carPausedForLeave'); assert.ok(!s.DA.leaving, 'strona: leaving'); };
/** Strona "nie odpowiada": LeaveSaved nigdy się nie kończy. */
const hang = (s) => { s.engine.drift.leavesaved = () => new Promise(() => {}); };
/** Odroczona odpowiedź strony: test sam ją rozstrzyga. */
function deferred(s) { const d = { calls: [] }; s.engine.drift.leavesaved = (req, json) => new Promise((resolve, reject) => { d.calls.push({ req, json, resolve, reject }); }); return d; }
const writes = (s) => s.engine.count('Save');
/** Pozwala dokończyć wszystkie łańcuchy obietnic (odpowiedzi "wiszące" w testach nigdy się nie kończą, więc nie czekamy na nie). */
const settle = async () => { await tick(); await tick(); };

describe('protokół żądań: DA.leave(request, exit, live), LeaveSaved(request, json), CancelLeave(request)', () => {
  test('silnik nadaje identyfikator, strona oddaje go w LeaveSaved razem z profilem do zapisu', async () => {
    const s = open(); beginRace(s);
    s.DA.quit('main'); await settle();
    const [req] = s.engine.requests; assert.match(req, /^[0-9a-f]{32}$/);
    const call = s.engine.calls.find((c) => c[0] === 'LeaveSaved');
    assert.equal(call[1], req); assert.ok(isProfile(call[2]), 'drugi argument to profil w JSON');
    assert.equal(s.engine.travelled, 1);
  });

  test('kolejne wyjścia dostają różne identyfikatory', async () => {
    const s = open({ dialog: 'No' }); beginRace(s); s.store.mutexBusy = true;
    s.DA.quit('main'); await settle();
    s.DA.quit('main'); await settle();
    assert.equal(s.engine.requests.length, 2); assert.notEqual(s.engine.requests[0], s.engine.requests[1]);
  });

  test('LeaveSaved z cudzym identyfikatorem: false, nic nie zapisuje i nie kończy wychodzenia', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick();
    assert.equal(s.engine.leaveSaved('zly-identyfikator', prof(1)), false);
    assert.equal(s.engine.leaveSaved('', prof(1)), false);
    assert.equal(s.store.onDisk, undefined); assert.equal(fs.existsSync(s.file), false); assert.equal(s.engine.bLeaving, true, 'właściwe żądanie nadal trwa');
  });

  test('CancelLeave z cudzym identyfikatorem jest ignorowany, ze swoim zdejmuje stan i wznawia jazdę', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick();
    s.engine.cancelLeave('zly'); assert.equal(s.engine.bLeaving, true); assert.equal(s.engine.car.paused, true);
    s.engine.cancelLeave(s.engine.leaveRequest);
    assert.equal(s.engine.bLeaving, false); assert.equal(s.engine.carPausedForLeave, null); assert.equal(s.engine.car.paused, false);
  });

  test('DA.leaveCancelled: tylko bieżący identyfikator zdejmuje stan strony', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick();
    const req = s.engine.leaveRequest;
    s.DA.leaveCancelled('stary'); assert.equal(s.DA.leaving, req);
    s.DA.leaveCancelled(req); assert.equal(s.DA.leaving, null);
  });
});

describe('timeout 2,5 s przy braku odpowiedzi strony', () => {
  test('wyjście do menu: do 2,5 s trwa (gra wstrzymana), potem silnik anuluje, wznawia jazdę i informuje stronę', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick();
    await s.clock.advance(2400);
    assert.equal(s.engine.bLeaving, true); assert.equal(s.engine.car.paused, true); assert.ok(s.DA.leaving);
    await s.clock.advance(200);
    idle(s); assert.equal(s.engine.car.paused, false, 'jazda wznowiona');
    assert.equal(s.DA.leaving, null, 'strona dostała DA.leaveCancelled');
    assert.notEqual(s.DA.race, null); assert.equal(s.engine.travelled, 0); assert.deepEqual(toasts(s.ui), [], 'timeout nie jest błędem zapisu');
    assert.equal(s.engine.dialogs.length, 0, 'wyjście do menu nie pyta o zamknięcie gry');
  });

  test('długa klatka (10 s bez ticka) nie jest timeoutem: odpowiedź po niej nadal zapisuje i kończy wyjście', async () => {
    const s = open(); beginRace(s); const d = deferred(s);
    s.DA.quit('main'); await tick();
    s.clock.stall(10000); await s.clock.advance(100);
    assert.equal(s.engine.bLeaving, true, 'silnik nadal czeka'); assert.equal(s.engine.car.paused, true);
    assert.equal(s.engine.leaveSaved(d.calls[0].req, d.calls[0].json), true); assert.ok(s.disk()); assert.equal(s.engine.travelled, 1);
  });

  test('CEF milczy przy długich klatkach: limit liczy czas aktywny i w końcu i tak anuluje', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick();
    for (let i = 0; i < 9; i++) { s.clock.stall(5000); await s.clock.advance(50); }
    assert.equal(s.engine.bLeaving, true, '9 długich klatek = 2,25 s czasu aktywnego');
    s.clock.stall(5000); await s.clock.advance(50);
    idle(s); assert.equal(s.engine.car.paused, false);
  });

  test('po timeoucie można wyjść ponownie i zapis działa', async () => {
    const s = open(); beginRace(s); const real = s.engine.drift.leavesaved; hang(s);
    s.DA.quit('main'); await tick(); await s.clock.advance(2600);
    s.engine.drift.leavesaved = real;
    s.DA.quit('main'); await settle();
    assert.equal(s.DA.race, null); assert.equal(s.engine.travelled, 1); assert.ok(s.disk());
  });

  test('zamknięcie gry: po 2,5 s pyta "Menu nie odpowiada…", domyślnie Nie: gra zostaje, nic nie zapisano, strona odblokowana', async () => {
    const s = open(); beginRace(s); hang(s); const before = s.disk();
    s.engine.windowCloseRequested(); await tick();
    await s.clock.advance(2400); assert.equal(s.engine.dialogs.length, 0);
    await s.clock.advance(200);
    assert.deepEqual(s.engine.dialogs, [ASK_HANG]); assert.equal(s.engine.exited, false); idle(s);
    assert.equal(s.engine.car.paused, false); assert.equal(s.disk(), before); assert.equal(s.DA.leaving, null);
  });

  test('zamknięcie gry: odpowiedź Tak kończy bez zapisu (świadoma decyzja), istniejący profil na dysku nietknięty', async () => {
    const s = open({ files: { profil: prof(777) }, dialog: 'Yes' }); beginRace(s); hang(s);
    s.DA.save.credits = 9999; // niezapisana zmiana
    s.engine.windowCloseRequested(); await tick(); await s.clock.advance(2600);
    assert.equal(s.engine.exited, true); assert.equal(s.engine.dialogs.length, 1);
    assert.equal(s.disk(), prof(777), 'na dysku zostaje ostatni zapisany profil, bez częściowego zapisu');
    assert.deepEqual(s.store.leftovers(), []);
  });

  test('po odmowie przy zamykaniu kolejne zamknięcie znów przechodzi pełny cykl', async () => {
    const s = open(); beginRace(s); const real = s.engine.drift.leavesaved; hang(s);
    s.engine.windowCloseRequested(); await tick(); await s.clock.advance(2600);
    s.engine.drift.leavesaved = real;
    s.engine.windowCloseRequested(); await settle();
    assert.equal(s.engine.exited, true); assert.equal(s.engine.requests.length, 2);
  });

  test('wolna, ale poprawna odpowiedź przed 2,5 s kończy wyjście normalnie', async () => {
    const s = open(); beginRace(s); const real = s.engine.drift.leavesaved;
    s.engine.drift.leavesaved = (req, json) => new Promise((r) => s.clock.setTimeout(() => r(real(req, json)), 2400, 'page'));
    s.DA.quit('main'); await tick(); await s.clock.advance(2450);
    assert.equal(s.engine.travelled, 1); assert.equal(s.DA.race, null); assert.ok(s.disk()); assert.deepEqual(toasts(s.ui), []);
  });

  test('odpowiedź po terminie: silnik odrzuca (false), strona jej nie stosuje, nic nie jest zapisane ani zmienione', async () => {
    const s = open(); beginRace(s); const real = s.engine.drift.leavesaved; let late;
    s.engine.drift.leavesaved = (req, json) => new Promise((r) => { late = () => r(real(req, json)); });
    s.DA.quit('main'); await tick(); await s.clock.advance(2600);
    late(); await tick(); await tick();
    assert.notEqual(s.DA.race, null); assert.equal(s.engine.travelled, 0); assert.equal(fs.existsSync(s.file), false, 'spóźniony zapis nie powstał');
    assert.deepEqual(toasts(s.ui), []); idle(s);
  });

  // Zmiana kontraktu (limit czasu AKTYWNEGO): sam upływ zegara nie odrzuca odpowiedzi, dopiero anulowanie przez ticker.
  test('ponad 2,5 s zegara bez ticka: odpowiedź jest jeszcze przyjęta; po anulowaniu przez ticker to samo żądanie jest odrzucane', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick();
    const first = s.engine.leaveRequest;
    s.clock.now += 2501; // czas minął, ticker jeszcze nie zdążył
    assert.equal(s.engine.leaveSaved(first, prof(1)), true); assert.equal(fs.existsSync(s.file), true);
    const t = open(); beginRace(t); hang(t);
    t.DA.quit('main'); await tick();
    const late = t.engine.leaveRequest; await t.clock.advance(2600);
    assert.equal(t.engine.leaveSaved(late, prof(1)), false); assert.equal(fs.existsSync(t.file), false);
  });

  test('timeout jest wstrzymany, gdy otwarte jest pytanie, i działa po jego zamknięciu', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick();
    s.engine.bLeaveDialog = true; await s.clock.advance(6000);
    assert.equal(s.engine.bLeaving, true, 'bez anulowania przy otwartym pytaniu');
    s.engine.bLeaveDialog = false; await s.clock.advance(100);
    idle(s);
  });

  test('strona w trakcie przeładowania (nie gotowa): Leave nic jej nie wysyła, timeout anuluje, bez wiszącego stanu', async () => {
    const s = open(); beginRace(s); s.engine.loadPage(); // PageLoading: strona jeszcze bez Ready
    s.engine.leave(false); await tick();
    assert.equal(s.engine.pending.length, 0, 'DA.leave nie dotarło'); assert.equal(s.engine.bLeaving, true);
    await s.clock.advance(2600); idle(s); assert.equal(s.engine.car.paused, false);
  });

  test('zamknięcie gry w trakcie przeładowania strony: timeout pyta (Nie), a po Ready zamknięcie działa', async () => {
    const s = open(); beginRace(s); s.engine.loadPage();
    s.engine.windowCloseRequested(); await s.clock.advance(2600);
    assert.deepEqual(s.engine.dialogs, [ASK_HANG]); assert.equal(s.engine.exited, false);
    s.engine.ready(); s.engine.windowCloseRequested(); await settle();
    assert.equal(s.engine.exited, true);
  });
});

describe('niezależne, stare odpowiedzi', () => {
  test('zamknięcie gry w trakcie wyjścia do menu zastępuje żądanie; spóźnione TAK ze starego żądania jest ignorowane', async () => {
    const s = open(); beginRace(s); const real = s.engine.drift.leavesaved; const d = deferred(s);
    s.DA.quit('main'); await tick();
    const A = s.engine.leaveRequest; assert.equal(s.DA.leaving, A);
    s.engine.windowCloseRequested(); await tick();            // eskalacja do wyjścia z gry: nowe żądanie B
    const B = s.engine.leaveRequest; assert.notEqual(A, B); assert.equal(s.DA.leaving, B);
    assert.equal(s.engine.car.pauseEvents, 2, 'jazda wznowiona i wstrzymana ponownie');
    assert.equal(d.calls.length, 2, 'strona zapytała o A i o B');
    d.calls[0].resolve(true); await tick(); await tick();     // spóźniona odpowiedź ze starego żądania
    assert.notEqual(s.DA.race, null, 'stare TAK nie kończy wyścigu'); assert.equal(s.engine.travelled, 0); assert.equal(s.DA.leaving, B);
    d.calls[1].resolve(real(B, d.calls[1].json)); await settle(); await tick();
    assert.equal(s.engine.exited, true); assert.ok(s.disk(), 'zapisane żądaniem B');
  });

  test('stara odmowa (false) i stare odrzucenie nie anulują nowego żądania ani nie pokazują błędu', async () => {
    for (const how of ['false', 'reject', 'undefined']) {
      const s = open(); beginRace(s); const d = deferred(s);
      s.DA.quit('main'); await tick(); s.engine.windowCloseRequested(); await tick();
      const B = s.engine.leaveRequest;
      if (how === 'false') d.calls[0].resolve(false); else if (how === 'reject') d.calls[0].reject(new Error('stare')); else d.calls[0].resolve(undefined);
      await tick(); await tick();
      assert.equal(s.engine.leaveRequest, B, `${how}: żądanie B nadal trwa`); assert.equal(s.engine.bLeaving, true); assert.equal(s.DA.leaving, B);
      assert.deepEqual(toasts(s.ui), [], `${how}: bez komunikatu`); assert.equal(s.engine.count('CancelLeave'), 0, `${how}: stare żądanie nie woła CancelLeave`);
    }
  });

  test('Leave(false) w trakcie dowolnego wyjścia i Leave(true) w trakcie wyjścia z gry są ignorowane', async () => {
    const s = open(); beginRace(s); hang(s);
    s.engine.windowCloseRequested(); await tick();
    const A = s.engine.leaveRequest; s.engine.windowCloseRequested(); s.engine.leave(false); s.DA.quit('main');
    assert.equal(s.engine.leaveRequest, A); assert.equal(s.engine.requests.length, 1);
  });

  test('bezpośrednie nowe DA.leave na stronie zastępuje poprzednie: liczy się tylko ostatnie, nagroda nie podwojona', async () => {
    const s = open(); beginRace(s, { mode: 'free' }); const d = deferred(s);
    const c0 = s.DA.save.credits; const live = result({ finished: false, score: 4500, best: 10 });
    s.DA.leave('A', false, live); s.DA.leave('B', false, live); await tick();
    assert.equal(s.DA.leaving, 'B');
    assert.equal(d.calls.length, 2);
    s.engine.bLeaving = true; s.engine.leaveRequest = 'B'; s.engine.leaveDeadline = s.clock.now + 2500; s.engine.bRace = true; // silnik na tym samym żądaniu
    d.calls[0].resolve(true); await tick();
    assert.equal(s.DA.save.credits, c0, 'stare żądanie nie nalicza nagrody');
    d.calls[1].resolve(true); await tick(); await tick();
    assert.ok(s.DA.save.credits > c0); const once = s.DA.save.credits - c0;
    const u = open(); beginRace(u, { mode: 'free' }); const e0 = u.DA.save.credits; u.engine.car.liveFree = live; u.DA.quit('main'); await settle();
    assert.equal(once, u.DA.save.credits - e0, 'nagroda taka jak przy pojedynczym wyjściu');
  });

  test('timeout starego żądania nie psuje nowego: po eskalacji zostaje jeden ticker', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick(); s.engine.windowCloseRequested(); await tick();
    assert.equal([...s.clock.q.values()].filter((t) => t.tag === 'engine').length, 1, 'jeden ticker timeoutu');
    await s.clock.advance(2600);
    assert.equal(s.engine.dialogs.length, 1, 'jedno pytanie, nie dwa');
  });
});

describe('natywne pytanie "wyjść bez zapisywania?" (domyślnie Nie)', () => {
  test('nie pojawia się, gdy zapis się udał', async () => {
    const s = open(); beginRace(s);
    s.DA.quit('main'); await settle();
    assert.equal(s.engine.dialogs.length, 0);
    const t = open(); t.engine.windowCloseRequested(); await settle(); assert.equal(t.engine.dialogs.length, 0);
  });

  test('domyślna odpowiedź to Nie: bez wyboru użytkownika gra zostaje, nic nie traci', async () => {
    const s = open({ files: { profil: prof(500) } }); beginRace(s); s.store.mutexBusy = true;
    s.DA.save.credits = 900;
    s.engine.windowCloseRequested(); await settle();
    assert.deepEqual(s.engine.dialogs, [ASK_SAVE]); assert.equal(s.engine.exited, false); idle(s);
    assert.equal(s.DA.save.credits, 900, 'stan w pamięci zachowany'); assert.equal(s.disk(), prof(500), 'plik na dysku zachowany');
  });

  test('Tak wychodzi bez zapisu, ale poprzedni profil na dysku zostaje cały', async () => {
    const s = open({ files: { profil: prof(500) }, dialog: 'Yes' }); beginRace(s); s.store.mutexBusy = true;
    s.DA.quit('main'); await settle();
    assert.equal(s.engine.travelled, 1); assert.equal(s.disk(), prof(500)); assert.deepEqual(s.store.leftovers(), []);
  });

  test('w czasie pytania nowe Leave, CancelLeave i timeout są ignorowane', async () => {
    const s = open({ dialog: 'No' }); beginRace(s); s.store.mutexBusy = true; let seen = null;
    s.engine.dialogHook = () => {
      const req = s.engine.leaveRequest; const n = s.engine.requests.length;
      s.engine.leave(true); s.engine.leave(false); s.engine.cancelLeave(req); s.clock.now += 10000; s.engine.checkLeaveTimeout();
      seen = { sameRequest: s.engine.leaveRequest === req, n: s.engine.requests.length === n, leaving: s.engine.bLeaving, dialog: s.engine.bLeaveDialog };
    };
    s.DA.quit('main'); await settle();
    assert.deepEqual(seen, { sameRequest: true, n: true, leaving: true, dialog: true });
    idle(s); assert.equal(s.engine.dialogs.length, 1);
  });

  test('komunikat zapisu odmowy nie blokuje kolejnych prób: po naprawie zapis i wyjście przechodzą', async () => {
    const s = open({ dialog: 'No' }); beginRace(s); s.store.mutexBusy = true;
    s.DA.quit('main'); await settle(); assert.equal(s.engine.travelled, 0);
    s.store.mutexBusy = false;
    s.DA.quit('main'); await settle(); assert.equal(s.engine.travelled, 1); assert.ok(s.disk());
  });
});

describe('przeładowanie strony menu', () => {
  test('w trakcie wychodzenia: silnik zeruje żądanie, wznawia jazdę, wraca do garażu; nowa strona jest czysta', async () => {
    const s = open(); beginRace(s); hang(s);
    s.DA.quit('main'); await tick(); const old = s.engine.leaveRequest;
    s.engine.reloadPage();
    idle(s); assert.equal(s.engine.bRace, false); assert.equal(s.engine.reloadResets, 1); assert.equal(s.DA.race, null, 'nowa strona nie ma przejazdu');
    assert.equal(s.engine.leaveSaved(old, prof(1)), false, 'stara odpowiedź po przeładowaniu odrzucona'); assert.equal(s.engine.exited, false);
    s.engine.cancelLeave(old); idle(s);
  });

  test('dane zapisane przed przeładowaniem są na nowej stronie (kredyty, rekord, ustawienia)', async () => {
    const s = open(); beginRace(s); s.engine.crossFinish(result({ time: 55 })); await tick();
    s.DA.changed({ cam: 2 }); await s.clock.advance(130);
    const credits = s.DA.save.credits;
    s.engine.reloadPage();
    assert.equal(s.DA.save.credits, credits); assert.equal(s.DA.record('akiyama', 'time').time, 55); assert.equal(s.DA.save.settings.cam, 2);
    assert.equal(s.DA.scr.profileWarning, '');
  });

  test('po przeładowaniu zapis nadal działa (nowy stan "na dysku"), także gdy drugi proces zmienił plik w międzyczasie', async () => {
    const s = open({ files: { profil: prof(1000) } });
    fs.writeFileSync(s.file, prof(5000), 'utf8'); // inna sesja
    s.DA.save.credits = 1200; s.DA.persistNow(); await tick();
    assert.equal(s.disk(), prof(5000), 'zmiana z zewnątrz nie została nadpisana');
    s.engine.reloadPage();
    assert.equal(s.DA.save.credits, 5000, 'nowa strona widzi nowszy zapis');
    s.DA.save.credits = 5100; s.DA.persistNow(); await tick();
    assert.equal(JSON.parse(s.disk()).credits, 5100);
  });

  test('niezapisane zmiany w pamięci giną przy przeładowaniu, ale plik na dysku zostaje cały (ostrzeżenie na wyniku było widoczne)', async () => {
    const s = open({ files: { profil: prof(1000) } }); beginRace(s); s.store.mutexBusy = true;
    s.engine.crossFinish(result()); await tick(); assert.equal(s.DA.result.saveFailed, true);
    s.engine.reloadPage();
    assert.equal(s.DA.save.credits, 1000); assert.equal(s.disk(), prof(1000)); assert.deepEqual(s.store.leftovers(), []);
  });

  test('naprawiony poza grą profil odblokowuje zapis po przeładowaniu i znika ostrzeżenie', async () => {
    const s = open({ files: { profil: 'zly' } });
    assert.equal(s.DA.scr.profileWarning, WARN_BLOCK);
    fs.writeFileSync(s.file, prof(321), 'utf8');
    s.engine.reloadPage();
    assert.equal(s.DA.scr.profileWarning, ''); assert.equal(s.DA.save.credits, 321);
    s.DA.changed({ cam: 1 }); await s.clock.advance(130); assert.equal(s.diskJson().settings.cam, 1); assert.deepEqual(toasts(s.ui), []);
  });

  test('wciąż uszkodzony profil po przeładowaniu: ostrzeżenie wraca, plik zachowany', async () => {
    const s = open({ files: { profil: 'zly' } }); s.engine.reloadPage();
    assert.equal(s.DA.scr.profileWarning, WARN_BLOCK); assert.equal(s.DA.scr.profilePath, s.file); assert.equal(s.disk(), 'zly');
  });

  test('stary licznik zapisu ze starej strony nie odpala się po przeładowaniu', async () => {
    const s = open(); s.DA.changed({ cam: 2 }); const before = writes(s);
    s.engine.reloadPage(); await s.clock.advance(500);
    assert.equal(writes(s), before, 'opóźniony zapis starej strony przepadł razem z nią');
    assert.notEqual(s.DA.save.settings.cam, 2, 'niezapisana zmiana z poprzedniej strony nie wraca');
  });
});

describe('widoczność komunikatów (prawdziwy screens.js na atrapie DOM)', () => {
  test('menu główne: uszkodzony profil pokazuje ostrzeżenie z pełną ścieżką pliku', () => {
    const s = open({ files: { profil: 'zly' }, ui: 'real' });
    const main = s.ui.build('main'); const w = visibleWarning(main);
    assert.equal(w.text, WARN_BLOCK); assert.equal(w.path, s.file); assert.equal(w.el.attrs.role, 'alert');
    assert.equal(main.children[0].className, 'profile-warning', 'ostrzeżenie stoi przed stopką');
    assert.equal(main.children[1].className, 'foot');
  });

  test('menu główne: nieudana migracja pokazuje ostrzeżenie ze ścieżką starego pliku', () => {
    const s = open({ boot: false, ui: 'real', storeOpts: { ops: { move: () => false } } });
    const f = s.putRelease('0.5.1', prof(51)); s.engine.ready();
    const w = visibleWarning(s.ui.build('main'));
    assert.equal(w.text, WARN_COPY); assert.equal(w.path, f); assert.equal(s.DA.save.credits, 51, 'profil mimo to działa w sesji');
  });

  test('menu główne: bez problemów nie ma ostrzeżenia, a numer wersji jest', () => {
    const s = open({ ui: 'real' }); const main = s.ui.build('main');
    assert.equal(main.querySelector('.profile-warning'), null);
    assert.ok(main.querySelector('.foot').children.some((c) => c.textContent === '0.5.2 beta'));
  });

  test('ścieżka z "HTML" jest pokazana jako tekst, nie jako znaczniki', () => {
    const s = open({ ui: 'real' }); s.DA.scr.profileWarning = WARN_BLOCK; s.DA.scr.profilePath = 'C:\\<img src=x onerror=alert(1)>\\profil.json';
    const w = visibleWarning(s.ui.build('main'));
    assert.equal(w.path, 'C:\\<img src=x onerror=alert(1)>\\profil.json'); assert.equal(w.el.children[0].children.length, 0, 'brak elementów-dzieci ze ścieżki');
  });

  test('ostrzeżenie bez ścieżki (brak katalogu użytkownika) nie ma pustego znacznika ścieżki', () => {
    const s = open({ ui: 'real', noUserDir: true });
    const w = visibleWarning(s.ui.build('main')); assert.equal(w.text, WARN_BLOCK); assert.equal(w.path, null);
  });

  test('ekran wyniku: udany zapis ukrywa ostrzeżenie', async () => {
    const s = open({ ui: 'real' }); beginRace(s); s.engine.crossFinish(result()); await tick(); s.engine.carTick(2);
    const res = s.ui.screens.result; assert.ok(res.querySelector('.profile-warning'), 'ekran wyniku zbudowany z miejscem na ostrzeżenie'); assert.equal(visibleWarning(res), null);
  });

  test('ekran wyniku: nieudany zapis na mecie jest widoczny po pokazaniu ekranu i znika po udanym zapisie', async () => {
    const s = open({ ui: 'real' }); beginRace(s); s.store.mutexBusy = true;
    s.engine.crossFinish(result()); await tick(); s.engine.carTick(2);
    assert.equal(visibleWarning(s.ui.screens.result)?.text, ERR);
    assert.deepEqual(toasts(s.ui), [], 'bez zdublowanego toasta');
    s.store.mutexBusy = false; s.DA.changed({ cam: 3 }); await s.clock.advance(130);
    assert.equal(visibleWarning(s.ui.screens.result), null); assert.equal(s.diskJson().credits, s.DA.save.credits);
  });

  test('ekran wyniku: błąd zapisu, który wydarzył się już po pokazaniu ekranu, odsłania ostrzeżenie na żywo', async () => {
    const s = open({ ui: 'real' }); beginRace(s); s.engine.crossFinish(result()); await tick(); s.engine.carTick(2);
    assert.equal(visibleWarning(s.ui.screens.result), null);
    s.store.mutexBusy = true; s.DA.persistNow(); await tick();
    assert.equal(visibleWarning(s.ui.screens.result)?.text, ERR);
  });

  test('po restarcie nowy wynik nie dziedziczy ostrzeżenia ze starego', async () => {
    const s = open({ ui: 'real' }); beginRace(s); s.store.mutexBusy = true;
    s.engine.crossFinish(result()); await tick(); s.engine.carTick(2); assert.ok(visibleWarning(s.ui.screens.result));
    s.store.mutexBusy = false; s.DA.restart(); await tick();
    s.engine.crossFinish(result({ time: 50 })); await tick(); s.engine.carTick(2);
    assert.equal(visibleWarning(s.ui.screens.result), null); assert.equal(s.DA.result.saveFailed, false);
  });

  test('bez ekranu wyniku błąd zapisu jest toastem (widoczny w grze i menu)', async () => {
    const s = open({ ui: 'real' }); s.store.mutexBusy = true; s.DA.changed({ cam: 1 }); await s.clock.advance(130);
    assert.deepEqual(toasts(s.ui), [ERR]);
  });

  test('wyjście: komunikat o błędzie strony jest toastem', async () => {
    const s = open({ ui: 'real' }); beginRace(s); s.engine.drift.leavesaved = () => Promise.reject(new Error('x'));
    s.DA.quit('main'); await settle(); await tick();
    assert.deepEqual(toasts(s.ui), [ERR]); idle(s);
  });
});

describe('migracja ze starszych paczek w pełnym starcie gry', () => {
  test('profil z paczki 0.5.1 jest wczytany, skopiowany, ZIP nietknięty, ostrzeżeń brak', async () => {
    const s = open({ boot: false }); const f = s.putRelease('0.5.1', prof(5151)); s.engine.ready();
    assert.equal(s.DA.save.credits, 5151); assert.equal(s.DA.scr.profileWarning, ''); assert.equal(s.disk(), prof(5151)); assert.equal(fs.readFileSync(f, 'utf8'), prof(5151));
  });

  test('wybiera najnowszą starszą wersję i pomija wadliwą', async () => {
    const s = open({ boot: false }); const bad = s.putRelease('0.5.1', '{"credits":'); s.putRelease('0.4.12', prof(412)); s.putRelease('0.4.9', prof(49)); s.engine.ready();
    assert.equal(s.DA.save.credits, 412); assert.equal(fs.readFileSync(bad, 'utf8'), '{"credits":'); assert.equal(s.DA.scr.profileWarning, '');
  });

  test('wszystkie starsze wadliwe: ostrzeżenie o blokadzie ze ścieżką pierwszego, zapis zablokowany, pliki całe', async () => {
    const s = open({ boot: false }); const a = s.putRelease('0.5.1', 'x'); const b = s.putRelease('0.5.0', '[]'); s.engine.ready();
    assert.equal(s.DA.scr.profileWarning, WARN_BLOCK); assert.equal(s.DA.scr.profilePath, a);
    s.DA.changed({ cam: 1 }); await s.clock.advance(130);
    assert.deepEqual(toasts(s.ui), [ERR]); assert.equal(fs.existsSync(s.file), false);
    assert.equal(fs.readFileSync(a, 'utf8'), 'x'); assert.equal(fs.readFileSync(b, 'utf8'), '[]');
  });

  test('bieżący zapis obok gry wygrywa ze starszą paczką; zapis użytkownika wygrywa ze wszystkim i nie jest nadpisany', async () => {
    const a = open({ boot: false, legacy: { saved: prof(100) } }); a.putRelease('0.5.1', prof(51)); a.engine.ready(); assert.equal(a.DA.save.credits, 100);
    const b = open({ boot: false, files: { profil: prof(300) }, legacy: { saved: prof(100) } }); b.putRelease('0.5.1', prof(51)); b.engine.ready();
    assert.equal(b.DA.save.credits, 300); b.DA.changed({ cam: 2 }); await b.clock.advance(130); assert.equal(b.diskJson().credits, 300);
  });

  test('pełna ścieżka bez utraty danych: migracja → przejazd → wyjście → przeładowanie → ponowne wyjście; starsze wydania bez zmian', async () => {
    const s = open({ boot: false }); const old = s.putRelease('0.5.1', prof(2000)); const oldBytes = fs.readFileSync(old); s.engine.ready();
    beginRace(s); s.engine.crossFinish(result({ time: 58 })); await tick(); s.engine.carTick(2);
    const credits = s.DA.save.credits; assert.ok(credits > 2000);
    s.DA.quit('main'); await settle();
    s.engine.reloadPage();
    assert.equal(s.DA.save.credits, credits); assert.equal(s.DA.record('akiyama', 'time').time, 58);
    s.engine.windowCloseRequested(); await settle(); assert.equal(s.engine.exited, true);
    assert.deepEqual(fs.readFileSync(old), oldBytes, 'starsza paczka bez zmian'); assert.deepEqual(s.store.leftovers(), []); assert.equal(s.diskJson().credits, credits);
  });
});

describe('izolacja prób menu w pełnym starcie', () => {
  test('próba zapisuje w swoim katalogu i nie rusza profilu gracza', async () => {
    const s = open({ trial: true, files: {}, boot: false }); const real = path.join(s.dir, 'profil.json'); fs.mkdirSync(s.dir, { recursive: true }); fs.writeFileSync(real, prof(1234), 'utf8');
    s.engine.ready(); s.DA.changed({ cam: 5 }); await s.clock.advance(130);
    assert.match(s.file, /MenuTrials/); assert.equal(s.diskJson().settings.cam, 5); assert.equal(fs.readFileSync(real, 'utf8'), prof(1234));
  });

  test('przeładowanie strony w próbie zachowuje zapis próby', async () => {
    const s = open({ trial: true }); s.DA.changed({ cam: 6 }); await s.clock.advance(130);
    s.engine.reloadPage(); assert.equal(s.DA.save.settings.cam, 6);
  });

  test('próba nie migruje profilu ze starszych paczek ani z Saved', async () => {
    const s = open({ trial: true, boot: false, legacy: { saved: prof(777) } }); s.putRelease('0.5.1', prof(51)); s.engine.ready();
    assert.equal(s.DA.save.credits, 2500, 'domyślny profil próby'); assert.equal(s.DA.scr.profileWarning, '');
  });
});
