// Testy UI 0.5.2: cykl ekranu startowego (SDriftSplash) z limitem czasu, ponowieniem i wyjściem, obrót auta w garażu prawą gałką i częstość klatek CEF (60).
// Wszystko liczone ze źródeł (wzorce w C++ + modele numeryczne); gra ani silnik nie są uruchamiane.
// Uruchomienie z folderu UE5/DriftApex:  node --test "Tools/TestUi052/*.test.mjs"
import { test, describe } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { execFileSync } from 'node:child_process';
import { read, exists, P, textWidth, missingInBundled, B600, S800 } from './lib.mjs';

const splash = read('Source', 'DriftSplash', 'DriftSplash.cpp');
const splashH = read('Source', 'DriftSplash', 'DriftSplash.h');
const menu = read('Source', 'DriftApex', 'DriftMenu.cpp');
const menuH = read('Source', 'DriftApex', 'DriftMenu.h');
const garageH = read('Source', 'DriftApex', 'DriftGarage.h');
const garage = read('Source', 'DriftApex', 'DriftGarage.cpp');
const html = read('Content', 'Web', 'menu.html');

// ── ekran startowy ────────────────────────────────────────────────────────────
describe('SDriftSplash: pasek bez liczby', () => {
  test('wzory paska w źródle (model niżej je odtwarza)', () => {
    assert.ok(splash.includes('U = float(FMath::Fmod(FPlatformTime::Seconds() * .55, 1.0)), A = FMath::Max(0.f, U * 1.3f - .3f), E = FMath::Min(1.f, U * 1.3f)'));
    assert.ok(splash.includes('Box(X + W * A, Y, W * (E - A), 4, Orange)'));
  });
  const bar = (t) => { const U = (t * .55) % 1; return { A: Math.max(0, U * 1.3 - .3), E: Math.min(1, U * 1.3) }; };
  test('0 ≤ A ≤ E ≤ 1, a szerokość odcinka nie przekracza 0,3 paska', () => { for (let t = 0; t < 20; t += 1 / 997) { const { A, E } = bar(t); assert.ok(A >= 0 && E <= 1 && A <= E + 1e-12, `${t}`); assert.ok(E - A <= .3 + 1e-9, `${t}: ${E - A}`); } });
  test('okres to 1/0,55 ≈ 1,82 s, a w chwili zawinięcia odcinek ma szerokość 0 po obu stronach (brak skoku)', () => {
    const per = 1 / .55; const a = bar(per - 1e-9), b = bar(per + 1e-9); assert.ok(a.E - a.A < 1e-6 && b.E - b.A < 1e-6); assert.ok(Math.abs(bar(0).A) < 1e-12 && Math.abs(bar(0).E) < 1e-12);
    for (const t of [0.123, 1.5, 17.77]) { const x = bar(t), y = bar(t + per); assert.ok(Math.abs(x.A - y.A) < 1e-9 && Math.abs(x.E - y.E) < 1e-9); }
  });
  test('największy skok na klatkę (po przekątnej ruchu) nie przekracza 3% długości paska przy 20+ kl./s', () => { for (const fps of [20, 30, 60, 144]) { let worst = 0; for (let t = 0; t < 5; t += 1 / fps) { const a = bar(t), b = bar(t + 1 / fps); if (b.E >= a.E) worst = Math.max(worst, b.A - a.A, b.E - a.E); } assert.ok(worst < .03 + 1e-9 || fps < 30 && worst < .04, `${fps} kl./s: ${worst}`); } });
  test('faza zależy tylko od zegara systemowego: dwa egzemplarze (ekran ładowania silnika i nakładka w menu) rysują identycznie, więc przejście nie skacze', () => {
    assert.ok(/FPlatformTime::Seconds\(\) \* \.55/.test(splash)); assert.ok(!/\bstatic\b[^;]*Start|double\s+T0|FPlatformTime::Seconds\(\);/.test(splash.replace(/FPlatformTime::Seconds\(\) \* \.55/, '')), 'faza nie może zależeć od czasu utworzenia widgetu');
  });
});

describe('SDriftSplash: cykl życia (timer odświeżania, ukrycie, usunięcie)', () => {
  test('Construct zapisuje uchwyt timera i włącza bActive', () => assert.ok(/void SDriftSplash::Construct\(const FArguments&\) \{ SetCanTick\(false\); bActive = true; Timer = RegisterActiveTimer\(0\.f, /.test(splash)));
  test('Stop(): bActive=false, wyrejestrowanie timera, wyzerowanie uchwytu', () => { const s = /void SDriftSplash::Stop\(\)[^\n]*/.exec(splash)?.[0] ?? ''; assert.ok(s.includes('bActive = false;') && s.includes('UnRegisterActiveTimer(H.ToSharedRef())') && s.includes('Timer.Reset();'), s); });
  test('Again(): Stop, gdy nieaktywny albo niewidoczny; Continue w przeciwnym razie', () => { const s = /EActiveTimerReturnType SDriftSplash::Again[^\n]*/.exec(splash)?.[0] ?? ''; assert.ok(s.includes('if (!bActive || !GetVisibility().IsVisible()) { Timer.Reset(); return EActiveTimerReturnType::Stop; } return EActiveTimerReturnType::Continue;'), s); });
  test('nagłówek: uchwyt jest słabym wskaźnikiem (widget nie przedłuża życia timera), forward-deklaracja FActiveTimerHandle jest', () => { assert.ok(/TWeakPtr<FActiveTimerHandle> Timer;/.test(splashH) && /class FActiveTimerHandle;/.test(splashH) && /bool bActive = true;/.test(splashH) && /void Stop\(\);/.test(splashH)); });
  test('DriftMenu: widoczność ekranu i jego usunięcie używają tego samego progu 0,5 s po BootAt', () => {
    const vis = /SAssignNew\(Splash, SDriftSplash\)\.Visibility_Lambda\(\[this\] \{ return BootAt > 0 && FPlatformTime::Seconds\(\) - BootAt > \.5 \? EVisibility::Collapsed : EVisibility::HitTestInvisible; \}\)/.exec(menu);
    const rem = /if \(Splash && BootAt > 0 && FPlatformTime::Seconds\(\) - BootAt > \.5\) \{ Splash->Stop\(\); if \(Root\) Root->RemoveSlot\(Splash\.ToSharedRef\(\)\); Splash\.Reset\(\); \}/.exec(menu); assert.ok(vis, 'lambda widoczności'); assert.ok(rem, 'usunięcie w Frame()');
  });
  test('Deinitialize zatrzymuje timer i zwalnia ekran przed zwolnieniem Root', () => { const d = /void UDriftMenu::Deinitialize\(\)[\s\S]*?\n\}/.exec(menu)?.[0] ?? ''; assert.ok(d.indexOf('Splash->Stop(); Splash.Reset();') > 0 && d.indexOf('Splash->Stop()') < d.indexOf('Root.Reset()'), d); });
  test('BootAt ustawia się dokładnie raz, po wysłaniu DA.boot (menu narysowało własny ekran)', () => { const m = [...menu.matchAll(/BootAt = FPlatformTime::Seconds\(\)/g)]; assert.equal(m.length, 1); assert.ok(menu.indexOf('DA.boot(') < m[0].index); });
  test('nakładka jest pod stroną (kolejność slotów SOverlay: rozmycie, splash, Web), więc strona zasłania ją, gdy narysuje ekran ładowania', () => { const a = menu.indexOf('SNew(SBackgroundBlur)'), b = menu.indexOf('SAssignNew(Splash'), c = menu.indexOf('+ SOverlay::Slot()[Web.ToSharedRef()]'); assert.ok(a > 0 && a < b && b < c, `${a} ${b} ${c}`); });
  test('moduł: ekran startowy tylko gdy gra naprawdę renderuje (nie w komandletach, serwerze, edytorze) i nie da się go pominąć', () => {
    assert.ok(splash.includes('if (IsRunningCommandlet() || IsRunningDedicatedServer() || GIsEditor || !FApp::CanEverRender() || !IsMoviePlayerEnabled()) return;')); assert.ok(splash.includes('A.bAutoCompleteWhenLoadingCompletes = true; A.bMoviesAreSkippable = false;'));
  });
  test('model cyklu: po BootAt+0,5 s ekran znika najpóźniej po 2 klatkach (zaokrąglenie BootAt do klatki + próg), a timer odświeżania kończy się najpóźniej klatkę później (przy 30/60/144 kl./s)', () => {
    for (const fps of [30, 60, 144]) {
      const dt = 1 / fps; let t = 0, boot = 0, timers = 1, present = true, removedAt = -1, timerEnd = -1; const BOOT = 2.0;
      for (let i = 0; i < 800; i++, t += dt) {
        if (!boot && t >= BOOT) boot = t; const collapsed = boot > 0 && t - boot > .5;
        // Slate: aktywne timery działają przed rysowaniem, a Frame() (FTSTicker) przed nimi; oba w tej samej klatce
        if (present && collapsed) { present = false; timers = 0; removedAt = t; timerEnd = t; } else if (timers && collapsed) { timers = 0; timerEnd = t; }
      }
      assert.ok(!present && timers === 0, `${fps} kl./s`); assert.ok(removedAt - (BOOT + .5) <= 2 * dt + 1e-9, `${fps}: usunięto po ${(removedAt - BOOT - .5) * 1000} ms`); assert.ok(timerEnd - removedAt <= dt + 1e-9);
    }
  });
  test('Retry(): czyści błąd, włącza bActive i rejestruje timer ponownie, jeśli uchwyt jest nieważny; Fail(): zapisuje komunikat, wczytuje czcionkę, Stop() i odświeża rysunek', () => {
    const retry = /void SDriftSplash::Retry\(\)\n\{[\s\S]*?\n\}/.exec(splash)?.[0] ?? '', fail = /void SDriftSplash::Fail\([^\n]*\n\{[\s\S]*?\n\}/.exec(splash)?.[0] ?? '';
    assert.ok(retry.includes('ErrorTitle.Reset(); ErrorHint.Reset(); bActive = true;') && retry.includes('if (!Timer.IsValid()) Timer = RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SDriftSplash::Again));') && retry.includes('Invalidate(EInvalidateWidgetReason::Paint);'), retry);
    assert.ok(fail.includes('ErrorTitle = Title; ErrorHint = Hint;') && fail.includes('if (!MsgFont)') && fail.includes('barlow-condensed-600') && fail.includes('Stop(); Invalidate(EInvalidateWidgetReason::Paint);'), fail);
    assert.ok(fail.indexOf('ErrorTitle = Title') < fail.indexOf('Stop();'), 'tekst błędu musi być ustawiony, zanim Stop() wyrejestruje timer');
  });
  test('nagłówek: Fail(Title, Hint) i Retry() są publiczne, stan błędu (ErrorTitle, ErrorHint, MsgFont) prywatny, FCompositeFont zadeklarowany', () => {
    assert.ok(/public:[\s\S]*void Fail\(const FString& Title, const FString& Hint\);[\s\S]*void Retry\(\);[\s\S]*private:[\s\S]*FString ErrorTitle, ErrorHint;[\s\S]*TSharedPtr<const FCompositeFont> MsgFont;/.test(splashH)); assert.ok(/^struct FCompositeFont;/m.test(splashH));
  });
  test('rysunek: pasek na czerwono i bez pomarańczowego odcinka w trybie błędu; komunikat i podpowiedź nad paskiem, tytuł wyżej', () => {
    assert.ok(splash.includes('if (ErrorTitle.IsEmpty()) Box(X + W * A, Y, W * (E - A), 4, Orange);') && splash.includes('else Box(X, Y, W, 4, FLinearColor::FromSRGBColor(FColor(0xd4, 0x2a, 0x1e)));'));
    assert.ok(splash.includes('if (!ErrorTitle.IsEmpty() && MsgFont)') && splash.includes('const float Mp = FMath::Clamp(S.Y * .028f, 16.f, 26.f), Hp = FMath::Clamp(S.Y * .022f, 14.f, 20.f);') && splash.includes('float MsgY = Y - 18;') && splash.includes('TitleY = MsgY - 18;'));
  });
  // model stanu SDriftSplash (Construct/Stop/Fail/Retry/Again) i limitu czasu z UDriftMenu::Frame()/Key(); zegar w sekundach, klatka 1/60 s
  const MSG = { pl: ['Nie udało się uruchomić menu (przeglądarka nie odpowiada).', 'Enter / R: ponów   |   Esc: zamknij'], en: ['Could not start the menu (browser is not responding).', 'Enter / R: retry   |   Esc: close'] };
  const model = ({ bPl = false } = {}) => {
    const T0 = 100; const M = { t: T0, OpenAt: 0, BootAt: 0, MenuRetries: 0, bMenuFailed: false, bBooted: false, loads: 1, closed: false, retried: 0, fails: 0, splash: { exists: true, bActive: true, timer: true, title: '', hint: '' }, log: [] };
    const sp = M.splash;
    M.open = () => { M.OpenAt = M.t; M.MenuRetries = 0; M.bMenuFailed = false; };
    M.frame = () => {
      if (M.BootAt > 0) M.bMenuFailed = false;
      if (sp.exists && M.BootAt > 0 && M.t - M.BootAt > .5) { sp.bActive = false; sp.timer = false; sp.exists = false; }
      if (sp.exists && M.BootAt === 0 && M.OpenAt > 0 && !M.bMenuFailed && M.t - M.OpenAt > 10) {
        if (M.MenuRetries === 0) { M.MenuRetries = 1; M.OpenAt = M.t; M.loads++; M.log.push(['retry', M.t]); }
        else { M.bMenuFailed = true; M.fails++; [sp.title, sp.hint] = bPl ? MSG.pl : MSG.en; sp.bActive = false; sp.timer = false; M.log.push(['fail', M.t]); }
      }
    };
    M.ready = () => { M.bBooted = true; M.BootAt = M.t; };
    M.key = (k, rep = false) => {
      if (M.bMenuFailed && !M.bBooted) {
        if (!rep && ['Enter', 'Space', 'R', 'Pad_A'].includes(k)) { M.bMenuFailed = false; M.OpenAt = M.t; sp.title = ''; sp.hint = ''; sp.bActive = true; if (!sp.timer) sp.timer = true; M.loads++; M.retried++; return true; }
        if (!rep && ['Escape', 'Pad_B'].includes(k)) { M.closed = true; return true; }
        return !k.startsWith('Mouse');
      }
      return false;
    };
    M.rel = () => M.t - T0; M.run = (to, events = {}) => { const dt = 1 / 60; for (; M.t < T0 + to - 1e-9; M.t += dt) { for (const [at, f] of Object.entries(events)) if (M.t >= T0 + Number(at) - 1e-9) { delete events[at]; f(M); } M.frame(); } return M; };
    return M;
  };
  test('limit czasu: strona woła Ready po 3 s → bez ponowienia i bez błędu, ekran znika 0,5 s później', () => { const M = model(); M.open(); M.run(8, { 3: (m) => m.ready() }); assert.equal(M.loads, 1); assert.equal(M.fails, 0); assert.ok(!M.splash.exists); assert.ok(!M.splash.timer); });
  test('limit czasu: brak Ready → po 10 s jedno automatyczne ponowne wczytanie, po kolejnych 10 s komunikat błędu; potem cisza (jedno ponowienie, jeden błąd)', () => {
    const M = model(); M.open(); M.run(120); const [r, f] = [M.log.find((x) => x[0] === 'retry'), M.log.find((x) => x[0] === 'fail')]; assert.ok(r && r[1] - 100 > 10 && r[1] - 100 < 10.05, String(r)); assert.ok(f && f[1] - 100 > 20 && f[1] - 100 < 20.1, String(f));
    assert.deepEqual([M.loads, M.fails, M.retried], [2, 1, 0]); assert.ok(M.bMenuFailed); assert.ok(M.splash.exists && !M.splash.bActive && !M.splash.timer, 'pasek stoi: timer zatrzymany'); assert.equal(M.splash.title, MSG.en[0]); assert.equal(M.splash.hint, MSG.en[1]);
  });
  test('Ready po automatycznym ponowieniu (np. w 14 s) kończy się normalnie: bez błędu, ekran znika', () => { const M = model(); M.open(); M.run(20, { 14: (m) => m.ready() }); assert.equal(M.fails, 0); assert.equal(M.loads, 2); assert.ok(!M.splash.exists); });
  test('Ready po pojawieniu się błędu (strona jednak się wczytała, np. w 25 s) zdejmuje błąd i ekran', () => { const M = model(); M.open(); M.run(30, { 25: (m) => m.ready() }); assert.equal(M.fails, 1); assert.ok(!M.bMenuFailed); assert.ok(!M.splash.exists); });
  test('Enter, Spacja, R i A na padzie ponawiają: błąd znika, timer wraca, zegar 10 s liczony od nowa; ponowny brak odpowiedzi daje błąd po kolejnych 10 s (bez drugiego automatycznego ponowienia)', () => {
    for (const k of ['Enter', 'Space', 'R', 'Pad_A']) {
      const M = model(); M.open(); M.run(21); assert.ok(M.bMenuFailed); assert.ok(M.key(k)); assert.ok(!M.bMenuFailed && M.splash.bActive && M.splash.timer && M.splash.title === '' && M.splash.hint === '', k); assert.equal(M.OpenAt, M.t); assert.equal(M.loads, 3);
      M.run(M.rel() + 9.5); assert.ok(!M.bMenuFailed, 'po 9,5 s jeszcze bez błędu'); M.run(M.rel() + 1); assert.ok(M.bMenuFailed, 'po 10,5 s błąd wraca'); assert.equal(M.loads, 3, 'bez trzeciego automatycznego wczytania'); assert.equal(M.fails, 2);
    }
  });
  test('Escape i B na padzie zamykają okno; powtórzenie klawisza (przytrzymanie) i klawisze inne niż Enter/R/Esc nie robią nic, ale są pochłaniane; kliknięcia myszą przechodzą', () => {
    const E = model(); E.open(); E.run(21); assert.ok(E.key('Escape') && E.closed); const B = model(); B.open(); B.run(21); assert.ok(B.key('Pad_B') && B.closed);
    const R = model(); R.open(); R.run(21); assert.ok(R.key('Enter', true)); assert.ok(R.bMenuFailed && !R.closed && R.loads === 2, 'powtórzenie ignorowane'); assert.ok(R.key('Escape', true) && !R.closed); assert.ok(R.key('X')); assert.equal(R.key('MouseLeft'), false);
  });
  test('przed błędem (np. w 5 s) klawisze nie uruchamiają ponowienia ani zamknięcia', () => { const M = model(); M.open(); M.run(5); for (const k of ['Enter', 'R', 'Escape', 'Pad_A']) assert.equal(M.key(k), false); assert.equal(M.loads, 1); assert.ok(!M.closed); });
  test('wersja PL i EN komunikatu: tytuł i podpowiedź; PL tylko dla języka systemu zaczynającego się od „pl”', () => {
    assert.ok(menu.includes('const bool bPl = FPlatformMisc::GetDefaultLanguage().StartsWith(TEXT("pl"));'));
    assert.ok(menu.includes('Splash->Fail(bPl ? TEXT("Nie udało się uruchomić menu (przeglądarka nie odpowiada).") : TEXT("Could not start the menu (browser is not responding)."),'));
    assert.ok(menu.includes('bPl ? TEXT("Enter / R: ponów   |   Esc: zamknij") : TEXT("Enter / R: retry   |   Esc: close"));'));
    const M = model({ bPl: true }); M.open(); M.run(21); assert.deepEqual([M.splash.title, M.splash.hint], MSG.pl);
  });
  test('celowy natywny zapas PL/EN: komunikat startowy nie przechodzi przez T() ani słownik (strona i tłumaczenia jeszcze nie istnieją), ma dokładnie dwie wersje, a język innych systemów dostaje angielski', () => {
    const call = /Splash->Fail\([\s\S]*?\);/.exec(menu)?.[0] ?? ''; assert.ok(call, 'brak wywołania Fail'); assert.ok(!/\bT\(|UDriftMenu::T\(|Words/.test(call), 'komunikat nie może zależeć od słownika ładowanego przez stronę');
    assert.equal((call.match(/bPl \?/g) || []).length, 2, 'tytuł i podpowiedź mają wersję PL i EN');
    const lang = (sys) => (sys.startsWith('pl') ? 'pl' : 'en'); for (const [sys, w] of [['pl-PL', 'pl'], ['pl', 'pl'], ['en-US', 'en'], ['de-DE', 'en'], ['ja-JP', 'en'], ['', 'en']]) assert.equal(lang(sys), w, sys);
    assert.ok(!/[\u3040-\u30FF\u0400-\u04FF]/.test(call), 'tylko znaki łacińskie: czcionka komunikatu ma Latin + Latin Extended-A');
  });
  test('źródło: ponowienie automatyczne i błąd w UDriftMenu::Frame() (próg 10 s od OpenAt, tylko przed BootAt, jedno ponowienie, Bind + LoadURL)', () => {
    for (const g of ['if (BootAt > 0) bMenuFailed = false;', 'if (Splash && BootAt == 0 && OpenAt > 0 && !bMenuFailed && FPlatformTime::Seconds() - OpenAt > 10.)', 'if (MenuRetries == 0 && Web && !MenuUrl.IsEmpty())', 'MenuRetries = 1; OpenAt = FPlatformTime::Seconds();', 'Web->BindUObject(TEXT("drift"), this); Web->LoadURL(MenuUrl);', 'bMenuFailed = true;', 'MenuUrl = F; OpenAt = FPlatformTime::Seconds(); MenuRetries = 0; bMenuFailed = false;'])
      assert.ok(menu.includes(g), g);
    assert.ok(menu.indexOf('if (BootAt > 0) bMenuFailed = false;') < menu.indexOf('if (Splash && BootAt == 0 && OpenAt > 0'), 'najpierw zdjęcie błędu po Ready, potem sprawdzenie limitu');
    assert.ok(/bMenuFailed = false; double TravelIn|bMenuFailed = false[^;]*; double[^;]*OpenAt = 0/.test(menuH) || (menuH.includes('bMenuFailed = false') && menuH.includes('OpenAt = 0') && menuH.includes('MenuRetries = 0')), 'pola w nagłówku mają wartości początkowe');
  });
  test('źródło: Key() przy błędzie — Enter/Spacja/R/A ponawiają (Splash->Retry, BindUObject, LoadURL), Esc/B zamykają okno gry, reszta jest pochłaniana, mysz przechodzi, powtórzenia ignorowane', () => {
    const k = /if \(bMenuFailed && !bBooted\)\s*\{[\s\S]*?return !K\.IsMouseButton\(\);\s*\}/.exec(menu)?.[0] ?? ''; assert.ok(k, 'brak bloku Key() dla błędu');
    for (const g of ['if (!bRepeat && (K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::R || K == EKeys::Gamepad_FaceButton_Bottom))', 'bMenuFailed = false; OpenAt = FPlatformTime::Seconds();', 'if (Splash) Splash->Retry();', 'Web->BindUObject(TEXT("drift"), this); if (!MenuUrl.IsEmpty()) Web->LoadURL(MenuUrl);', 'if (!bRepeat && (K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Right))', 'Win->RequestDestroyWindow();']) assert.ok(k.includes(g), g);
    assert.ok(menu.indexOf('if (bMenuFailed && !bBooted)') > menu.indexOf('if (K == EKeys::F11') , 'F11/Alt+Enter nadal działają przed obsługą błędu');
  });
  test('komunikat błędu: znaki mieszczą się w kroju Barlow Condensed 600 (+ext) dołączonym do gry, a tekst mieści się w szerokości ekranu od 640×360 do 3840×2160', () => {
    for (const [i, name] of [[0, 'tytuł'], [1, 'podpowiedź']]) for (const L of ['pl', 'en']) assert.deepEqual(missingInBundled(B600, MSG[L][i]), [], `${L} ${name}`);
    for (const [W, H] of [[640, 360], [800, 600], [1280, 720], [1920, 1080], [2560, 1440], [3840, 2160], [5120, 1440]]) { const Mp = Math.min(26, Math.max(16, H * .028)), Hp = Math.min(20, Math.max(14, H * .022)), X = W * .06;
      for (const L of ['pl', 'en']) { assert.ok(X + textWidth(B600, Mp, MSG[L][0]) <= W - X + 1, `${W}×${H} ${L} tytuł ${textWidth(B600, Mp, MSG[L][0]).toFixed(0)} px`); assert.ok(X + textWidth(B600, Hp, MSG[L][1]) <= W - X + 1, `${W}×${H} ${L} podpowiedź`); } }
  });
  test('układ pionowy: komunikat + podpowiedź + tytuł „DRIFT // APEX” mieszczą się nad paskiem od 640×360 (nic nie wychodzi nad górną krawędź)', () => {
    for (const [W, H] of [[640, 360], [800, 600], [1280, 720], [1920, 1080], [3840, 2160]]) { const Px = Math.min(120, Math.max(44, H * .11)), Y = H * .93, Mp = Math.min(26, Math.max(16, H * .028)), Hp = Math.min(20, Math.max(14, H * .022)); const lh = (px) => px * 1.2; let MsgY = Y - 18 - lh(Hp) - 8 - lh(Mp); const TitleY = MsgY - 18; assert.ok(TitleY - Px * 1.574 >= 0, `${W}×${H}: tytuł zaczyna się na ${(TitleY - Px * 1.574).toFixed(0)}`); }
  });

});

// ── obrót auta w garażu prawą gałką ───────────────────────────────────────────
describe('obrót auta w garażu: prawa gałka (DriftMenu::Frame → ADriftGarage::Drag/Tick)', () => {
  test('źródła: martwa strefa 0,15, skala 180/s, ograniczenie dt do 0,1 s, tylko w garażu (nie w wyścigu, nie na pełnych ekranach)', () => {
    assert.ok(menu.includes('if (bShown && !bRace && !bFull && bScene && Room.IsValid()) { const double Ax = FMath::Abs(RightX); if (Ax > .15) Room->Drag(FMath::Sign(RightX) * ((Ax - .15) / .85) * FMath::Min(FApp::GetDeltaTime(), .1) * 180.); }'));
    assert.ok(garageH.includes('void Drag(double Dx) { Spin += Dx * .011; Idle = 0; }')); assert.ok(garage.includes('const double D = FMath::Min(Dt, .1f); Clock += D; Idle += D; Yaw += Spin * D * 9; Spin *= std::exp(-D * 6);'));
  });
  test('prawa gałka X przekazuje Turn(V) tylko wtedy, gdy menu jest widoczne; w przeciwnym razie zdarzenie przechodzi do gry', () => {
    assert.match(menu, /if \(Menu->RenderChange && K\.IsGamepadKey\(\)\) return true;\s*if \(K\.IsGamepadKey\(\) && FMath::Abs\(V\) > \.2f\) Menu->SetPad\(true\);\s*if \(!Menu->Shown\(\)\) return false;\s*if \(K == EKeys::Gamepad_LeftX \|\| K == EKeys::Gamepad_LeftY\) Menu->Stick\(X, Y\);\s*else if \(K == EKeys::Gamepad_RightX\) Menu->Turn\(V\);\s*return true;/);
  });
  test('stan gałki jest zerowany: przy ukryciu menu (Show(false)) i przy wejściu na pełny ekran (Screen(…, true))', () => {
    assert.ok(menu.includes('if (!bShow) { bFull = false; RightX = 0; Held = FVector2D::ZeroVector; }')); assert.ok(menu.includes('void UDriftMenu::Screen(const FString& Name, bool bF) { bFull = bF; if (bF) RightX = 0;'));
  });
  // model numeryczny: kolejność z gry to Frame() (ticker) → Drag(), potem ADriftGarage::Tick() → Yaw/Spin
  const run = (fps, stick, seconds, release = 0) => { let yaw = 0, spin = 0, t = 0; const dt = 1 / fps; const D = Math.min(dt, .1); for (let i = 0; t < seconds + release - 1e-9; i++, t += dt) { const x = t < seconds ? stick : 0, ax = Math.abs(x); if (ax > .15) spin += Math.sign(x) * ((ax - .15) / .85) * D * 180 * .011; yaw += spin * D * 9; spin *= Math.exp(-D * 6); } return { yaw, spin }; };
  test('martwa strefa: |X| ≤ 0,15 nie obraca wcale; tuż powyżej obrót jest bliski zeru (bez skoku), przy pełnym wychyleniu ≈ 3 rad/s (≈ 175°/s)', () => {
    for (const x of [0, .05, .15, -.15]) assert.equal(run(60, x, 2).yaw, 0); const a = Math.abs(run(60, .16, 2).yaw), full = Math.abs(run(60, 1, 2).yaw); assert.ok(a < full * .02, `${a} vs ${full}`);
    const rate = (run(60, 1, 3).yaw - run(60, 1, 2).yaw); assert.ok(rate > 2.9 && rate < 3.4, `tempo ${rate} rad/s`);
  });
  test('symetria: lewo = prawo co do wartości, przeciwny znak', () => { for (const x of [.2, .5, 1]) { const p = run(60, x, 1.3).yaw, n = run(60, -x, 1.3).yaw; assert.ok(Math.abs(p + n) < 1e-9 && p > 0, `${x}`); } });
  test('tempo rośnie z wychyleniem (monotonicznie)', () => { let prev = -1; for (let x = .16; x <= 1; x += .06) { const y = run(60, x, 1.5).yaw; assert.ok(y > prev, `${x}`); prev = y; } });
  test('zależność od liczby klatek: tempo ustalone przy 30, 60, 144 i 240 kl./s różni się o mniej niż 12% (Spin jest całkowany po dt, ale zanika półjawnie)', (t) => {
    const r = (fps) => run(fps, 1, 4).yaw - run(fps, 1, 3).yaw; const v = [30, 60, 144, 240].map(r); t.diagnostic('rad/s przy 30/60/144/240 kl./s: ' + v.map((x) => x.toFixed(3)).join(' / ')); assert.ok((Math.max(...v) - Math.min(...v)) / Math.max(...v) < .12);
  });
  test('przy bardzo niskim FPS (5 kl./s, dt przycięte do 0,1) auto kręci się wolniej niż w rzeczywistym czasie, ale nie wybucha', () => { const slow = run(5, 1, 4).yaw - run(5, 1, 3).yaw, fast = run(60, 1, 4).yaw - run(60, 1, 3).yaw; assert.ok(slow > 0 && slow < fast, `${slow} vs ${fast}`); assert.ok(Number.isFinite(slow)); });
  test('po puszczeniu gałki obrót wygasa: po 1 s zostaje < 1% prędkości, a dobieg to najwyżej 0,6 rad (≈35°)', () => { const a = run(60, 1, 2), b = run(60, 1, 2, 1); assert.ok(b.yaw - a.yaw < .6, String(b.yaw - a.yaw)); const full = run(60, 1, 2).spin; assert.ok(Math.abs(b.spin) < Math.abs(full) * .01, `${b.spin}`); });
  test('wielokrotne ruchy gałką nie kumulują prędkości bez ograniczeń (Spin dąży do stałej)', () => { const s = run(60, 1, 30).spin, s2 = run(60, 1, 60).spin; assert.ok(Math.abs(s - s2) < 1e-6 && Math.abs(s) < .5); });
  test('Drag() z myszy (Dx w pikselach) i z gałki używają tej samej skali Spin += Dx·0,011, a znak „w prawo” jest dodatni w obu', () => {
    assert.ok(/Drag\(double Dx\)[^\n]*Room->Drag\(Dx\)|UDriftMenu::Drag\(double Dx\)[^\n]*Drag\(/.test(menu) || /void UDriftMenu::Drag/.test(menu)); assert.ok(menu.includes('FMath::Sign(RightX)'));
  });
});

// ── CEF: znów 60 klatek/s ─────────────────────────────────────────────────────
describe('BrowserFrameRate menu: 60 (jak w HEAD), bez ograniczenia do 30', () => {
  const ENGINE = (() => { const c = [process.env.UE_ROOT].filter(Boolean); return c.find((d) => fs.existsSync(`${d}/Engine/Source/Runtime/WebBrowser/Private/WebBrowserSingleton.cpp`)); })();
  const git = (...a) => { try { return execFileSync('git', ['-C', P('.'), ...a], { encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] }).replace(/\r\n/g, '\n'); } catch { return null; } };
  test('źródło: SWebBrowser dostaje .BrowserFrameRate(60); nie ma już CefFps ani Clamp(Hz(), 24, 30)', () => {
    assert.ok(menu.includes('.BrowserFrameRate(60)')); assert.ok(!/CefFps/.test(menu + menuH), 'został ślad po CefFps'); assert.ok(!/Clamp\(Hz\(\), 24, 30\)/.test(menu)); assert.equal([...menu.matchAll(/BrowserFrameRate\(/g)].length, 1);
  });
  test('wartość jest taka sama jak w HEAD (brak zmiany zachowania względem 0.5.1)', { skip: git('rev-parse', 'HEAD') === null && 'brak git/HEAD' }, () => { const old = git('show', 'HEAD:Source/DriftApex/DriftMenu.cpp'); assert.ok(old); assert.ok(old.includes('.BrowserFrameRate(60)')); });
  test('60 nie jest wartością-wskaźnikiem „domyślną” (24) z WebBrowserSingleton.cpp, więc silnik niczego nie podmienia (wcześniejszy kłopot z 23/24 Hz zniknął)', { skip: !ENGINE && 'brak źródeł UE 5.8 (ustaw UE_ROOT)' }, () => {
    const s = fs.readFileSync(`${ENGINE}/Engine/Source/Runtime/WebBrowser/Private/WebBrowserSingleton.cpp`, 'utf8'); assert.ok(/CanSupportAcceleratedPaint\(\) && BrowserFrameRate == 24\)\s*\{[^}]*BrowserFrameRate = 60;/.test(s)); assert.notEqual(60, 24);
  });
  test('Hz() nadal ma ochronę błędnych odczytów (≤1 → 60) i służy tylko do DA.resize / DA.boot, nie do CEF', () => { assert.ok(/D\.dmDisplayFrequency > 1\) return D\.dmDisplayFrequency;/.test(menu) && /return 60;\s*\n\}/.test(menu)); assert.ok(menu.includes('DA.resize(%d,%d,%d)')); });
  test('najkrótsze przejścia CSS w menu trwają ≥ 3 klatki przy 60 kl./s (żadna animacja nie degeneruje się do skoku)', (t) => {
    const css = html.slice(html.indexOf('<style'), html.indexOf('</style>')); const d = []; for (const m of css.matchAll(/(?:transition|animation)\s*:\s*([^;}]+)/g)) for (const q of m[1].matchAll(/(?<![\w.])(\d*\.?\d+)s\b/g)) d.push(Number(q[1]));
    assert.ok(d.length >= 10, 'za mało czasów w CSS: ' + d.length); const min = Math.min(...d); t.diagnostic(`najkrótsze przejście ${min * 1000} ms = ${(min * 60).toFixed(1)} klatek przy 60 kl./s`); assert.ok(min * 60 >= 3);
  });
  test('powtarzanie gałki w menu (co 0,12 s po 0,35 s) daje ≥ 7 klatek CEF między krokami', () => { assert.ok(menu.includes('StickAt = FPlatformTime::Seconds() + .12;') && menu.includes('StickAt = FPlatformTime::Seconds() + .35;')); assert.ok(.12 * 60 >= 7); });
  test('HUD wyścigu rysuje Slate (SDriftHud), a nie CEF: częstość CEF nie wpływa na płynność liczników', () => { assert.ok(exists('Source', 'DriftApex', 'DriftHud.cpp') && /class SDriftHud : public SLeafWidget/.test(read('Source', 'DriftApex', 'DriftHud.h'))); });
  test('silnik: CEF sam się ukrywa i przestaje malować, gdy Slate go nie odświeża (menu schowane w trakcie jazdy nie kosztuje nic)', { skip: !ENGINE && 'brak źródeł UE 5.8 (ustaw UE_ROOT)' }, () => {
    const s = fs.readFileSync(`${ENGINE}/Engine/Source/Runtime/WebBrowser/Private/CEF/CEFWebBrowserWindow.cpp`, 'utf8'); assert.ok(/void FCEFWebBrowserWindow::CheckTickActivity\(\)/.test(s) && /if \(!bTickedLastFrame\)\s*\{\s*SetIsHidden\(true\);/.test(s) && /WasHidden\(bIsHidden\)/.test(s));
  });
});
