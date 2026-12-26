// Testy zapisu, awarii, migracji i uszkodzonego JSON na modelu Save/LoadProfile z DriftMenu.cpp (prawdziwy system plików, wstrzykiwane awarie).
// Uwaga: to model logiki w JS, nie skompilowany C++ (brak UE5.8). Zgodność modelu ze źródłem pilnuje profil-kontrakt.test.mjs.
import { test, describe, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { ProfileStore, isProfile, releaseVersion } from './profile-model.mjs';
import { tmpDir } from './harness.mjs';

const dirs = [];
afterEach(() => { while (dirs.length) fs.rmSync(dirs.pop(), { recursive: true, force: true }); });
const prof = (credits, extra = {}) => JSON.stringify({ credits, owned: ['s13x'], car: 's13x', records: {}, medals: {}, settings: {}, tunes: {}, ...extra });
const put = (file, text) => { fs.mkdirSync(path.dirname(file), { recursive: true }); fs.writeFileSync(file, text, 'utf8'); };
function make(opts = {}) {
  const base = tmpDir('zapis'); dirs.push(base);
  const dir = path.join(base, 'user', 'Saved'), legacy = [path.join(base, 'game', 'Saved'), path.join(base, 'project', 'Saved')];
  const parent = path.join(base, 'pakiety'), projectDir = path.join(parent, 'DRIFT-APEX-0.5.2-beta', 'DriftApex');
  const store = new ProfileStore({ dir, legacy, savedDir: legacy[0], releases: { parent, current: '0.5.2', projectDir }, ...opts });
  const rel = (v, text, mtime) => { const f = path.join(parent, `DRIFT-APEX-${v}-beta`, 'DriftApex', 'Saved', 'profil.json'); put(f, text); if (mtime) fs.utimesSync(f, mtime, mtime); return f; };
  return { base, dir, legacy, parent, projectDir, rel, store, file: store.target, read: () => fs.readFileSync(store.target, 'utf8'), has: () => fs.existsSync(store.target), names: () => (fs.existsSync(dir) ? fs.readdirSync(dir) : []) };
}
const loaded = (t, text) => { put(t.file, text); const r = t.store.load(); return r; };

describe('Save: zapis atomowy', () => {
  test('pierwszy zapis tworzy katalog i plik bez pozostałości .tmp', () => {
    const t = make();
    assert.equal(t.store.load(), '');
    assert.equal(t.store.save(prof(1)), true);
    assert.equal(t.read(), prof(1));
    assert.deepEqual(t.names(), ['profil.json']);
  });

  test('kolejne zapisy podmieniają plik i są odczytywalne po każdym kroku', () => {
    const t = make(); t.store.load();
    for (let i = 1; i <= 30; i++) { assert.equal(t.store.save(prof(i)), true); assert.equal(JSON.parse(t.read()).credits, i); }
    assert.deepEqual(t.names(), ['profil.json']);
  });

  test('zapis tego samego tekstu zwraca true bez zapisu pliku', () => {
    const t = make(); loaded(t, prof(5));
    const before = fs.statSync(t.file).mtimeMs; let wrote = 0;
    t.store.ops.writeFlushed = () => { wrote++; return true; };
    assert.equal(t.store.save(prof(5)), true);
    assert.equal(wrote, 0); assert.equal(fs.statSync(t.file).mtimeMs, before);
  });

  test('UTF-8 bez BOM, polskie znaki bez zmian', () => {
    const t = make(); t.store.load();
    const j = prof(1, { note: 'Zażółć gęślą jaźń ✓' });
    assert.equal(t.store.save(j), true);
    const bytes = fs.readFileSync(t.file);
    assert.notDeepEqual([...bytes.subarray(0, 3)], [0xef, 0xbb, 0xbf]);
    assert.equal(bytes.toString('utf8'), j);
  });

  test('odrzuca tekst, który nie jest profilem, i nie rusza pliku', () => {
    const t = make(); loaded(t, prof(7));
    for (const bad of ['', 'null', '{}', '[]', '{"credits":1}', '{"credits":1,"car":"a","owned":[]}', 'not json', '{"credits":1,"car":"a","owned":["a"],"records":5}']) {
      assert.equal(t.store.save(bad), false, JSON.stringify(bad));
    }
    assert.equal(t.read(), prof(7)); assert.deepEqual(t.names(), ['profil.json']);
  });
});

describe('awaria przy zapisie: stary plik zostaje', () => {
  test('przerwany zapis pliku tymczasowego (np. brak miejsca): oryginał nietknięty, .tmp usunięty, retry działa', () => {
    const t = make(); loaded(t, prof(100));
    const real = t.store.ops.writeFlushed;
    t.store.ops.writeFlushed = (p, text) => { fs.writeFileSync(p, text.slice(0, 10)); return false; };
    assert.equal(t.store.save(prof(200)), false);
    assert.equal(t.read(), prof(100)); assert.deepEqual(t.names(), ['profil.json']);
    t.store.ops.writeFlushed = real;
    assert.equal(t.store.save(prof(200)), true);
    assert.equal(JSON.parse(t.read()).credits, 200);
  });

  test('podmiana odmówiona (plik zajęty/chroniony): oryginał nietknięty, .tmp usunięty, kolejna próba przechodzi', () => {
    const t = make(); loaded(t, prof(100));
    const real = t.store.ops.move; let fail = 3;
    t.store.ops.move = (a, b, r) => (fail-- > 0 ? false : real(a, b, r));
    for (let i = 0; i < 3; i++) { assert.equal(t.store.save(prof(300)), false); assert.equal(t.read(), prof(100)); assert.deepEqual(t.names(), ['profil.json']); }
    assert.equal(t.store.save(prof(300)), true);
    assert.equal(JSON.parse(t.read()).credits, 300);
  });

  test('nie da się utworzyć katalogu: false, bez śladów', () => {
    const t = make(); t.store.load();
    t.store.ops.mkdir = () => false;
    assert.equal(t.store.save(prof(1)), false);
    assert.equal(t.has(), false); assert.deepEqual(t.names(), []);
  });

  test('po nieudanym zapisie stan "na dysku" się nie zmienia (kolejny zapis nadal porównuje z prawdziwym plikiem)', () => {
    const t = make(); loaded(t, prof(100));
    t.store.ops.move = () => false;
    t.store.save(prof(150));
    assert.equal(t.store.onDisk, prof(100));
  });

  test('zajęty mutex Local\\DriftApexProfileSave (>100 ms): zapis odrzucony, plik nietknięty', () => {
    const t = make(); loaded(t, prof(100)); t.store.mutexBusy = true;
    assert.equal(t.store.save(prof(500)), false); assert.equal(t.read(), prof(100));
    t.store.mutexBusy = false; assert.equal(t.store.save(prof(500)), true);
  });
});

describe('nowszy zapis nie jest nadpisywany', () => {
  test('plik zmieniony poza grą po wczytaniu: zapis odrzucony, cudzy plik zostaje', () => {
    const t = make(); loaded(t, prof(100));
    fs.writeFileSync(t.file, prof(999), 'utf8'); // druga sesja
    assert.equal(t.store.save(prof(150)), false);
    assert.equal(t.read(), prof(999));
    assert.deepEqual(t.names(), ['profil.json']);
  });

  test('plik usunięty poza grą po wczytaniu: zapis odrzucony (nie odtwarza po cichu)', () => {
    const t = make(); loaded(t, prof(100)); fs.rmSync(t.file);
    assert.equal(t.store.save(prof(150)), false); assert.equal(t.has(), false);
  });

  test('pierwszy zapis (brak profilu przy starcie), a w międzyczasie inna sesja stworzyła plik: nie nadpisuje', () => {
    const t = make(); t.store.load();
    t.store.beforeMove = () => put(t.file, prof(4242));
    assert.equal(t.store.save(prof(1)), false);
    assert.equal(t.read(), prof(4242)); assert.deepEqual(t.names(), ['profil.json']);
  });

  test('własny poprzedni zapis nie jest uznany za "zmianę z zewnątrz"', () => {
    const t = make(); t.store.load();
    assert.equal(t.store.save(prof(1)), true); assert.equal(t.store.save(prof(2)), true); assert.equal(t.store.save(prof(3)), true);
  });

  test('dwie sesje na jednym pliku: wygrywa ta, która zapisała pierwsza, druga dostaje false i nic nie psuje', () => {
    const a = make(); loaded(a, prof(10));
    const b = new ProfileStore({ dir: a.dir, legacy: a.legacy }); b.load();
    assert.equal(b.save(prof(20)), true);
    assert.equal(a.store.save(prof(30)), false);
    assert.equal(JSON.parse(a.read()).credits, 20);
  });
});

describe('uszkodzony JSON i nieprawidłowy profil przy wczytaniu', () => {
  const bads = { 'urwany JSON': '{"credits": 5, "car": "s13', 'puste': '', 'śmieci': '\u0000\u0001garbage', 'tablica': '[]', 'null': 'null', 'brak owned': '{"credits":1,"car":"a"}', 'owned puste': '{"credits":1,"car":"a","owned":[]}', 'credits tekst': '{"credits":"1","car":"a","owned":["a"]}', 'owned liczby': '{"credits":1,"car":"a","owned":[1]}', 'records tablica': '{"credits":1,"car":"a","owned":["a"],"records":[]}', 'settings null': '{"credits":1,"car":"a","owned":["a"],"settings":null}' };
  for (const [name, text] of Object.entries(bads)) {
    test(`${name}: plik zachowany, zapis zablokowany, zwraca pusty profil`, () => {
      const t = make(); put(t.file, text);
      assert.equal(t.store.load(), '');
      assert.equal(t.store.blocked, true); assert.equal(t.store.warning, true);
      assert.equal(t.store.save(prof(1)), false);
      assert.equal(t.read(), text);
      assert.deepEqual(t.names(), ['profil.json'], 'bez kopii profil-uszkodzony.json i bez .tmp');
    });
  }

  test('katalog w miejscu profilu: zablokowany, nic nie ginie', () => {
    const t = make(); fs.mkdirSync(t.file, { recursive: true });
    assert.equal(t.store.load(), ''); assert.equal(t.store.blocked, true);
    assert.equal(t.store.save(prof(1)), false); assert.equal(fs.statSync(t.file).isDirectory(), true);
  });

  test('uszkodzony profil użytkownika blokuje też migrację: poprawny stary zapis nie jest używany ani kopiowany', () => {
    const t = make(); put(t.file, '{oops'); put(path.join(t.legacy[0], 'profil.json'), prof(999));
    assert.equal(t.store.load(), ''); assert.equal(t.store.blocked, true);
    assert.equal(t.read(), '{oops');
  });

  test('poprawny profil: wczytany, odblokowany, ostrzeżeń brak', () => {
    const t = make(); assert.equal(loaded(t, prof(77)), prof(77));
    assert.equal(t.store.blocked, false); assert.equal(t.store.warning, false);
  });

  test('isProfile: granice walidatora', () => {
    assert.equal(isProfile(prof(0)), true);
    assert.equal(isProfile('{"credits":0,"car":"","owned":["x"]}'), true);
    assert.equal(isProfile('{"credits":1,"car":"a","owned":["a"],"tunes":{}}'), true);
    assert.equal(isProfile('{"credits":null,"car":"a","owned":["a"]}'), false);
  });
});

describe('migracja z przenośnego zapisu', () => {
  test('stary zapis z Saved obok gry: wczytany i skopiowany do katalogu użytkownika, oryginał zostaje', () => {
    const t = make(); const old = path.join(t.legacy[0], 'profil.json'); put(old, prof(555));
    assert.equal(t.store.load(), prof(555));
    assert.equal(t.read(), prof(555)); assert.equal(fs.readFileSync(old, 'utf8'), prof(555));
    assert.equal(t.store.warning, false); assert.equal(t.store.onDisk, prof(555));
  });

  test('drugi stary katalog (Project/Saved) działa, gdy pierwszego brak; przy obu wygrywa pierwszy', () => {
    const only = make(); put(path.join(only.legacy[1], 'profil.json'), prof(2));
    assert.equal(only.store.load(), prof(2));
    const both = make(); put(path.join(both.legacy[0], 'profil.json'), prof(1)); put(path.join(both.legacy[1], 'profil.json'), prof(2));
    assert.equal(both.store.load(), prof(1)); assert.equal(both.read(), prof(1));
  });

  test('istniejący zapis użytkownika nie jest nadpisywany starszym przenośnym', () => {
    const t = make(); put(t.file, prof(9000)); put(path.join(t.legacy[0], 'profil.json'), prof(1));
    assert.equal(t.store.load(), prof(9000));
    assert.equal(t.read(), prof(9000));
    assert.equal(t.store.save(prof(9100)), true); assert.equal(JSON.parse(t.read()).credits, 9100);
    assert.equal(fs.readFileSync(path.join(t.legacy[0], 'profil.json'), 'utf8'), prof(1));
  });

  test('nowszy zapis pojawia się w trakcie migracji: migracja go nie nadpisuje, sesja dostaje ten nowszy profil', () => {
    const t = make(); put(path.join(t.legacy[0], 'profil.json'), prof(1));
    t.store.beforeMove = () => put(t.file, prof(8888));
    assert.equal(t.store.load(), prof(8888), 'wczytany zostaje nowszy zapis, a nie przenośny');
    assert.equal(t.read(), prof(8888), 'cudzy nowszy zapis zostaje');
    assert.equal(t.store.warning, false); assert.equal(t.store.blocked, false);
    t.store.beforeMove = null;
    assert.equal(t.store.save(prof(8889)), true, 'dalej pracuje na nowszym pliku');
    assert.equal(JSON.parse(t.read()).credits, 8889);
  });

  test('kopiowanie się nie udało: profil działa w sesji, ostrzeżenie, oryginał i brak pliku docelowego', () => {
    const t = make(); const old = path.join(t.legacy[0], 'profil.json'); put(old, prof(5));
    t.store.ops.move = () => false;
    assert.equal(t.store.load(), prof(5));
    assert.equal(t.store.warning, true); assert.equal(t.store.blocked, false);
    assert.equal(t.has(), false); assert.equal(fs.readFileSync(old, 'utf8'), prof(5)); assert.deepEqual(t.names(), []);
  });

  test('po nieudanej migracji kolejny zapis (retry) tworzy plik docelowy', () => {
    const t = make(); put(path.join(t.legacy[0], 'profil.json'), prof(5));
    const real = t.store.ops.move; t.store.ops.move = () => false; t.store.load(); t.store.ops.move = real;
    assert.equal(t.store.save(prof(6)), true); assert.equal(JSON.parse(t.read()).credits, 6);
  });

  test('uszkodzony stary zapis: nic nie kopiuje, zapis zablokowany, oryginał bez zmian', () => {
    const t = make(); const old = path.join(t.legacy[0], 'profil.json'); put(old, '{"credits":');
    assert.equal(t.store.load(), ''); assert.equal(t.store.blocked, true);
    assert.equal(t.has(), false); assert.equal(fs.readFileSync(old, 'utf8'), '{"credits":');
    assert.equal(t.store.save(prof(1)), false); assert.equal(t.has(), false);
  });

  test('uszkodzony pierwszy stary zapis jest pomijany (plik zostaje), a poprawny drugi wczytany bez blokady', () => {
    const t = make(); put(path.join(t.legacy[0], 'profil.json'), 'x'); put(path.join(t.legacy[1], 'profil.json'), prof(3));
    assert.equal(t.store.load(), prof(3)); assert.equal(t.store.blocked, false);
    assert.equal(fs.readFileSync(path.join(t.legacy[0], 'profil.json'), 'utf8'), 'x', 'uszkodzony oryginał nietknięty');
    assert.equal(t.read(), prof(3));
  });

  test('ścieżka starego zapisu równa docelowej jest pomijana (bez pętli i bez kopiowania na siebie)', () => {
    const base = tmpDir('zapis'); dirs.push(base); const dir = path.join(base, 'Saved');
    const store = new ProfileStore({ dir, legacy: [dir] }); put(store.target, prof(4));
    assert.equal(store.load(), prof(4)); assert.equal(fs.readFileSync(store.target, 'utf8'), prof(4));
  });

  test('próba menu (-DriftMenu) bez -DriftKeep zaczyna od pustego profilu i nie migruje', () => {
    const t = make({ trial: true, userDir: true }); put(t.file, prof(1)); put(path.join(t.legacy[0], 'proba.json'), prof(2));
    assert.equal(t.store.load(), ''); assert.equal(t.read(), prof(1));
    const k = make({ trial: true, userDir: true, keep: true }); put(k.file, prof(3));
    assert.equal(k.store.load(), prof(3));
  });
});

describe('retry', () => {
  test('seria nieudanych zapisów, potem udany: dysk ma ostatni stan, brak śmieci', () => {
    const t = make(); loaded(t, prof(1));
    const real = t.store.ops.move; let n = 0;
    t.store.ops.move = (a, b, r) => (++n <= 5 ? false : real(a, b, r));
    const results = []; for (let i = 2; i <= 8; i++) results.push(t.store.save(prof(i)));
    assert.deepEqual(results, [false, false, false, false, false, true, true]);
    assert.equal(JSON.parse(t.read()).credits, 8); assert.deepEqual(t.names(), ['profil.json']);
  });

  test('zapis po usunięciu blokady zapisu (mutex) i po naprawie katalogu', () => {
    const t = make(); loaded(t, prof(1));
    t.store.mutexBusy = true; assert.equal(t.store.save(prof(2)), false);
    t.store.mutexBusy = false; assert.equal(t.store.save(prof(2)), true);
  });
});

describe('migracja ze starszych paczek ZIP (DRIFT-APEX-<wersja>-beta obok bieżącej)', () => {
  const orig = (t) => (t.has() ? t.read() : null);

  test('starszy profil z paczki 0.5.1 zostaje wczytany i skopiowany; oryginał nietknięty', () => {
    const t = make(); const f = t.rel('0.5.1', prof(51));
    assert.equal(t.store.load(), prof(51)); assert.equal(t.read(), prof(51)); assert.equal(fs.readFileSync(f, 'utf8'), prof(51));
    assert.equal(t.store.warning, false);
  });

  test('wybór wersji jest liczbowy, nie tekstowy: 0.4.12 > 0.4.9, a 0.5.1 > 0.5 (=0.5.0) > 0.4.12', () => {
    const a = make(); a.rel('0.4.9', prof(49)); a.rel('0.4.12', prof(412));
    assert.equal(a.store.load(), prof(412));
    const b = make(); b.rel('0.5', prof(50)); b.rel('0.4.12', prof(412)); b.rel('0.5.1', prof(51));
    assert.equal(b.store.load(), prof(51));
    const c = make(); c.rel('0.5', prof(50)); c.rel('0.4.12', prof(412));
    assert.equal(c.store.load(), prof(50), '0.5 jest starsze od 0.5.2 i nowsze od 0.4.12');
  });

  test('paczki o tej samej lub nowszej wersji, a także własna paczka, są pomijane', () => {
    const t = make(); t.rel('0.5.2', prof(52)); t.rel('0.5.3', prof(53)); t.rel('0.6.0', prof(60)); t.rel('1.0', prof(100)); t.rel('0.5.10', prof(510));
    assert.deepEqual(t.store.previousReleaseProfiles(), []);
    assert.equal(t.store.load(), ''); assert.equal(t.has(), false);
  });

  test('własna paczka o nazwie starszej wersji nie jest swoim własnym "poprzednim wydaniem"', () => {
    const base = tmpDir('zapis'); dirs.push(base);
    const parent = path.join(base, 'pakiety'), projectDir = path.join(parent, 'DRIFT-APEX-0.5.1-beta', 'DriftApex');
    const store = new ProfileStore({ dir: path.join(base, 'user'), releases: { parent, current: '0.5.2', projectDir } });
    put(path.join(projectDir, 'Saved', 'profil.json'), prof(1)); put(path.join(parent, 'DRIFT-APEX-0.5.0-beta', 'DriftApex', 'Saved', 'profil.json'), prof(2));
    assert.deepEqual(store.previousReleaseProfiles().map((p) => path.basename(path.dirname(path.dirname(path.dirname(p))))), ['DRIFT-APEX-0.5.0-beta']);
  });

  test('nazwy spoza formatu wersji są ignorowane (litery, za dużo/mało członów, puste człony, za duże liczby, brak -beta)', () => {
    const t = make();
    for (const v of ['abc', '1', '0.5.', '.5', '0.5.1.1', '0.x', '0.5.-1', '0.70000', '0.5.99999', '0.123456', '0.5.1a', ' 0.5.1']) t.rel(v, prof(9));
    put(path.join(t.parent, 'DRIFT-APEX-0.4.0', 'DriftApex', 'Saved', 'profil.json'), prof(9)); // bez -beta
    put(path.join(t.parent, 'inna-0.4.0-beta', 'DriftApex', 'Saved', 'profil.json'), prof(9));    // zły prefiks
    assert.deepEqual(t.store.previousReleaseProfiles(), []);
    assert.equal(t.store.load(), '');
  });

  test('releaseVersion: granice klucza wersji', () => {
    assert.equal(releaseVersion('0.5'), releaseVersion('0.5.0'));
    assert.ok(releaseVersion('0.5.10') > releaseVersion('0.5.9'));
    assert.ok(releaseVersion('0.10.0') > releaseVersion('0.9.99'));
    assert.ok(releaseVersion('65535.65535.65535') > releaseVersion('65535.65535.65534'));
    assert.equal(releaseVersion('65536.0'), null); assert.equal(releaseVersion('1.2.3.4'), null); assert.equal(releaseVersion(''), null);
  });

  test('nieczytelna wersja bieżąca (ini) wyłącza skanowanie starszych paczek', () => {
    const t = make({ releases: { parent: path.join(tmpDir('zapis'), 'x'), current: 'nie-wersja', projectDir: path.join(tmpDir('zapis'), 'a', 'b') } });
    assert.deepEqual(t.store.previousReleaseProfiles(), []);
  });

  test('remis wersji (0.5 i 0.5.0): wygrywa nowszy plik, potem ścieżka', () => {
    const t = make(); const old = new Date('2026-01-01'), fresh = new Date('2026-06-01');
    t.rel('0.5', prof(1), old); t.rel('0.5.0', prof(2), fresh);
    assert.equal(t.store.load(), prof(2));
    const u = make(); u.rel('0.5', prof(1), fresh); u.rel('0.5.0', prof(2), old);
    assert.equal(u.store.load(), prof(1));
  });

  test('priorytet bieżącego: Saved bieżącej paczki i obok gry wygrywają ze starszymi ZIP-ami, a zapis użytkownika z wszystkim', () => {
    const a = make(); put(path.join(a.legacy[0], 'profil.json'), prof(100)); a.rel('0.5.1', prof(51));
    assert.equal(a.store.load(), prof(100));
    const b = make(); put(path.join(b.legacy[1], 'profil.json'), prof(200)); b.rel('0.5.1', prof(51));
    assert.equal(b.store.load(), prof(200));
    const c = make(); put(c.file, prof(300)); c.rel('0.5.1', prof(51)); put(path.join(c.legacy[0], 'profil.json'), prof(100));
    assert.equal(c.store.load(), prof(300)); assert.equal(c.read(), prof(300));
  });

  test('wadliwy najnowszy profil: pomijany (zostaje na dysku), używany jest następny poprawny; blokady nie ma', () => {
    const t = make(); const bad = t.rel('0.5.1', '{"credits":'); t.rel('0.5.0', prof(50));
    assert.equal(t.store.load(), prof(50)); assert.equal(t.store.blocked, false); assert.equal(t.read(), prof(50));
    assert.equal(fs.readFileSync(bad, 'utf8'), '{"credits":');
  });

  test('wszystkie starsze profile wadliwe: blokada zapisu, ścieżka pierwszego wadliwego (wg priorytetu), nic nie powstaje', () => {
    const t = make(); const a = t.rel('0.5.1', 'x'); const b = t.rel('0.5.0', '[]');
    assert.equal(t.store.load(), ''); assert.equal(t.store.blocked, true); assert.equal(t.store.warning, true);
    assert.equal(t.store.warningPath, a); assert.equal(t.has(), false);
    assert.equal(fs.readFileSync(a, 'utf8'), 'x'); assert.equal(fs.readFileSync(b, 'utf8'), '[]');
    assert.equal(t.store.save(prof(1)), false);
  });

  test('wadliwy bieżący (Saved) przed poprawnym ZIP-em: wybrany ZIP, wadliwy zostaje', () => {
    const t = make(); const bad = path.join(t.legacy[0], 'profil.json'); put(bad, 'zly'); t.rel('0.5.1', prof(51));
    assert.equal(t.store.load(), prof(51)); assert.equal(fs.readFileSync(bad, 'utf8'), 'zly');
  });

  test('katalog zamiast pliku profil.json w starszej paczce traktowany jak wadliwy, nie jak brak', () => {
    const t = make(); fs.mkdirSync(path.join(t.parent, 'DRIFT-APEX-0.5.1-beta', 'DriftApex', 'Saved', 'profil.json'), { recursive: true });
    assert.equal(t.store.load(), ''); assert.equal(t.store.blocked, true);
  });

  test('paczka bez Saved/profil.json jest pomijana i nie blokuje', () => {
    const t = make(); fs.mkdirSync(path.join(t.parent, 'DRIFT-APEX-0.5.1-beta', 'DriftApex'), { recursive: true }); t.rel('0.5.0', prof(50));
    assert.equal(t.store.load(), prof(50)); assert.equal(t.store.blocked, false);
  });

  test('nieudana kopia do katalogu użytkownika: ostrzeżenie ze ścieżką ZIP-a, sesja ma profil, oryginał i brak pliku docelowego', () => {
    const t = make(); const f = t.rel('0.5.1', prof(51)); t.store.ops.move = () => false;
    assert.equal(t.store.load(), prof(51)); assert.equal(t.store.warning, true); assert.equal(t.store.blocked, false);
    assert.equal(t.store.warningPath, f); assert.equal(t.has(), false); assert.deepEqual(t.names(), []);
  });

  test('nowszy zapis pojawia się podczas kopiowania ze ZIP-a: wczytany jest ten nowszy, a nie ZIP', () => {
    const t = make(); t.rel('0.5.1', prof(51)); t.store.beforeMove = () => put(t.file, prof(7777));
    assert.equal(t.store.load(), prof(7777)); assert.equal(t.read(), prof(7777)); assert.equal(t.store.warning, false);
  });

  test('migracja niczego nie zmienia w starszych paczkach (bajty i czasy plików)', () => {
    const t = make(); const fs1 = [t.rel('0.5.1', prof(51)), t.rel('0.5.0', prof(50)), t.rel('0.4.9', 'zepsuty')];
    const before = fs1.map((f) => [fs.readFileSync(f, 'utf8'), fs.statSync(f).mtimeMs]);
    t.store.load(); t.store.save(prof(52)); t.store.save(prof(53));
    assert.deepEqual(fs1.map((f) => [fs.readFileSync(f, 'utf8'), fs.statSync(f).mtimeMs]), before);
  });

  test('po migracji kolejne starty czytają już tylko zapis użytkownika (ZIP nie wraca)', () => {
    const t = make(); t.rel('0.5.1', prof(51)); t.store.load(); t.store.save(prof(99));
    const again = new ProfileStore({ dir: t.dir, legacy: t.legacy, releases: t.store.releases });
    assert.equal(again.load(), prof(99));
  });
});

describe('izolacja prób menu (-DriftMenu)', () => {
  test('profil próby leży w Saved/MenuTrials/<guid>/proba.json, osobny dla każdej próby', () => {
    const a = make({ trial: true }), b = make({ trial: true, savedDir: path.join(a.base, 'game', 'Saved') });
    assert.match(a.file, /MenuTrials[\\/][0-9a-f]{32}[\\/]proba\.json$/);
    const c = new ProfileStore({ dir: a.dir, trial: true, savedDir: path.join(a.base, 'game', 'Saved') }), d = new ProfileStore({ dir: a.dir, trial: true, savedDir: path.join(a.base, 'game', 'Saved') });
    assert.notEqual(c.target, d.target); assert.ok(b.file.includes('MenuTrials'));
  });

  test('próba nie dotyka profilu gracza ani zapisów w starych miejscach', () => {
    const t = make({ trial: true }); const real = path.join(t.dir, 'profil.json'); put(real, prof(1000)); put(path.join(t.legacy[0], 'profil.json'), prof(2));
    t.rel('0.5.1', prof(51));
    assert.equal(t.store.load(), ''); assert.equal(t.store.save(prof(5)), true); assert.equal(t.store.save(prof(6)), true);
    assert.equal(fs.readFileSync(real, 'utf8'), prof(1000)); assert.equal(fs.readFileSync(path.join(t.legacy[0], 'profil.json'), 'utf8'), prof(2));
    assert.equal(path.basename(t.file), 'proba.json'); assert.ok(!t.file.startsWith(t.dir), 'poza katalogiem użytkownika');
  });

  test('dwie równoległe próby zapisują niezależnie, bez konfliktu "profil zmienił się poza grą"', () => {
    const t = make({ trial: true }); const sd = path.join(t.base, 'game', 'Saved');
    const A = new ProfileStore({ dir: t.dir, trial: true, savedDir: sd }), B = new ProfileStore({ dir: t.dir, trial: true, savedDir: sd });
    A.load(); B.load();
    for (let i = 1; i <= 5; i++) { assert.equal(A.save(prof(i)), true); assert.equal(B.save(prof(100 + i)), true); }
    assert.equal(JSON.parse(fs.readFileSync(A.target, 'utf8')).credits, 5); assert.equal(JSON.parse(fs.readFileSync(B.target, 'utf8')).credits, 105);
  });

  test('próba nigdy nie migruje (nawet z proba.json w starym miejscu) i nie tworzy plików przy samym wczytaniu', () => {
    const t = make({ trial: true }); put(path.join(t.legacy[0], 'proba.json'), prof(2)); t.rel('0.5.1', prof(51));
    assert.equal(t.store.load(), ''); assert.equal(t.has(), false);
  });

  test('przeładowanie strony w próbie: zapis próby jest wczytany (nie "świeży"), a nowy start jest świeży', () => {
    const t = make({ trial: true }); t.store.load(); t.store.save(prof(42));
    t.store.booted = true; assert.equal(t.store.load(), prof(42), 'po przeładowaniu strony próba widzi swój zapis');
    const fresh = new ProfileStore({ dir: t.dir, trial: true, savedDir: path.join(t.base, 'game', 'Saved'), guid: t.store.guid });
    assert.equal(fresh.load(), '', 'nowy start tego samego pliku zaczyna od pustego profilu');
    assert.equal(fresh.save(prof(1)), true, 'a zapis nadpisuje zapis próby');
  });

  test('-UserDir: proba.json leży bezpośrednio w katalogu zapisu, -DriftKeep zachowuje poprzedni profil', () => {
    const k = make({ trial: true, userDir: true, keep: true }); put(k.file, prof(9)); assert.equal(path.dirname(k.file), k.dir);
    assert.equal(k.store.load(), prof(9));
    const f = make({ trial: true, userDir: true }); put(f.file, prof(9)); assert.equal(f.store.load(), '');
  });

  test('uszkodzony proba.json (-UserDir): blokada i ścieżka, plik zachowany', () => {
    const t = make({ trial: true, userDir: true }); put(t.file, 'zly');
    t.store.load(); assert.equal(t.store.blocked, true); assert.equal(t.store.warningPath, t.file); assert.equal(t.read(), 'zly');
  });
});

describe('przeładowanie strony: stan wczytania jest odświeżany', () => {
  test('naprawiony poza grą plik odblokowuje zapis po ponownym wczytaniu', () => {
    const t = make(); put(t.file, 'zly'); t.store.load(); assert.equal(t.store.blocked, true);
    put(t.file, prof(5));
    assert.equal(t.store.load(), prof(5)); assert.equal(t.store.blocked, false); assert.equal(t.store.warning, false); assert.equal(t.store.warningPath, '');
    assert.equal(t.store.save(prof(6)), true);
  });
  test('plik zmieniony poza grą jest przyjęty przy ponownym wczytaniu (zapis znów przechodzi)', () => {
    const t = make(); put(t.file, prof(1)); t.store.load();
    put(t.file, prof(2)); assert.equal(t.store.save(prof(3)), false);
    t.store.load(); assert.equal(t.store.save(prof(3)), true);
  });
  test('brak katalogu profilu użytkownika (UserSettingsDir puste): blokada, bez ścieżki, zapis niemożliwy', () => {
    const t = make({ noUserDir: true });
    assert.equal(t.store.load(), ''); assert.equal(t.store.blocked, true); assert.equal(t.store.warningPath, '');
    assert.equal(t.store.save(prof(1)), false);
  });
});

describe('brak utraty danych (losowe sekwencje zdarzeń, ziarna 1–60)', () => {
  const rng = (seed) => { let x = seed >>> 0; return () => ((x = (Math.imul(x, 1664525) + 1013904223) >>> 0) / 2 ** 32); };
  for (let seed = 1; seed <= 60; seed++) {
    test(`ziarno ${seed}`, () => {
      const r = rng(seed * 7919), pick = (a) => a[Math.floor(r() * a.length)];
      const t = make(); const protectedFiles = new Map();
      const plant = (f, kind, n) => { if (kind === 'brak') return; const text = kind === 'ok' ? prof(n) : pick(['{"credits":', '[]', 'x', '']); put(f, text); protectedFiles.set(f, text); };
      plant(t.file, pick(['brak', 'ok', 'zly']), 1);
      plant(path.join(t.legacy[0], 'profil.json'), pick(['brak', 'ok', 'zly']), 2);
      plant(path.join(t.legacy[1], 'profil.json'), pick(['brak', 'ok', 'zly']), 3);
      for (const [v, n] of [['0.5.1', 51], ['0.5.0', 50], ['0.4.9', 49]]) { const k = pick(['brak', 'ok', 'zly']); if (k !== 'brak') plant(t.rel(v, 'tmp'), k, n); }
      const targetOriginal = protectedFiles.get(t.file) ?? null; protectedFiles.delete(t.file);
      const frozen = new Map([...protectedFiles]);
      const hadProfile = () => t.has() && isProfile(t.read());
      let expected = t.has() ? t.read() : null;

      const checkProtected = () => { for (const [f, text] of frozen) assert.equal(fs.readFileSync(f, 'utf8'), text, `oryginał zmieniony: ${f}`); };
      const checkNoTmp = () => assert.deepEqual(t.store.leftovers(), [], 'pozostał plik .tmp');
      const loadStep = () => {
        const before = t.has() ? t.read() : null; const text = t.store.load();
        if (before === null && t.has()) { assert.equal(t.read(), text, 'migracja skopiowała co innego niż zwróciła'); assert.ok([...frozen.values()].includes(text), 'skopiowano tekst spoza starych zapisów'); }
        else assert.equal(t.has() ? t.read() : null, before, 'wczytanie zmieniło plik docelowy');
        if (before !== null && !isProfile(before)) { assert.equal(t.store.blocked, true, 'uszkodzony cel musi blokować'); assert.equal(text, ''); }
        expected = t.has() ? t.read() : null;
      };
      loadStep();
      for (let i = 0; i < 25; i++) {
        const op = pick(['save', 'save', 'save', 'external', 'reload', 'failmove', 'failwrite', 'mutex']);
        if (op === 'save') {
          const json = prof(Math.floor(r() * 1e6)); const before = t.has() ? t.read() : null; const ok = t.store.save(json);
          if (ok) { assert.equal(t.read(), json); expected = json; } else assert.equal(t.has() ? t.read() : null, before, 'nieudany zapis zmienił plik');
        } else if (op === 'external' && !(targetOriginal !== null && !isProfile(targetOriginal) && expected === targetOriginal)) { const j = prof(-1 - Math.floor(r() * 1000)); put(t.file, j); expected = j; }
        else if (op === 'reload') loadStep();
        else if (op === 'failmove') { const real = t.store.ops.move; t.store.ops.move = () => { t.store.ops.move = real; return false; }; }
        else if (op === 'failwrite') { const real = t.store.ops.writeFlushed; t.store.ops.writeFlushed = (p, x) => { t.store.ops.writeFlushed = real; fs.writeFileSync(p, x.slice(0, 5)); return false; }; }
        else if (op === 'mutex') { t.store.mutexBusy = true; assert.equal(t.store.save(prof(5)), false); t.store.mutexBusy = false; }
        assert.equal(t.has() ? t.read() : null, expected, `stan pliku rozjechał się po ${op}`);
        checkProtected(); checkNoTmp();
      }
      if (targetOriginal !== null && !isProfile(targetOriginal) && expected === targetOriginal) assert.equal(t.read(), targetOriginal, 'uszkodzony profil użytkownika zachowany');
    });
  }
});
