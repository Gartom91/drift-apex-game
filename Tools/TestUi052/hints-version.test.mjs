// Testy UI 0.5.2: numer wersji w całym projekcie oraz wybór podpowiedzi pad / klawiatura.
// Uruchomienie z folderu UE5/DriftApex:  node --test "Tools/TestUi052/*.test.mjs"
import { test, describe } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { read, exists, mtime, braceBlock, bundleTable, hudDict, tr, LANGS, P } from './lib.mjs';

const ini = read('Config', 'DefaultGame.ini');
const screens = read('Web', 'screens.js');
const html = read('Content', 'Web', 'menu.html');
const menuCpp = read('Source', 'DriftApex', 'DriftMenu.cpp');
const carCpp = read('Source', 'DriftApex', 'DriftCar.cpp');
const VER = /^ProjectVersion=(\S+)$/m.exec(ini)?.[1];

// ── wersja ───────────────────────────────────────────────────────────────────
describe('numer wersji', () => {
  test('DefaultGame.ini: ProjectVersion to X.Y.Z, tu 0.6.0', () => {
    assert.match(VER, /^\d+\.\d+\.\d+$/); assert.equal(VER, '0.6.0');
  });
  test('Web/screens.js: WERSJA = ProjectVersion + " beta"', () => {
    const w = /const WERSJA = '([^']+)'/.exec(screens)?.[1]; assert.equal(w, `${VER} beta`);
  });
  test('menu.html (to, co jedzie do gry) ma tę samą wersję i żadnej innej', () => {
    const all = [...html.matchAll(/`(\d+\.\d+\.\d+) beta`/g)].map((m) => m[1]);
    assert.ok(all.length >= 1, 'nie znaleziono stałej z wersją w paczce menu'); assert.deepEqual([...new Set(all)], [VER]);
    assert.ok(!/\b0\.5\.[12] beta\b/.test(html), 'w menu.html został napis 0.5.x beta');
  });
  test('Tools/package-wydanie.cmd: nazwa folderu wydania ma tę samą wersję', () => {
    const n = [...read('Tools', 'package-wydanie.cmd').matchAll(/DRIFT-APEX-(\d+\.\d+\.\d+)-beta/g)].map((m) => m[1]);
    assert.ok(n.length >= 1); assert.deepEqual([...new Set(n)], [VER]);
  });
  test('wersja w menu nie przechodzi przez tłumaczenia (stały napis, nie klucz tabeli)', () => {
    const t = bundleTable(); assert.ok(![...t.keys()].some((k) => k.includes(VER)), 'numer wersji trafił do tabeli tłumaczeń');
  });
  // README opisuje publiczne wydanie na GitHubie (0.6.0) i osobno migrację profilu z poprzedniego wydania (0.5.2).
  const semver = (v) => v.split('.').map(Number); const cmp = (x, y) => { const a = semver(x), b = semver(y); for (let i = 0; i < 3; i++) if (a[i] !== b[i]) return a[i] - b[i]; return 0; };
  for (const [f, lang] of [['README.md', 'en'], ['README.pl.md', 'pl']]) {
    describe(`${f}: publiczna wersja ${VER} i migracja z 0.5.2`, () => {
      const t = read(f); const dl = /\*\*\[DRIFT \/\/ APEX (\d+\.\d+\.\d+) beta\]\(https:\/\/github\.com\/[^)]*\/releases\/latest\)\*\*/.exec(t); const PUB = dl?.[1]; const PREV = '0.5.2';
      const h = lang === 'en' ? `### Moving your profile to ${VER}` : `### Przenoszenie profilu do ${VER}`;
      const at = t.indexOf(h), end = t.indexOf('\n## ', at), sec = at < 0 ? '' : t.slice(at, end < 0 ? t.length : end), rest = at < 0 ? t : t.slice(0, at) + (end < 0 ? '' : t.slice(end));
      const folders = (x) => [...new Set([...x.matchAll(/DRIFT-APEX-(\d+\.\d+(?:\.\d+)?)-beta/g)].map((m) => m[1]))];
      test('link pobierania wskazuje /releases/latest z numerem ostatniego opublikowanego wydania, nie nowszym niż projekt', () => { assert.ok(dl, 'brak linku do wydania'); assert.equal(PUB, VER); assert.equal(PUB, '0.6.0'); assert.ok(cmp(PUB, VER) <= 0, `README obiecuje ${PUB} > ${VER}`); });
      test('instrukcja pobrania i rozpakowania nosi tylko numer publicznego wydania (DRIFT-APEX-0.6.0-beta), spójny z linkiem', () => {
        assert.ok(rest.includes(`DRIFT-APEX-${PUB}-beta`)); assert.deepEqual(folders(rest), [PUB], 'poza sekcją migracji nie ma folderów innych wydań');
        assert.deepEqual([...new Set([...t.matchAll(/APEX (\d+\.\d+\.\d+) beta/g)].map((m) => m[1]))], [PUB], 'każda nazwa wydania w opisie');
      });
      test(`sekcja przejścia na ${VER}: zasady kopiowania profilu (pierwszy poprawny profil.json, bieżąca instalacja przed starszymi, oryginał zostaje, %LOCALAPPDATA% ma pierwszeństwo, ręczne kopiowanie)`, () => {
        assert.ok(sec, h); assert.ok(sec.includes('DriftApex\\Saved\\profil.json') && sec.includes('%LOCALAPPDATA%\\DriftApex\\Saved\\profil.json'));
        assert.deepEqual(folders(sec), [PREV], 'migracja wskazuje folder poprzedniego wydania'); assert.ok(sec.includes(lang === 'en' ? `When upgrading to ${VER}, extract the new folder alongside \`DRIFT-APEX-${PREV}-beta\`` : `Przy aktualizacji do ${VER} rozpakuj nowy folder obok \`DRIFT-APEX-${PREV}-beta\``), 'wzmianka o migracji z 0.5.2'); assert.ok((sec.match(new RegExp(VER.replace(/\./g, '\\.'), 'g')) || []).length >= 2, 'numer bieżącego wydania w sekcji');
        assert.ok(lang === 'en' ? /descending version order/.test(sec) && /original stays/i.test(sec) && /takes priority/.test(sec) : /od najwyższego numeru wersji/.test(sec) && /Oryginał zostaje/.test(sec) && /pierwszeństwo/.test(sec));
      });
      test('opisana kolejność zgadza się z kodem DriftMenu::LoadProfile: istniejący profil w %LOCALAPPDATA% wygrywa, potem bieżąca instalacja, potem starsze wydania; oryginał nie jest usuwany', () => {
        const lp = /FString UDriftMenu::LoadProfile\(\)[\s\S]*?\n\}\n/.exec(menuCpp)?.[0] ?? ''; assert.ok(lp, 'brak LoadProfile');
        assert.ok(menuCpp.includes('return FPaths::ConvertRelativePathToFull(Local / TEXT("DriftApex/Saved/profil.json"));') && menuCpp.includes('const FString Local = FPlatformProcess::UserSettingsDir();'), 'cel: UserSettingsDir (%LOCALAPPDATA%)');
        const i0 = lp.indexOf('if (Exists(Target)) return ReadTarget();'), i1 = lp.indexOf('TArray<FString> LegacyPaths = {FPaths::ProjectSavedDir() / TEXT("profil.json"), ProjectDir / TEXT("Saved/profil.json")};'), i2 = lp.indexOf('AddPreviousReleaseProfiles(ProjectDir, LegacyPaths);'); assert.ok(i0 > 0 && i0 < i1 && i1 < i2, 'kolejność: cel, bieżąca instalacja, starsze wydania');
        assert.ok(lp.includes('if (FPaths::IsSamePath(Legacy, Target) || !Exists(Legacy)) continue;') && lp.includes('if (!Read(Legacy, Text))') && lp.includes('if (!SaveProfile(Text))'), 'pierwszy poprawny; uszkodzony pomijany, kopia przez Save'); assert.ok(!/DeleteFile|MoveFile|Delete\(|IFileManager::Get\(\)\.Move/.test(lp), 'oryginał musi zostać');
        assert.ok(menuCpp.includes('if (!Older || Older.GetValue() >= Current.GetValue()) continue;') && menuCpp.includes('if (A.Version != B.Version) return A.Version > B.Version;') && menuCpp.includes('if (A.Modified != B.Modified) return A.Modified > B.Modified;') && menuCpp.includes('const FString Prefix = TEXT("DRIFT-APEX-");') && menuCpp.includes('const FString Suffix = TEXT("-beta");'));
      });
      test('model wyboru starszych wydań: tylko niższe od bieżącego, malejąco po numerze (0.10 > 0.9), przy remisie nowszy plik; błędne nazwy folderów pomijane', () => {
        const key = (v) => { const P = v.split('.'); if (P.length < 2 || P.length > 3) return null; let k = 0n; for (const x of P) { if (!x || x.length > 5 || !/^\d+$/.test(x) || Number(x) > 65535) return null; k = (k << 16n) | BigInt(x); } return P.length === 2 ? k << 16n : k; };
        assert.ok(menuCpp.includes('if (Part.IsEmpty() || Part.Len() > 5) return {};') && menuCpp.includes('if (Number > MAX_uint16) return {};') && menuCpp.includes('return Parts.Num() == 2 ? Key << 16 : Key;'));
        const pick = (cur, dirs) => dirs.map((d, i) => ({ v: key(d.n), m: d.m ?? 0, i, n: d.n })).filter((x) => x.v !== null && x.v < key(cur)).sort((A, B) => (A.v !== B.v ? (A.v > B.v ? -1 : 1) : A.m !== B.m ? B.m - A.m : A.n < B.n ? -1 : 1)).map((x) => x.n);
        assert.deepEqual(pick('0.5.2', [{ n: '0.5.1' }, { n: '0.4.9' }, { n: '0.5.2' }, { n: '0.6.0' }, { n: '0.10.0' }, { n: '0.9.0' }, { n: 'x.y' }, { n: '0.5' }, { n: '0.5.1.1' }, { n: '' }, { n: '0.5.-1' }, { n: '99999999.0' }]), ['0.5.1', '0.5', '0.4.9']);

        assert.deepEqual(pick('0.10.0', [{ n: '0.2.0' }, { n: '0.9.0' }, { n: '0.10.0' }, { n: '0.11.0' }]), ['0.9.0', '0.2.0']); assert.deepEqual(pick('0.5.2', [{ n: '0.5.1', m: 1 }, { n: '0.5.1', m: 9 }]), ['0.5.1', '0.5.1']); assert.equal(key('0.5'), key('0.5.0'));
      }); });
  }
  test('oba README (EN i PL) mają tę samą wersję w linku, te same foldery wydań i ten sam adres pobrania', () => {
    const v = (f) => { const t = read(f); return { link: /APEX (\d+\.\d+\.\d+) beta\]\((https:[^)]*)\)/.exec(t)?.slice(1), folders: [...t.matchAll(/DRIFT-APEX-(\d+\.\d+\.\d+)-beta/g)].map((m) => m[1]).sort() }; };
    assert.ok(v('README.md').link); assert.deepEqual(v('README.md'), v('README.pl.md'));
  });
  test('paczka menu.html jest świeższa niż Web/*.js (po zmianie źródeł trzeba puścić Tools/menu.mjs)', () => {
    const b = mtime('Content', 'Web', 'menu.html'); const stale = fs.readdirSync(P('Web')).filter((f) => f.endsWith('.js') && mtime('Web', f) > b + 1000);
    assert.deepEqual(stale, [], 'nowsze od menu.html: ' + stale.join(', '));
  });
});

// ── ekran menu: stopka z podpowiedziami ──────────────────────────────────────
const KEYB = ['↑ ↓', 'Enter', 'Esc'], PAD = ['D-Pad', 'A / ✕', 'B / ○'];
class UI { constructor() { this.screens = {}; this.cur = null; this.drawn = []; this.app = { scr: {} }; } r_main(s) { this.drawn.push(s); } setLang() {} }
const mkEl = (h) => ({ html: h, textContent: '', kids: [], append(x) { this.kids.push(x); } });
const fakeDoc = { createElement: () => ({ set innerHTML(h) { this._h = h.trim(); }, get content() { return { firstElementChild: mkEl(this._h) }; } }) };
function screenOf(nb = 3, withFoot = true) {
  const bs = Array.from({ length: nb }, () => ({ textContent: '?' })), appended = [], before = []; const s = { bs, appended, before, queries: 0 };
  s.querySelectorAll = (q) => { s.queries++; return q === '.foot span > b' ? bs : []; }; s.querySelector = (q) => (q === '.foot' && withFoot ? { append: (x) => appended.push(x), before: (x) => before.push(x) } : null); return s;
}
/** Ta sama klasa z dwóch miejsc: ze źródła Web/screens.js i z zminifikowanej paczki menu.html. */
const variants = {
  'Web/screens.js (źródło)': () => {
    const src = screens.replace(/^import .*$/gm, '').replace('export class Screens', 'class Screens');
    return new Function('UI', 'MODES', 'T', 'localize', 'fmtInt', 'document', src + '\nreturn Screens;')(UI, {}, (x) => `«${x}»`, () => {}, (x) => x, fakeDoc);
  },
  'menu.html (paczka)': () => {
    // z zminifikowanej klasy ekranów bierzemy trzy prawdziwe metody obok siebie: r_main, setPad, syncFoot
    const at = html.indexOf('r_main(e){super.r_main(e),this.syncFoot(e)'); assert.ok(at > 0, 'w paczce nie ma klasy ekranów z syncFoot');
    const a = braceBlock(html, at); const b = html.slice(at + a.length); assert.ok(b.startsWith('setPad(e){'), 'setPad nie sąsiaduje z r_main'); const sp = braceBlock(b, 0);
    const c = b.slice(sp.length); assert.ok(c.startsWith('syncFoot(e){'), 'syncFoot nie sąsiaduje z setPad'); const sf = braceBlock(c, 0);
    const names = /append\((\w+)\(`<span>\$\{(\w+)\}<\/span>`\)\)/.exec(a); assert.ok(names, 'nie znaleziono dopisywania wersji'); const tn = /\.textContent=(\w+)\(\w+\)/.exec(a); assert.ok(tn, 'nie znaleziono tłumaczenia ostrzeżenia profilu w r_main');
    return new Function('BASE', names[1], names[2], tn[1], `return class extends BASE{${a}${sp}${sf}}`)(UI, mkEl, `${VER} beta`, (x) => `«${x}»`);
  },
};
for (const [name, load] of Object.entries(variants)) {
  describe(`podpowiedzi stopki: ${name}`, () => {
    const mk = () => { const Cls = load(); const ui = new Cls(); ui.screens.main = screenOf(); ui.cur = 'main'; return ui; };
    test('domyślnie klawiatura', () => { const ui = mk(); ui.r_main(ui.screens.main); assert.deepEqual(ui.screens.main.bs.map((b) => b.textContent), KEYB); });
    test('setPad(true) przełącza na pad, setPad(false) wraca', () => {
      const ui = mk(); const bs = ui.screens.main.bs; ui.setPad(true); assert.deepEqual(bs.map((b) => b.textContent), PAD); ui.setPad(false); assert.deepEqual(bs.map((b) => b.textContent), KEYB);
    });
    test('powtórne setPad z tą samą wartością nic nie rysuje (idempotencja)', () => {
      const ui = mk(); const s = ui.screens.main; ui.setPad(true); const q = s.queries; ui.setPad(true); ui.setPad(1); ui.setPad('x'); assert.equal(s.queries, q);
      ui.setPad(false); const q2 = s.queries; ui.setPad(0); ui.setPad(null); ui.setPad(undefined); ui.setPad(''); ui.setPad(NaN); assert.equal(s.queries, q2);
    });
    test('wartości prawdziwe i fałszywe są sprowadzane do boola', () => {
      for (const v of [1, 'a', {}, [], -1]) { const ui = mk(); ui.setPad(v); assert.equal(ui.pad, true); assert.deepEqual(ui.screens.main.bs.map((b) => b.textContent), PAD); }
      for (const v of [0, '', null, undefined, NaN, false]) { const ui = mk(); ui.setPad(true); ui.setPad(v); assert.equal(ui.pad, false); assert.deepEqual(ui.screens.main.bs.map((b) => b.textContent), KEYB); }
    });
    test('na innym ekranie niż main nie dotyka DOM, ale zapamiętuje wybór; r_main go potem użyje', () => {
      const ui = mk(); ui.cur = 'settings'; const s = ui.screens.main; ui.setPad(true); assert.equal(s.queries, 0); assert.equal(ui.pad, true);
      ui.cur = 'main'; ui.r_main(s); assert.deepEqual(s.bs.map((b) => b.textContent), PAD);
    });
    test('brak ekranu main albo screens: bez wyjątku', () => {
      const Cls = load(); const a = new Cls(); a.cur = 'main'; assert.doesNotThrow(() => a.setPad(true)); const b = new Cls(); b.cur = 'main'; b.screens = undefined; assert.doesNotThrow(() => b.setPad(true));
    });
    test('stopka z mniej niż 3 przyciskami albo bez nich: bez zmian i bez wyjątku', () => {
      for (const n of [0, 1, 2]) { const Cls = load(); const ui = new Cls(); ui.screens.main = screenOf(n); ui.cur = 'main'; assert.doesNotThrow(() => ui.setPad(true)); assert.ok(ui.screens.main.bs.every((b) => b.textContent === '?')); }
      const Cls = load(); const ui = new Cls(); assert.doesNotThrow(() => ui.syncFoot(null)); assert.doesNotThrow(() => ui.syncFoot(undefined)); assert.doesNotThrow(() => ui.syncFoot({ querySelectorAll: () => null }));
    });
    test('stopka z więcej niż 3 przyciskami: zmienia tylko pierwsze trzy', () => {
      const Cls = load(); const ui = new Cls(); ui.screens.main = screenOf(5); ui.cur = 'main'; ui.setPad(true); const t = ui.screens.main.bs.map((b) => b.textContent); assert.deepEqual(t, [...PAD, '?', '?']);
    });
    test('r_main dopisuje numer wersji jako ostatni element stopki i nie rusza przycisków', () => {
      const ui = mk(); const s = ui.screens.main; ui.r_main(s); assert.equal(s.appended.length, 1); assert.equal(s.appended[0].html, `<span>${VER} beta</span>`);
    });
    test('r_main bez ostrzeżenia profilu: żadnej plakietki (brak, pusty napis, null, undefined)', () => {
      for (const w of [undefined, null, '', 0, false]) { const ui = mk(); ui.app.scr = { profileWarning: w, profilePath: 'C:\\x' }; const s = ui.screens.main; ui.r_main(s); assert.equal(s.before.length, 0, String(w)); }
    });
    test('r_main z ostrzeżeniem profilu: plakietka role=alert z TŁUMACZONYM tekstem, wstawiona przed stopką, a numer wersji nadal w stopce', () => {
      const ui = mk(); ui.app.scr = { profileWarning: 'Nie można odczytać profilu. Plik zachowano, zapis jest zablokowany.' }; const s = ui.screens.main; ui.r_main(s);
      assert.equal(s.before.length, 1); const n = s.before[0]; assert.equal(n.html, '<div class="profile-warning" role="alert"></div>'); assert.equal(n.textContent, '«Nie można odczytać profilu. Plik zachowano, zapis jest zablokowany.»', 'tekst musi przejść przez T()'); assert.equal(n.kids.length, 0, 'bez ścieżki nie ma <small>');
      assert.equal(s.appended.length, 1); assert.equal(s.appended[0].html, `<span>${VER} beta</span>`);
    });
    test('r_main: ścieżka profilu trafia do <small dir="ltr"> jako zwykły tekst (bez tłumaczenia, bez HTML), wewnątrz plakietki', () => {
      const ui = mk(); const path = 'C:\\Users\\Gracz\\<b>x</b>\\profile.json'; ui.app.scr = { profileWarning: 'Nie udało się przenieść profilu. Oryginał zachowano.', profilePath: path }; const s = ui.screens.main; ui.r_main(s);
      const n = s.before[0]; assert.equal(n.kids.length, 1); assert.equal(n.kids[0].html, '<small dir="ltr"></small>'); assert.equal(n.kids[0].textContent, path, 'ścieżka nie jest tłumaczona i nie jest wstawiana jako HTML');
    });
    test('r_main: ostrzeżenie bez stopki nie wstawia niczego i nie rzuca; brak ostrzeżenia nie wymaga pola profilePath', () => {
      const ui = mk(); ui.app.scr = { profileWarning: 'x', profilePath: 'y' }; const s = screenOf(3, false); ui.screens.main = s; assert.doesNotThrow(() => ui.r_main(s)); assert.equal(s.before.length, 0); assert.equal(s.appended.length, 0);
    });
    test('r_main: powtórne rysowanie ekranu nie dubluje plakietki w jednym przebiegu (jedna plakietka na wywołanie)', () => {
      const ui = mk(); ui.app.scr = { profileWarning: 'x' }; const s = ui.screens.main; ui.r_main(s); assert.equal(s.before.length, 1); assert.equal(s.appended.length, 1);
    });
    test('kolejność pada i klawiatury ta sama: wybór, zatwierdź, wróć', () => { assert.equal(KEYB.length, PAD.length); });
  });
}
describe('ostrzeżenie o profilu: styl i dane z silnika', () => {
  test('menu.css ma .profile-warning (pasek akcentu, zawijanie długiej ścieżki) i paczka menu.html go zawiera', () => {
    const css = read('Web', 'menu.css'); assert.ok(/\.profile-warning\{[^}]*overflow-wrap:anywhere/.test(css)); assert.ok(/\.profile-warning small\{/.test(css)); assert.ok(html.includes('.profile-warning{')); assert.ok(html.includes('profile-warning'));
  });
  test('C++ wysyła profileWarning i profilePath w DA.boot; puste ostrzeżenie to pusty napis, ścieżka tylko przy ostrzeżeniu', () => {
    assert.ok(menuCpp.includes('profileWarning:%s,profilePath:%s,')); assert.ok(/const TCHAR\* Warning = !bProfileWarning \? TEXT\(""\) : bProfileBlocked/.test(menuCpp));
    assert.ok(menuCpp.includes('Nie można odczytać profilu. Plik zachowano, zapis jest zablokowany.') && menuCpp.includes('Nie udało się przenieść profilu. Oryginał zachowano.'));
  });
});
describe('podpowiedzi stopki: zgodność ze stopką w menu.html i z mapą klawiszy C++', () => {
  test('paczka ma oba zestawy etykiet dokładnie jak źródło', () => {
    for (const set of [KEYB, PAD]) assert.ok(html.includes('[' + set.map((x) => '`' + x + '`').join(',') + ']'), set.join(' / '));
  });
  test('stopka menu głównego ma 3 przyciski <b> w kolejności wybór/zatwierdź/wróć', () => {
    const f = /<div class="foot">(.*?)<\/div>/.exec(html)?.[1]; assert.ok(f); const b = [...f.matchAll(/<span><b>([^<]+)<\/b> ([^<]+)<\/span>/g)].map((m) => [m[1], m[2]]); assert.deepEqual(b, [['↑ ↓', 'wybór'], ['Enter', 'zatwierdź'], ['Esc', 'wróć']]);
  });
  const map = new Map([...menuCpp.matchAll(/\{EKeys::(\w+), TEXT\("(\w+)"\)\}/g)].map((m) => [m[1], m[2]]));
  test('Enter=ok, Esc=back, A/✕ (FaceButton_Bottom)=ok, B/○ (FaceButton_Right)=back, D-Pad = kierunki', () => {
    assert.equal(map.get('Enter'), 'ok'); assert.equal(map.get('Escape'), 'back'); assert.equal(map.get('Gamepad_FaceButton_Bottom'), 'ok'); assert.equal(map.get('Gamepad_FaceButton_Right'), 'back');
    for (const [k, v] of [['Gamepad_DPad_Up', 'up'], ['Gamepad_DPad_Down', 'down'], ['Gamepad_DPad_Left', 'left'], ['Gamepad_DPad_Right', 'right'], ['Up', 'up'], ['Down', 'down']]) assert.equal(map.get(k), v, k);
  });
  test('klawisze, których nie ma w podpowiedzi, działają tak samo: Spacja=ok, Backspace=back, WSAD, Start=back', () => {
    assert.equal(map.get('SpaceBar'), 'ok'); assert.equal(map.get('BackSpace'), 'back'); assert.equal(map.get('W'), 'up'); assert.equal(map.get('Gamepad_Special_Right'), 'back');
  });
});

// ── C++: skąd bierze się „ostatnie wejście to pad” ───────────────────────────
describe('wykrywanie wejścia pad/klawiatura (FDriftKeys w DriftMenu.cpp)', () => {
  const keys = /class FDriftKeys[\s\S]*?\n\};/.exec(menuCpp)?.[0] ?? '';
  test('klawisz pada → SetPad(true); klawisz bez myszy → SetPad(false); mysz → SetPad(false)', () => {
    assert.match(keys, /HandleKeyDownEvent[^]*?K\.IsGamepadKey\(\)\) Menu->SetPad\(true\); else if \(!K\.IsMouseButton\(\)\) Menu->SetPad\(false\)/);
    assert.match(keys, /HandleMouseButtonDownEvent[^]*?Menu->SetPad\(false\)/);
  });
  test('oś pada przełącza dopiero powyżej 0,2 (szum gałki nie zmienia podpowiedzi), a martwa strefa obrotu garażu jest niższa (0,15)', () => {
    assert.match(keys, /K\.IsGamepadKey\(\) && FMath::Abs\(V\) > \.2f\) Menu->SetPad\(true\)/);
    assert.match(menuCpp, /Ax > \.15\) Room->Drag/);
  });
  test('wysyłka do strony: tylko po starcie i tylko przy zmianie (bPadSent), przez DA.ui.setPad z ochroną na brak ui', () => {
    assert.match(menuCpp, /if \(bBooted && bPadSent != bPad\) \{ bPadSent = bPad; Js\(FString::Printf\(TEXT\("DA\.ui&&DA\.ui\.setPad&&DA\.ui\.setPad\(%s\)"\)/);
  });
  test('Menu->SetPad przed uruchomieniem strony nie ginie: bPad jest statyczne, a bPadSent=false wymusza wysyłkę po bBooted', () => {
    assert.match(menuCpp, /bool UDriftMenu::bPad = false/); assert.match(read('Source', 'DriftApex', 'DriftMenu.h'), /bPadSent = false/);
  });
  // ── ruch myszy po padzie: HandleMouseMoveEvent (próg, jitter, warp, ukryte menu) ──
  test('źródło: HandleMouseMoveEvent — warunki wstępne, filtr drgań (< 2 px), kotwica przy pierwszym ruchu / przerwie > 0,35 s / skoku > 160 px / środku okna, przełączenie po ≥ 2 ruchach i ≥ 24 px', () => {
    for (const g of ['virtual bool HandleMouseMoveEvent(FSlateApplication& App, const FPointerEvent& E) override',
      'if (!Menu.IsValid() || !UDriftMenu::bPad || !Menu->Shown() || E.IsTouchEvent() || !App.IsActive()) { bHaveMouse = false; MouseMoves = 0; return false; }',
      'if (Now < MouseIgnoreTill) { bHaveMouse = false; MouseMoves = 0; return false; }', 'const FVector2D Pos = E.GetScreenSpacePosition(), Delta = E.GetCursorDelta();', 'const double Step = Delta.Size();',
      'if (!FMath::IsFinite(Pos.X) || !FMath::IsFinite(Pos.Y) || !FMath::IsFinite(Step) || Step < 2.) return false;',
      'if (!bHaveMouse || Now - MouseStreakAt > .35 || Step > 160. || IsViewportCenter(Pos)) { MouseAnchor = Pos; MouseStreakAt = Now; MouseMoves = 0; bHaveMouse = true; return false; }',
      'MouseStreakAt = Now;', 'if (++MouseMoves >= 2 && FVector2D::DistSquared(Pos, MouseAnchor) >= 24. * 24.) { Menu->SetPad(false); bHaveMouse = false; MouseMoves = 0; }',
      'return FVector2D::DistSquared(Pos, Center) <= 4.;', 'void ResetMouse(double IgnoreFor) { bHaveMouse = false; MouseMoves = 0; MouseIgnoreTill = FMath::Max(MouseIgnoreTill, FPlatformTime::Seconds() + IgnoreFor); }'])
      assert.ok(menuCpp.includes(g), g);
    assert.ok(menuCpp.includes('bShown = bShow;') && menuCpp.includes('if (Keys) Keys->ResetMouse(.25);'), 'Show() resetuje mysz z przerwą 0,25 s'); assert.ok(menuCpp.includes('void UDriftMenu::SetPad(bool bNew) { bPad = bNew; if (bNew && Keys) Keys->ResetMouse(0.); }'), 'SetPad(true) kasuje trwającą serię');
  });
  // model 1:1 (czas i pozycje wstrzykiwane); środek okna 1920×1080 = (960, 540)
  const mouse = (env = {}) => {
    const M = { bPad: true, shown: true, active: true, switched: 0, bHave: false, anchor: [0, 0], streakAt: 0, ignoreTill: 0, moves: 0, last: null, env: { touch: false, ...env } };
    const centre = [960, 540];
    M.setPad = (v) => { M.bPad = v; if (v) M.reset(0); };
    M.reset = (ignore, now = M.now || 0) => { M.bHave = false; M.moves = 0; M.ignoreTill = Math.max(M.ignoreTill, now + ignore); };
    M.show = (v, now) => { M.shown = v; M.reset(.25, now); };
    M.move = (now, pos) => { M.now = now; const prev = M.last ?? pos; M.last = pos; const delta = [pos[0] - prev[0], pos[1] - prev[1]];
      if (!M.bPad || !M.shown || M.env.touch || !M.active) { M.bHave = false; M.moves = 0; return false; }
      if (now < M.ignoreTill) { M.bHave = false; M.moves = 0; return false; }
      const step = Math.hypot(...delta); if (!Number.isFinite(pos[0]) || !Number.isFinite(pos[1]) || !Number.isFinite(step) || step < 2) return false;
      const isCentre = (pos[0] - centre[0]) ** 2 + (pos[1] - centre[1]) ** 2 <= 4;
      if (!M.bHave || now - M.streakAt > .35 || step > 160 || isCentre) { M.anchor = pos; M.streakAt = now; M.moves = 0; M.bHave = true; return false; }
      M.streakAt = now;
      if (++M.moves >= 2 && (pos[0] - M.anchor[0]) ** 2 + (pos[1] - M.anchor[1]) ** 2 >= 24 * 24) { M.bPad = false; M.switched++; M.bHave = false; M.moves = 0; return true; }
      return false; };
    return M;
  };
  const stream = (M, t0, from, step, n, dt = .008) => { let [x, y] = from, t = t0, at = -1; for (let i = 0; i < n; i++) { t += dt; x += step[0]; y += step[1]; if (M.move(t, [x, y]) && at < 0) at = t - t0; } return { t, pos: [x, y], at }; };
  test('realny ruch myszy (125 Hz, 3–12 px na zdarzenie, w dowolnym kierunku) wraca do klawiatury po 24 px, najpóźniej po ok. 70 ms i 9 zdarzeniach', () => {
    for (const st of [[12, 0], [-8, 0], [0, 6], [0, -6], [3, 0], [5, 5], [-4, 3]]) { const M = mouse(); M.move(10, [300, 300]); const r = stream(M, 10, [300, 300], st, 30); assert.equal(M.switched, 1, JSON.stringify(st)); assert.equal(M.bPad, false); const ev = Math.round(r.at / .008); assert.ok(ev <= 9 && r.at <= .075, `${st}: po ${ev} zdarzeniach, ${(r.at * 1000).toFixed(0)} ms`); }
  });
  test('ruch o wysokiej częstotliwości (1000 Hz, 2 px na zdarzenie) też przełącza; 1 px na zdarzenie (poniżej progu 2 px) nie zalicza się do ruchu', () => {
    const a = mouse(); a.move(10, [300, 300]); stream(a, 10, [300, 300], [2, 0], 40, .001); assert.equal(a.switched, 1);
    const b = mouse(); b.move(10, [300, 300]); stream(b, 10, [300, 300], [1, 0], 500, .001); assert.equal(b.switched, 0, 'wolny ruch po 1 px jest traktowany jak drgania; kliknięcie i tak przełącza');
  });
  test('drgania czujnika i dłoni nie przełączają: zdarzenia < 2 px, oscylacja ±3 px wokół jednego miejsca (nawet przez 10 s), pojedyncze mikro-skoki', () => {
    const a = mouse(); a.move(1, [500, 400]); let t = 1; for (let i = 0; i < 1250; i++) { t += .008; a.move(t, [500 + (i % 2 ? 1.2 : -1.2), 400]); } assert.equal(a.switched, 0, 'poniżej 2 px');
    const b = mouse(); b.move(1, [500, 400]); t = 1; for (let i = 0; i < 1250; i++) { t += .008; b.move(t, [500 + (i % 2 ? 3 : -3), 400]); } assert.equal(b.switched, 0, 'oscylacja ±3 px: ruchów dużo, ale odległość od kotwicy < 24 px');
    const c = mouse(); c.move(1, [500, 400]); t = 1; for (let i = 0; i < 40; i++) { t += .5; c.move(t, [500 + (i % 2 ? 40 : 0), 400]); } assert.equal(c.switched, 0, 'pojedyncze skoki co 0,5 s: każdy zaczyna od nowa i tylko ustawia kotwicę');
  });
  test('pojedyncze szarpnięcie po ciszy (np. uderzenie w biurko, 40–150 px) nie przełącza; seria dopiero przy 3 zdarzeniach w 0,35 s', () => {
    const M = mouse(); assert.equal(M.move(5, [400, 300]), false); assert.equal(M.move(5.5, [440, 300]), false); assert.equal(M.switched, 0); assert.equal(M.move(5.51, [480, 300]), false, '2. zdarzenie: tylko licznik');
    assert.equal(M.move(5.52, [520, 300]), true, '3. zdarzenie w serii: odległość ≥ 24 px, więc przełącza');
  });
  test('warp kursora (centrowanie do środka okna, odległy skok > 160 px) tylko ustawia kotwicę i nigdy nie przełącza, także gdy powtarza się co klatkę', () => {
    const a = mouse(); let t = 1; a.move(t, [100, 100]); for (let i = 0; i < 600; i++) { t += .016; a.move(t, [960, 540]); t += .004; a.move(t, [975, 545]); } assert.equal(a.switched, 0, 'centrowanie + mały ruch w każdej klatce');
    const b = mouse(); t = 1; b.move(t, [100, 100]); for (let i = 0; i < 300; i++) { t += .016; b.move(t, i % 2 ? [1700, 900] : [100, 100]); } assert.equal(b.switched, 0, 'skoki > 160 px');
    const c = mouse(); c.move(1, [900, 500]); c.move(1.01, [960, 540]); c.move(1.02, [960, 541]); assert.equal(c.switched, 0, 'środek okna (±2 px) jako kotwica'); assert.equal(c.bHave, true);
  });
  test('szybki zamach myszą (zdarzenia > 160 px liczą się jak warp), ale jego wyhamowanie (120, 60, 30 px) przełącza w ciągu 0,35 s', () => {
    const M = mouse(); M.move(1, [100, 500]); let t = 1, x = 100; for (const st of [240, 220, 200]) { t += .016; x += st; M.move(t, [x, 500]); } assert.equal(M.switched, 0, 'sam zamach'); for (const st of [120, 60, 30]) { t += .016; x += st; M.move(t, [x, 500]); } assert.equal(M.switched, 1, 'ogon zamachu');
  });
  test('ukryte menu (jazda) nie liczy ruchu: stan jest czyszczony, a po pokazaniu menu 0,25 s ignorowania (ruch spowodowany zmianą trybu okna/kursora nie przełącza)', () => {
    const M = mouse(); M.move(1, [300, 300]); stream(M, 1, [300, 300], [6, 0], 2); M.show(false, 1.02); const r = stream(M, 1.02, [350, 300], [10, 0], 60); assert.equal(M.switched, 0, 'menu schowane'); assert.equal(M.bHave, false);
    M.show(true, 2); stream(M, 2, [900, 300], [15, 0], 25, .008); assert.equal(M.switched, 0, 'w ciągu 0,25 s po pokazaniu'); const t2 = 2.4; M.move(t2, [100, 100]); const r2 = stream(M, t2, [100, 100], [12, 0], 10); assert.equal(M.switched, 1, 'po przerwie normalny ruch przełącza'); assert.ok(r.t > 1);
  });
  test('pad ma pierwszeństwo: ruch myszy w trakcie wciskania pada nie przełącza z powrotem (SetPad(true) kasuje serię), a gdy bPad = false, ruch niczego nie robi', () => {
    const M = mouse(); M.move(1, [300, 300]); stream(M, 1, [300, 300], [6, 0], 3); M.setPad(true); assert.equal(M.bHave, false); const r = stream(M, 1.03, [318, 300], [6, 0], 3); assert.equal(M.switched, 0, 'seria zaczęta od nowa po SetPad(true)');
    const K = mouse(); K.bPad = false; K.move(1, [300, 300]); stream(K, 1, [300, 300], [20, 0], 20); assert.equal(K.switched, 0); assert.ok(r.t > 1);
  });
  test('okno nieaktywne, zdarzenie dotykowe i NaN w pozycji są pomijane', () => {
    const a = mouse(); a.active = false; a.move(1, [300, 300]); stream(a, 1, [300, 300], [20, 0], 20); assert.equal(a.switched, 0);
    const b = mouse({ touch: true }); b.move(1, [300, 300]); stream(b, 1, [300, 300], [20, 0], 20); assert.equal(b.switched, 0);
    const c = mouse(); c.move(1, [300, 300]); assert.equal(c.move(1.01, [NaN, 300]), false); assert.equal(c.move(1.02, [300, Infinity]), false); assert.equal(c.switched, 0);
  });
  test('przerwa > 0,35 s między zdarzeniami zaczyna serię od nowa: wolne, rzadkie ruchy (co 0,4 s po 10 px) nie przełączają', () => {
    const M = mouse(); M.move(1, [300, 300]); let t = 1, x = 300; for (let i = 0; i < 20; i++) { t += .4; x += 10; M.move(t, [x, 300]); } assert.equal(M.switched, 0);
  });
});

// ── podpowiedź „POZA TRASĄ — R / X □” w trakcie jazdy (DriftCar.cpp) ─────────
describe('komunikat POZA TRASĄ: wybór wersji pad / klawiatura i tłumaczenia', () => {
  const table = bundleTable();
  const KEY_K = 'POZA TRASĄ \u2014 R: POWRÓT NA DROGĘ', KEY_P = 'POZA TRASĄ \u2014 X / \u25A1: POWRÓT NA DROGĘ';
  /** Model fragmentu DriftCar.cpp (M.off): bPad = bMenu ? UDriftMenu::bPad : Run->hasAnalog, potem T(klucz) i zapasowa podmiana. */
  const pick = (dict, { menu, menuPad, analog }) => {
    const bPad = menu ? menuPad : analog; const key = bPad ? KEY_P : KEY_K; let msg = tr(dict, key);
    if (bPad && msg === key) msg = tr(dict, KEY_K).replace('\u2014 R', '\u2014 X / \u25A1'); return msg;
  };
  test('model zgadza się ze źródłem DriftCar.cpp', () => {
    assert.ok(carCpp.includes('const bool bPad = bMenu ? UDriftMenu::bPad : Run->hasAnalog;'));
    assert.ok(carCpp.includes('const FString Key = bPad ? TEXT("POZA TRASĄ \\u2014 X / \\u25A1: POWRÓT NA DROGĘ") : TEXT("POZA TRASĄ \\u2014 R: POWRÓT NA DROGĘ");'));
    assert.ok(carCpp.includes('if (bPad && Msg == Key) Msg = UDriftMenu::T(TEXT("POZA TRASĄ \\u2014 R: POWRÓT NA DROGĘ")).Replace(TEXT("\\u2014 R"), TEXT("\\u2014 X / \\u25A1"));'));
  });
  test('przypisanie w grze: R i Gamepad_FaceButton_Left (X na Xboksie, □ na PlayStation) wracają na drogę', () => {
    assert.ok(carCpp.includes('WasInputKeyJustPressed(EKeys::R) || P->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left)) Run->Respawn()'));
  });
  test('oba klucze są w tabeli z paczki, w 13 językach (PL = klucz)', () => {
    for (const k of [KEY_K, KEY_P]) { assert.ok(table.has(k), k); assert.equal(table.get(k).length, 12); }
  });
  for (const lang of LANGS) {
    describe(`język ${lang}`, () => {
      const d = hudDict(table, lang);
      const cases = [['bez menu, bez osi', { menu: false, analog: false }, false], ['bez menu, oś pada', { menu: false, analog: true }, true], ['menu, klawiatura', { menu: true, menuPad: false, analog: true }, false], ['menu, pad', { menu: true, menuPad: true, analog: false }, true]];
      for (const [n, st, wantPad] of cases) test(n, () => {
        const m = pick(d, st); assert.equal(m.includes('X / \u25A1'), wantPad, m); assert.equal(m.includes('\u25A1'), wantPad); if (!wantPad) assert.ok(/(^|[^A-Za-z])R([^A-Za-z]|$)/.test(m), 'brak klawisza R: ' + m);
        assert.ok(!(m.includes('X / \u25A1') && /\u2014 R\b/.test(m)), 'obie podpowiedzi naraz: ' + m);
      });
      test('wersja pada = wersja klawiatury z podmienionym klawiszem (te same słowa, ta sama kolejność)', () => {
        const k = tr(d, KEY_K), p = tr(d, KEY_P); const kp = lang === 'pl' ? k.replace('\u2014 R', '\u2014 X / \u25A1') : k.replace(/(?<![\p{L}])R(?![\p{L}])/u, 'X / \u25A1'); assert.equal(p, kp);
      });
      test('zapasowa podmiana (gdyby wersji pada brakowało) też daje poprawny wynik', () => {
        const noPad = new Map(d); noPad.delete(KEY_P); const m = pick(noPad, { menu: true, menuPad: true }); const k = tr(d, KEY_K);
        if (k.includes('\u2014 R')) assert.ok(m.includes('X / \u25A1') && !/\u2014 R\b/.test(m), m); else assert.equal(m, k, 'brak „— R” w tłumaczeniu: zapasowa podmiana nic nie zmienia');
      });
    });
  }
  test('zapasowa podmiana działa we wszystkich językach (tłumaczenie klawiatury zawiera „— R”)', () => {
    const bad = LANGS.filter((l) => !tr(hudDict(table, l), KEY_K).includes('\u2014 R')); assert.deepEqual(bad, []);
  });
});
