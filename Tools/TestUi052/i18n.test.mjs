// Testy UI 0.5.2: lokalizacja (13 języków), pokrycie napisów z C++ i JS, glify czcionek HUD, wykrywanie japońskiego.
// Uruchomienie z folderu UE5/DriftApex:  node --test "Tools/TestUi052/*.test.mjs"
import { test, describe } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { execFileSync } from 'node:child_process';
import { read, P, parseRows, parseMore, bundleTable, hudDict, LANGS, missingInBundled, textWidth, S700, S800, B500, B600 } from './lib.mjs';

const html = read('Content', 'Web', 'menu.html');
const table = bundleTable();
const { dups } = parseRows(html);
const gitHead = (() => { try { return execFileSync('git', ['-C', P('.'), 'show', 'HEAD:Content/Web/menu.html'], { encoding: 'utf8', maxBuffer: 1e8, stdio: ['ignore', 'pipe', 'ignore'] }).replace(/\r\n/g, '\n'); } catch { return null; } })();
const more = parseMore();
const cppFiles = fs.readdirSync(P('Source', 'DriftApex')).filter((f) => f.endsWith('.cpp') || f.endsWith('.h'));
const cpp = Object.fromEntries(cppFiles.map((f) => [f, read('Source', 'DriftApex', f)]));
const unesc = (s) => s.replace(/\\u([0-9a-fA-F]{4})/g, (_, h) => String.fromCharCode(parseInt(h, 16))).replace(/\\"/g, '"').replace(/\\'/g, "'");
const COL = Object.fromEntries(LANGS.slice(1).map((l, i) => [l, i])); // kolumna wersji w tabeli
const script = { en: /^[\x00-\x7F\u2014\u2013\u2212\u00B0\u25A1\u00D7\u2026]*$/, uk: /[\u0400-\u04FF]/, ru: /[\u0400-\u04FF]/, ja: /[\u3040-\u30FF\u4E00-\u9FFF]/, ko: /[\uAC00-\uD7AF]/, zh: /[\u4E00-\u9FFF]/ };

describe('Web/strings.js: dodatki 0.5.2', () => {
  test('każdy wpis ma dokładnie 12 wersji i parzystą liczbę wierszy', () => { assert.deepEqual(more.bad, []); assert.ok(more.pairs.length >= 15); });
  test('żaden wpis nie ma pustej wersji ani spacji na brzegach', () => {
    for (const [k, v] of more.pairs) { assert.equal(k, k.trim(), 'klucz: ' + k); v.forEach((x, i) => { assert.ok(x.length > 0, `${k} [${i}] puste`); assert.equal(x, x.trim(), `${k} [${i}] spacje na brzegu`); }); }
  });
  test('klucze dodatków nie powtarzają się w obrębie strings.js', () => { const k = more.pairs.map((p) => p[0]); assert.deepEqual(k.filter((x, i) => k.indexOf(x) !== i), []); });
  test('paczka menu.html zawiera każdą parę ze strings.js dokładnie tak, jak jest w źródle (paczka nie jest nieświeża)', () => {
    const miss = more.pairs.filter(([k, v]) => !html.includes(`\n${k}\n${v.join('|')}\n`)).map((p) => p[0]); assert.deepEqual(miss, []);
  });
  test('kolejność kolumn: en/uk/ru/ja/ko/zh mają właściwe pismo (ja: kana albo kanji, a w całym zestawie jest kana)', () => {
    for (const [k, v] of more.pairs) for (const [l, re] of Object.entries(script)) assert.match(v[COL[l] - 0], re, `${k} [${l}]: ${v[COL[l]]}`);
    for (const [k, v] of more.pairs) assert.ok(!/[\u3040-\u30FF]/.test(v[COL.zh]), `chiński z kaną: ${k}`);
    assert.ok(more.pairs.some(([, v]) => /[\u3040-\u30FF]/.test(v[COL.ja])), 'japoński bez kany: bKana nie zadziała');
  });
  test('zachowane znaczniki: {0}, znak □ oraz liczby', () => {
    for (const [k, v] of more.pairs) { for (const tag of ['{0}', '\u25A1']) if (k.includes(tag)) v.forEach((x, i) => assert.ok(x.includes(tag), `${k} [${i}] gubi ${tag}`)); for (const n of k.match(/\d+/g) ?? []) v.forEach((x, i) => assert.ok(x.includes(n), `${k} [${i}] gubi ${n}`)); }
  });
  test('wersja angielska różni się od polskiej tam, gdzie klucz jest zdaniem', () => {
    for (const [k, v] of more.pairs) if (k.split(' ').length > 3) assert.notEqual(v[0], k, k);
  });
});

describe('tabela w menu.html (to, co dostaje gra)', () => {
  test('ma kilkaset wpisów i każdy ma 12 wersji', () => { assert.ok(table.size > 350); for (const [k, v] of table) assert.equal(v.length, 12, k); });
  test('klucze nie powtarzają się: dodatki z strings.js nadpisują wpisy oryginału, więc w paczce każdy klucz występuje dokładnie raz', () => { assert.deepEqual(dups, []); });
  test('dedupe zachowuje efektywną treść: względem HEAD nie zginął żaden klucz i żaden z 12 wariantów się nie zmienił (wygrywał późniejszy wpis, tak jak teraz)', { skip: !gitHead && 'brak git/HEAD' }, () => {
    const old = parseRows(gitHead); assert.ok(old.rows.size > 350); const lost = [...old.rows.keys()].filter((k) => !table.has(k)); assert.deepEqual(lost, []);
    const changed = [...old.rows].filter(([k, v]) => table.get(k).join('|') !== v.join('|')).map(([k]) => k); assert.deepEqual(changed, [], 'zmieniona efektywna treść');
  });
  test('efektywny angielski dla zdublowanego klucza to wersja z dodatków 0.5.2 („COULD NOT LOAD THE TRACK”), a pozostałe 11 języków zostają niezmienione', () => {
    const k = 'NIE UDAŁO SIĘ WCZYTAĆ TRASY'; assert.ok(table.has(k)); assert.equal(table.get(k)[0], 'COULD NOT LOAD THE TRACK'); const m = more.pairs.find(([x]) => x === k); assert.ok(m, 'wpis w strings.js'); assert.deepEqual(table.get(k), m[1]);
    // dubel istniał w 0.5.1 (a2a84d2); HEAD po commicie 0.5.2 już go nie ma
    let base = null; try { base = execFileSync('git', ['-C', P('.'), 'show', 'a2a84d2:Content/Web/menu.html'], { encoding: 'utf8', maxBuffer: 1 << 28, stdio: ['ignore', 'pipe', 'ignore'] }).replace(/\r\n/g, '\n'); } catch { /* kopia drzewa bez gita */ }
    if (base) { const old = parseRows(base); assert.deepEqual(old.dups, [k], 'w 0.5.1 dubel był'); assert.deepEqual(old.rows.get(k), m[1]); }
  });
  test('wczytywanie dodatków w strings.js: istniejący klucz jest podmieniany na miejscu (długość tabeli bez zmian), nowy dopisywany; w czasie działania żaden klucz nie powtarza się', () => {
    const line = read('Web', 'strings.js').split('\n').find((l) => l.startsWith('{ const L = MORE.trim()')); assert.ok(line, 'brak pętli łączącej MORE');
    const run = (ROWS, MORE) => { new Function('ROWS', 'MORE', line)(ROWS, MORE); return ROWS; }; const v = (x) => Array.from({ length: 12 }, (_, i) => `${x}${i}`).join('|');
    const rows = run([['A', ['a']], ['B', ['b']], ['C', ['c']]], `B\n${v('n')}\nD\n${v('d')}`); assert.deepEqual(rows.map(([k]) => k), ['A', 'B', 'C', 'D']); assert.equal(rows[1][1][0], 'n0'); assert.equal(new Set(rows.map(([k]) => k)).size, rows.length);
    const twice = run([['A', ['a']]], `A\n${v('x')}\nA\n${v('y')}`); assert.equal(twice.length, 1, 'dwa razy ten sam klucz w MORE: ostatni wygrywa'); assert.equal(twice[0][1][0], 'y0');
    assert.throws(() => run([], `A\nza|krótko`), /Brak wersji językowej/);
  });
  test('Tools/menu.mjs usuwa z tabel oryginału klucze nadpisane w strings.js (wtyczka dedupe-i18n): tylko table*.js, bez zmiany reszty', () => {
    const m = read('Tools', 'menu.mjs'); for (const g of ["name: 'dedupe-i18n'", 'if (!moreKeys.has(L[i])) kept.push(L[i], L[i + 1]);', 'plugins: [dedupeI18n]', "if (!/[\\\\/]src[\\\\/]i18n[\\\\/]table\\d+\\.js$/.test(id)) return null;", 'if (L.length % 2 !== 0) return null;']) assert.ok(m.includes(g), g);
  });
  test('żadna wersja nie jest pusta', () => { for (const [k, v] of table) v.forEach((x, i) => assert.ok(x.trim().length, `${k} [${i}]`)); });
});

describe('pokrycie napisów, które C++ i JS przepuszczają przez T()', () => {
  // C++: T(TEXT("…")) i Say(TEXT("toast|count|bonus"), TEXT("…")); Fail("…") w DriftCore
  const keys = new Map();
  const add = (k, from) => { if (!keys.has(k)) keys.set(k, new Set()); keys.get(k).add(from); };
  for (const [f, s] of Object.entries(cpp)) {
    for (const m of s.matchAll(/(?<![\w])(?:UDriftMenu::)?T\(/g)) { let d = 0, i = m.index + m[0].length - 1, j = i; for (; j < s.length; j++) { if (s[j] === '(') d++; else if (s[j] === ')' && --d === 0) break; } for (const q of s.slice(i, j + 1).matchAll(/TEXT\("((?:[^"\\]|\\.)+)"\)/g)) add(unesc(q[1]), f); }
    for (const m of s.matchAll(/Say\(TEXT\("(?:toast|count|bonus)"\), TEXT\("((?:[^"\\]|\\.)+)"\)\)/g)) add(unesc(m[1]), f);
    for (const m of s.matchAll(/profileError\('([^']+)'\)/g)) add(m[1], f);
  }
  for (const m of read('Source', 'DriftCore', 'Private', 'Drive.cpp').matchAll(/Fail\("((?:[^"\\]|\\.)+)"\)/g)) add(unesc(m[1]), 'Drive.cpp');
  for (const f of ['menu.js', 'screens.js']) { const s = read('Web', f); for (const m of s.matchAll(/\bT\((['`])((?:(?!\1)[^\\\n$])+)\1/g)) add(m[2], f); for (const m of s.matchAll(/profileError\((['`])((?:(?!\1)[^\\\n$])+)\1/g)) add(m[2], f); }
  // nazwy kamer i asyst idą przez T(N[…]) i T(Assists()[…].name)
  for (const k of ['IZOMETRYCZNA', 'BLISKA', 'DALEKA', 'OBROTOWA', 'ZA AUTEM', 'Z MASKI', 'Z KABINY']) add(k, 'DriftCar.cpp N[]');
  for (const m of read('Source', 'DriftCore', 'Private', 'Data.gen.cpp').matchAll(/\{ "([^"]+)", [\d.,]+ [\d.,]*(?:true|false) \}/g)) add(unesc(m[1]), 'Data.gen.cpp Assists');
  // angielskie nazwy premii oryginał zostawia bez tłumaczenia we wszystkich językach
  const INTERNATIONAL = new Set(['RESET', 'NEAR MISS', 'CLEAN TRANSITION', 'PERFECT DRIFT', 'HIGH ANGLE', 'LONG SLIDE', 'WALL KISS', 'INSANE COMBO']);
  test('zebrano sensowną liczbę kluczy', () => { assert.ok(keys.size > 25, 'zebrano ' + keys.size); for (const k of ['Czas', 'Rekord', 'Gaz', 'Hamulec', 'Dystans', 'Postęp', 'ZŁY KIERUNEK', 'COMBO STRACONE', 'ZALICZONE', 'POWRÓT NA DROGĘ', 'KOLIZJA', 'OBRÓT', 'POZA TRASĄ', 'WYŁ.']) assert.ok(keys.has(k), k); });
  test('HUD i komunikaty z jazdy: każdy napis ma tłumaczenie (poza angielskimi nazwami premii)', () => {
    const hud = [...keys].filter(([k, from]) => [...from].some((f) => /DriftHud|DriftCar|Drive|Data\.gen/.test(f)) && !INTERNATIONAL.has(k)).map(([k]) => k).filter((k) => !table.has(k));
    assert.deepEqual(hud, []);
  });
  test('nazwy premii bez tłumaczenia to czysty angielski (zostają takie w każdym języku)', () => { for (const k of INTERNATIONAL) assert.match(k, /^[A-Z ]+$/); });
  test('wszystkie klucze HUD mają < 120 znaków, więc trafiają do C++ (hudStrings odrzuca dłuższe)', () => { for (const k of keys.keys()) if (table.has(k)) assert.ok(k.length < 120, k); });
  test('napisy 0.5.2 z menu i dialogu zapisu profilu mają tłumaczenia we wszystkich językach', () => {
    const miss = [...keys].filter(([k, from]) => [...from].some((f) => /DriftMenu|menu\.js|screens\.js/.test(f)) && !table.has(k) && !INTERNATIONAL.has(k)).map(([k, f]) => `${k}  (${[...f].join(', ')})`);
    assert.deepEqual(miss, [], 'bez tłumaczenia (gracz zobaczy po polsku): \n' + miss.join('\n'));
  });
});

describe('napisy profilu i limitu czasu menu (0.5.2): tłumaczenia w 12 językach', () => {
  // ostrzeżenia profilu idą do JS T(profileWarning), pytania przy wyjściu do C++ T(Message): drugie wymagają wpisu w słowniku wysyłanym do C++ (hudStrings)
  const PROFILE = [['Nie można odczytać profilu. Plik zachowano, zapis jest zablokowany.', 'js'], ['Nie udało się przenieść profilu. Oryginał zachowano.', 'js'], ['Nie udało się zapisać profilu.', 'js'], ['Nie udało się zapisać profilu. Czy wyjść bez zapisywania?', 'cpp'], ['Menu nie odpowiada. Czy wyjść bez zapisywania?', 'cpp']];
  for (const [k, where] of PROFILE) {
    test(`„${k}” (${where}) jest w tabeli i każdy język ma własne tłumaczenie`, () => {
      assert.ok(table.has(k), 'brak klucza'); const v = table.get(k); assert.equal(v.length, 12); for (let i = 0; i < 12; i++) { assert.ok(v[i] && v[i].trim(), `pusty wariant ${LANGS[i + 1]}`); assert.notEqual(v[i], k, `${LANGS[i + 1]} to wciąż polski oryginał`); }
      assert.equal(new Set(v).size > 8, true, 'podejrzanie dużo powtórzonych wariantów');
    });
    if (where === 'cpp') test(`„${k}” trafia do słownika C++ w każdym języku poza polskim (długość < 120, wartość ≠ klucz)`, () => { for (const l of LANGS.slice(1)) assert.ok(hudDict(table, l).has(k), l); assert.ok(k.length < 120); });
  }
  test('te napisy nadal występują w kodzie (test nie sprawdza wyschniętych kluczy)', () => { const all = read('Source', 'DriftApex', 'DriftMenu.cpp') + read('Web', 'menu.js') + read('Web', 'screens.js'); for (const [k] of PROFILE) assert.ok(all.includes(k) || all.includes(k.replace(/\.$/, '')), k); });
  test('znaczniki i końcówki: wariant kończy się tak jak polski oryginał („.” albo „?”); pytanie nie traci pytajnika', () => {
    for (const [k] of PROFILE) { const end = k.slice(-1); for (const [i, v] of table.get(k).entries()) { const l = LANGS[i + 1]; if (['ja', 'zh'].includes(l)) assert.ok(/[。？?.!！]$/.test(v), `${l}: ${v}`); else if (end === '?') assert.ok(/[?？]$/.test(v), `${l}: ${v}`); else assert.ok(/[.。]$/.test(v), `${l}: ${v}`); } }
  });
  test('komunikat ekranu startowego „menu nie odpowiada” jest tylko po polsku i angielsku (przed wczytaniem strony nie ma słownika); wybór po języku systemu', () => {
    const m = read('Source', 'DriftApex', 'DriftMenu.cpp'); assert.ok(m.includes('GetDefaultLanguage().StartsWith(TEXT("pl"))')); assert.ok(m.includes('Could not start the menu (browser is not responding).'));
  });
});

describe('słownik wysyłany do C++ (hudStrings → UDriftMenu::Strings)', () => {
  test('polski nie wysyła nic (klucz = napis), pozostałe 12 języków po kilkaset wpisów', () => {
    assert.equal(hudDict(table, 'pl').size, 0); for (const l of LANGS.slice(1)) assert.ok(hudDict(table, l).size > 300, l);
  });
  test('bKana: tylko japoński zawiera hiraganę/katakanę (0x3040–0x30FF) w wysyłanym słowniku', () => {
    for (const l of LANGS) { const j = JSON.stringify(Object.fromEntries(hudDict(table, l))); assert.equal(/[\u3040-\u30FF]/.test(j), l === 'ja', `${l}`); }
  });
  test('C++ używa tego samego zakresu 0x3040–0x30FF do bKana', () => { assert.match(cpp['DriftMenu.cpp'], /C >= 0x3040 && C <= 0x30FF/); });
  test('języki Latin: napisy HUD mieszczą się w dołączonych krojach (Saira/Barlow + -ext); brak glifu = zapasowa czcionka Windows', () => {
    const hudKeys = ['Czas', 'Rekord', 'Gaz', 'Hamulec', 'Dystans', 'Postęp', 'ZŁY KIERUNEK', 'COMBO STRACONE', 'ZALICZONE', 'POWRÓT NA DROGĘ', 'KOLIZJA', 'OBRÓT', 'POZA TRASĄ', 'KAMERA: {0}', 'ASYSTA: {0}', 'PUNKT KONTROLNY {0}', 'USZKODZENIA {0}/3', 'SKRZYNIA MANUALNA', 'NOWE OKRĄŻENIE', 'POZA TRASĄ \u2014 R: POWRÓT NA DROGĘ', 'IZOMETRYCZNA', 'BLISKA', 'DALEKA', 'OBROTOWA', 'ZA AUTEM', 'Z MASKI', 'Z KABINY', 'WYŁ.', 'NISKA', 'STANDARD', 'WYSOKA', 'Światło nieba', 'Shadery', 'Tekstury', 'Garaż', 'Drzewa i otoczenie'];
    const bad = [];
    for (const l of ['pl', 'en', 'de', 'fr', 'es', 'it', 'pt', 'tr']) { const d = hudDict(table, l); for (const k of hudKeys) { const s = d.get(k) ?? k; const m = missingInBundled(B600, s); if (m.length) bad.push(`${l} "${s}": ${m.join(' ')}`); } }
    assert.deepEqual(bad, []);
  });
  test('cyrylica (uk, ru): każdy znak napisów HUD jest w Arial Narrow Bold z Windows (zapas z DriftHud.cpp Font())', { skip: !fs.existsSync('C:/Windows/Fonts/ARIALNB.TTF') && 'brak ARIALNB.TTF' }, () => {
    const miss = new Set(); for (const l of ['uk', 'ru']) for (const [, s] of hudDict(table, l)) textWidth(B500, 10, s, miss);
    const cyr = [...miss].filter((c) => /[\u0400-\u04FF]/.test(c)); assert.deepEqual(cyr, [], 'brakujące znaki cyrylicy: ' + cyr.join(' '));
  });
  test('znaki □ (U+25A1) i — (U+2014) z podpowiedzi pada: □ ma tylko czcionka symboli Windows (seguisym), reszta jest w dołączonych', () => {
    assert.deepEqual(missingInBundled(B600, '\u2014'), [], 'em dash'); const sq = missingInBundled(B600, '\u25A1');
    if (sq.length) assert.match(cpp['DriftHud.cpp'], /seguisym\.ttf[\s\S]*?0x25A0, 0x25FF/, '□ nie ma zapasu'); assert.ok(fs.existsSync('C:/Windows/Fonts/seguisym.ttf'), 'brak seguisym.ttf: □ narysuje się jako pole');
  });
  test('znak minus U+2212 (delta czasu) jest w kroju Saira 600', () => { assert.deepEqual(missingInBundled(0, '\u2212'), []); });
  test('cyfry, spacja cienka i jednostki z HUD: Saira 600/700/800 mają 0-9, °, % oraz „km/h” w Barlow 500', () => {
    for (const F of [0, 1, S700, S800]) assert.deepEqual(missingInBundled(F, '0123456789\u00B0%+x:.'), [], 'face ' + F);
    assert.deepEqual(missingInBundled(B500, 'km/h m'), []);
  });
});
