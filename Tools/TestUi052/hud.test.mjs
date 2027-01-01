// Testy UI 0.5.2: geometria HUD (model wzorów z DriftHud.cpp + metryki prawdziwych czcionek gry), funkcje pomocnicze HUD,
// łamanie wierszy ekranu ładowania i lżejszy cień napisów (6 zamiast 25 rysowań), osłony NaN/∞ i łamanie UTF-16.
// HUD jest rysowany przez Slate, więc nie da się go uruchomić poza silnikiem: model liczy prostokąty z tych samych wzorów,
// a testy „model zgadza się ze źródłem” padną, gdy ktoś zmieni wzory w DriftHud.cpp bez poprawienia modelu.
// Uruchomienie z folderu UE5/DriftApex:  node --test "Tools/TestUi052/*.test.mjs"
import { test, describe } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { read, P, bundleTable, hudDict, tr, LANGS, hud, hudRaw, overlap, cl, normal, base, wrapText, S600, S700, S800, B500, B600 } from './lib.mjs';

const src = read('Source', 'DriftApex', 'DriftHud.cpp');
const table = bundleTable();

// ── model zgodny ze źródłem ───────────────────────────────────────────────────
describe('model układu HUD zgadza się z DriftHud.cpp', () => {
  const snippets = [
    'Mx = Cl(14, 2.4 * Qw, 42), My = Cl(12, 3.2 * Qh, 34)', 'Wd = Cl(120, 21 * Qh, 196), X = W - Mx - Wd', 'Wd = Cl(190, 31 * Qh, 270), X = W - Mx - Wd, Bot = H - My', 'Vs = Cl(62, 11.5 * Qh, 108), Gs = Cl(28, 5 * Qh, 46)',
    'Fs = Cl(40, 7.4 * Qh, 72), Ms = Cl(25, 4.3 * Qh, 40), As = Cl(22, 3.6 * Qh, 32), Cx = W / 2', 'Fs = bPos ? 28 : Cl(36, 6.2 * Qh, 60)', 'Ps = Cl(46, 8 * Qh, 84)', 'Y = H - Cl(24, 9 * Qh, 90) - Bh',
    'Y = FMath::Max((D.bCab ? 37.5 : 24) * Qh, LeftBot + 26)', 'Fs = Cl(23, 3.9 * Qh, 36), X = Cl(20, 2.2 * Qw, 44)', 'Hd = Cl(58, 11 * Qh, 96), K = Hd / 84, Dx = X - 16 - 44 * K', 'Bw = Tw + 47, Bh = Th + 18',
    'Y -= 9 + 13;', 'Y -= 14;', 'Uy = Y - 3 - 17', 'X + Wd - Gw - 12 - P.Wide(S800, Vs, V)', 'Y += Wd + 7;', 'Y += 8;', 'Y += Lh + 10;', 'Ped = Ph * 2 + 4',
    // 0.5.2 po poprawkach: małe okna (środkowy blok między lewym blokiem a mapą, komunikat odsunięty od tablicy/ikony uszkodzeń)
    'LeftRight = FMath::Max(LeftRight, Mx + P.Wide(S800, Ps, D.Pos))', 'LeftRight = FMath::Max(LeftRight, Mx + P.Wide(S700, Fs, Sc))', 'LeftRight = FMath::Max(LeftRight, X + P.Wide(S600, 22, T))', 'LeftRight = FMath::Max(LeftRight, X + Tw + 10 + P.Wide(S600, 22, Delta))',
    'MapLeft = X;', 'BrLeft = X;', 'BrLeft = FMath::Min(BrLeft, Dx);', 'const double DriftMin = LeftRight + 10, DriftMax = MapLeft - 10, DriftAvail = DriftMax - DriftMin;', 'if (DriftAvail > 60)',
    'BarW = FMath::Min(BarW, DriftAvail - 2);', 'Half = FMath::Max3(PtsW, Mw + 26 + Aw, BarW + 2) / 2;', 'const double Fit = Cl(.55, DriftAvail / (2 * Half), 1.); Fs *= Fit; Ms *= Fit; As *= Fit; Measure();',
    'if (Cx - Half < DriftMin) Cx = FMath::Min(DriftMax - Half, DriftMin + Half);', 'else if (Cx + Half > DriftMax) Cx = FMath::Max(DriftMin + Half, DriftMax - Half);',
    'const double LimR = FMath::Min(W - Mx, BrLeft - 12), MaxW = LimR - Mx;', 'if ((X + Bw > LimR || X < Mx) && MaxW > 80)', 'Tpx = Cl(12., Tpx * FMath::Max(1., MaxW - 47) / FMath::Max(1., Tw), 20.);', 'X = FMath::Max(Mx, FMath::Min(X, LimR - Bw));',
    'Bw > MaxW && MaxW > 80 ? P.Wrap(B600, Tpx, Toast, FMath::Max(Tpx + 1, MaxW - 47))', 'Bw = FMath::Min(MaxW, Mw + 47); Bh = Th * TLines.Num() + 18; X = FMath::Max(Mx, FMath::Min(W / 2 - Bw / 2, LimR - Bw)); Y = FMath::Max(My, H - Cl(24, 9 * Qh, 90) - Bh);',
    'P.Box(C.X - Mw / 2 * Pop', 'P.Box(Cx - BarW / 2 - 1, Y - 1, BarW + 2, 5',
  ];
  for (const s of snippets) test(s, () => assert.ok(src.includes(s), 'we wzorze zmieniono: ' + s));
  test('metryki wiersza: Normal() i Base() odpowiadają źródłu', () => {
    assert.ok(src.includes('const double Up = F < 3 ? 1.135 : 1.0, Dn = F < 3 ? .439 : .2;')); assert.ok(src.includes('std::round(1.135 * Px) + std::round(.439 * Px) : std::round(Px) + std::round(.2 * Px)'));
    assert.equal(normal(S600, 22), 35); assert.equal(normal(B500, 15), 18); assert.equal(normal(B500, 17), 20); assert.equal(base(B500, 15, 18), 15 + Math.floor((18 - 15 - 3) / 2));
  });
});

// ── rozmiary okna ─────────────────────────────────────────────────────────────
const LATIN_LABELS = (l) => { const d = hudDict(table, l), g = (k) => tr(d, k); return { time: g('Czas'), rec: g('Rekord'), dist: g('Dystans'), prog: g('Postęp'), gas: g('Gaz'), brk: g('Hamulec') }; };
const toastsOf = (l) => {
  const d = hudDict(table, l), g = (k) => tr(d, k); const longest = (a) => a.map(g).sort((x, y) => y.length - x.length)[0];
  return [g('POZA TRASĄ \u2014 X / \u25A1: POWRÓT NA DROGĘ'), g('POZA TRASĄ \u2014 R: POWRÓT NA DROGĘ'), g('KAMERA: {0}').replace('{0}', longest(['IZOMETRYCZNA', 'BLISKA', 'DALEKA', 'OBROTOWA', 'ZA AUTEM', 'Z MASKI', 'Z KABINY'])),
    g('ASYSTA: {0}').replace('{0}', longest(['WYŁ.', 'NISKA', 'STANDARD', 'WYSOKA'])), g('PUNKT KONTROLNY {0}').replace('{0}', '2') + '  00:00.000', g('USZKODZENIA {0}/3').replace('{0}', '3'), g('SKRZYNIA MANUALNA'), g('NOWE OKRĄŻENIE')];
};
const BONUS = [['INSANE COMBO', '+2 500'], ['CLEAN TRANSITION', '+350'], ['PERFECT DRIFT', '+800']];
const PAIRS = [['left', 'drift'], ['left', 'mapFoot'], ['drift', 'mapFoot'], ['drift', 'bonus'], ['left', 'bonus'], ['mapFoot', 'br'], ['mapFoot', 'wear'], ['toast', 'br'], ['toast', 'wear'], ['toast', 'left'], ['toast', 'bonus'], ['bonus', 'br'], ['drift', 'toast']];
/** Wszystkie kolizje i wyjścia poza ekran dla jednego rozmiaru, po wszystkich językach i wszystkich komunikatach. */
function problems(W, H, opt = {}) {
  const out = new Set();
  for (const l of LANGS) for (const toast of toastsOf(l)) {
    const r = hud(W, H, { labels: LATIN_LABELS(l), toast, wear: true, pos: '6/6', bonus: BONUS, endless: !!opt.endless, cab: !!opt.cab, dist: opt.dist });
    for (const [a, b] of PAIRS) { const o = r[a] && r[b] && overlap(r[a], r[b]); if (o) out.add(`${a} × ${b}: ${o.x.toFixed(0)}×${o.y.toFixed(0)} px (${l}, "${toast}")`); }
    for (const k of ['left', 'drift', 'map', 'br', 'bonus', 'toast', 'wear']) { const q = r[k]; if (q && (q.x0 < -.5 || q.y0 < -.5 || q.x1 > W + .5 || q.y1 > H + .5)) out.add(`${k} poza ekranem (${l})`); }
    if (!r.mapTwoRows && r.mapLabel.x1 > r.mapValue.x0 - 4 * (r.uiScale || 1) - 1e-6 || r.mapTwoRows && overlap(r.mapLabel, r.mapValue)) out.add(`podpis mapy dotyka wartości (${l})`); if (r.pedalBar < 50) out.add(`pasek pedałów ${r.pedalBar.toFixed(0)} px (${l})`); if (r.speedX < r.brX - .5) out.add(`prędkość wystaje w lewo (${l})`);
  }
  return [...out];
}
const SUPPORTED = [[1280, 720], [1366, 768], [1440, 900], [1600, 900], [1920, 1080], [1920, 1200], [2560, 1080], [2560, 1440], [3440, 1440], [3840, 2160], [5120, 1440], [1280, 1024], [1280, 800]];
const SMALL = [[640, 360], [800, 600], [1024, 768]];
const DISTS = ['888 m', '8\u2009888 m', '88\u2009888 m', '88\u2009888\u2009888 m']; // do 8 cyfr (Int() wstawia wąskie spacje)
describe('geometria HUD: rozmiary od 1280×720 w górę, wszystkie języki i komunikaty', () => {
  for (const [W, H] of SUPPORTED) {
    test(`${W}×${H}: bez nakładania się bloków i bez wyjścia poza ekran`, () => assert.deepEqual(problems(W, H), []));
    test(`${W}×${H}: tryb bez końca i widok z kabiny`, () => { assert.deepEqual(problems(W, H, { endless: true }), []); assert.deepEqual(problems(W, H, { cab: true }), []); });
  }
});
describe('geometria HUD: małe okna (od 640×360), wszystkie języki, komunikaty, uszkodzenia, tryby', () => {
  // Poprawka 0.5.2: środkowy blok mieści się między lewym blokiem a mapą (kurczy się do .55), komunikat u dołu odsuwa się od ikony uszkodzeń/tablicy,
  // zmniejsza do 12 px i zawija. Model liczy to samo (lib.mjs), więc asercje są takie same jak dla dużych okien.
  const EXTRA = [[720, 405], [800, 450], [854, 480], [960, 540], [1024, 576], [1024, 600], [640, 480]];
  for (const [W, H] of [...SMALL, ...EXTRA]) {
    test(`${W}×${H}: bez kolizji i bez wyjścia poza ekran`, () => assert.deepEqual(problems(W, H), []));
    test(`${W}×${H}: tryb bez końca i widok z kabiny`, () => { for (const dist of DISTS) assert.deepEqual(problems(W, H, { endless: true, dist }), [], dist); assert.deepEqual(problems(W, H, { cab: true }), []); });
  }
  test('640×360: środkowy blok mieści się w przerwie między lewym blokiem a mapą (±1 px), a skala nie schodzi poniżej .55', () => {
    for (const l of LANGS) { const r = hud(640, 360, { labels: LATIN_LABELS(l), toast: '', wear: true, pos: '6/6' }); assert.ok(r.driftAvail > 60, String(r.driftAvail)); assert.ok(r.drift.x0 >= r.leftRight + 10 - 1 && r.drift.x1 <= r.mapLeft - 10 + 1, `${l}: ${r.drift.x0.toFixed(0)}–${r.drift.x1.toFixed(0)} poza ${(r.leftRight + 10).toFixed(0)}–${(r.mapLeft - 10).toFixed(0)}`); assert.ok(r.driftFit >= .55); }
  });
  test('640×360: komunikat nigdy nie wchodzi na tablicę/ikonę uszkodzeń i ma pismo ≥ 12 px; po zawinięciu każdy wiersz mieści się w ramce', (t) => {
    let minPx = 20, wrapped = 0;
    for (const l of LANGS) for (const toast of toastsOf(l)) { const r = hud(640, 360, { labels: LATIN_LABELS(l), toast, wear: true }); assert.ok(r.toast.x1 <= r.brLeft - 12 + .5, `${l} "${toast}": prawa krawędź ${r.toast.x1.toFixed(0)} > ${(r.brLeft - 12).toFixed(0)}`); assert.ok(r.toast.x0 >= r.Mx - .5); assert.ok(r.toastPx >= 12 && r.toastPx <= 20); minPx = Math.min(minPx, r.toastPx); if (r.toastLines) { wrapped++; for (const w of r.toastLineWidths) assert.ok(w + 47 <= r.toast.x1 - r.toast.x0 + .5, `${l}: wiersz ${w.toFixed(0)} px w ramce ${(r.toast.x1 - r.toast.x0).toFixed(0)} px`); } }
    t.diagnostic(`najmniejsze pismo komunikatu na 640×360: ${minPx.toFixed(1)} px; zawiniętych komunikatów: ${wrapped}`);
  });
  test('tryb bez końca: dystans do 8 cyfr we wszystkich 13 językach zachowuje odstęp ≥ 8 px między podpisem a wartością (pismo maleje, nie niżej niż 10 px), na każdym rozmiarze od 320×180 do 3840×2160', () => {
    for (const [W, H] of [[320, 180], [480, 270], [400, 300], ...SMALL, ...EXTRA, ...SUPPORTED, [3840, 2160]]) for (const l of LANGS) for (const dist of DISTS) {
      const r = hud(W, H, { labels: LATIN_LABELS(l), endless: true, dist }), k = r.uiScale || 1; const id = `${W}×${H} ${l} "${dist}"`;
      assert.ok(r.mapFont / k >= 10 - 1e-9 && r.mapFont / k <= 17 + 1e-9, `${id}: pismo ${(r.mapFont / k).toFixed(2)}`);
      if (!r.mapTwoRows) { assert.ok(r.mapGap / k >= 6 - 1e-6, `${id}: odstęp ${(r.mapGap / k).toFixed(2)} px`); if (r.mapFont / k < 17 - 1e-9 && r.mapFont / k > 10 + 1e-9) assert.ok(Math.abs(r.mapGap / k - 8) < .5, `${id}: pismo dopasowane, więc odstęp ≈ 8, jest ${(r.mapGap / k).toFixed(2)}`); assert.ok(r.mapLabel.x1 < r.mapValue.x0, id); }
      else assert.ok(!overlap(r.mapLabel, r.mapValue), id);
      assert.ok(r.mapValue.x1 <= r.map.x1 + .5 && r.mapLabel.x0 >= r.map.x0 - .5, `${id}: napisy wystają poza mapę`);
    }
  });
  test('tryb bez końca: bardzo długi podpis (tłumaczenie 3× dłuższe) przechodzi w drugi wiersz, a wartość jest pod nim, wyrównana do prawej, bez kolizji z tablicą', () => {
    for (const [W, H] of [[640, 360], [800, 600], [1280, 720]]) { const r = hud(W, H, { labels: { ...LATIN_LABELS('en'), dist: 'DYSTANS DYSTANS DYSTANS' }, endless: true, dist: '88\u2009888\u2009888 m', wear: true, pos: '6/6' }); assert.ok(r.mapTwoRows, `${W}×${H}`);
      assert.ok(r.mapValue.y0 >= r.mapLabel.y0 + 5 && !overlap(r.mapLabel, r.mapValue)); assert.ok(Math.abs(r.mapValue.x1 - r.map.x1) < 1, 'wartość przy prawej krawędzi mapy'); assert.equal(overlap(r.mapFoot, r.br), null, `${W}×${H}: drugi wiersz nachodzi na tablicę`); assert.equal(overlap(r.mapFoot, r.drift), null); }
  });
  test('źródło: dopasowanie podpisu i wartości dystansu (PairW + 8 > Wd → pismo maleje do ≥ 10 px; Lw + Vw + 6 ≤ Wd → jeden wiersz, inaczej wartość pod podpisem)', () => {
    for (const g of ['double Mf = 17.; const double PairW = P.Wide(B500, Mf, Lab) + P.Wide(S700, Mf, Val);', 'if (PairW + 8 > Wd) Mf = Cl(10., Mf * FMath::Max(1., Wd - 8) / FMath::Max(1., PairW), 17.);',
      'if (Lw + Vw + 6 <= Wd) { P.Text(B500, Mf, Lab, X, Y + FPen::Base(B500, Mf, Lh), White); P.Right(S700, Mf, Val, X + Wd, Y + FPen::Base(S700, Mf, Vh), White); }', 'P.Right(S700, Mf, Val, X + Wd, Y + Lh + FPen::Base(S700, Mf, Vh), White)',
      'Val = D.bEndless ? Int(D.Dist) + TEXT(" m")']) assert.ok(src.includes(g), g);
  });
  test('poniżej 640×360 (320×180, 400×300, 480×270, 480×360, 640×300, 600×400) HUD liczy się w przestrzeni ≥ 640×360 i skaluje równomiernie: bez kolizji i bez wyjścia poza ekran', () => {
    for (const [W, H] of [[320, 180], [400, 300], [480, 270], [480, 360], [640, 300], [600, 400], [500, 800]]) { assert.deepEqual(problems(W, H), [], `${W}×${H}`); for (const dist of DISTS) assert.deepEqual(problems(W, H, { endless: true, dist }), [], `${W}×${H} ${dist}`); assert.deepEqual(problems(W, H, { cab: true }), [], `${W}×${H} kabina`); }
  });
  test('480×270 to dokładnie 640×360 pomniejszone do .75 (podobieństwo wszystkich bloków), a skala nigdy nie przekracza 1 ani nie schodzi poniżej .25', () => {
    const a = hud(640, 360, { wear: true, pos: '6/6', toast: 'KAMERA: BLISKA' }), b = hud(480, 270, { wear: true, pos: '6/6', toast: 'KAMERA: BLISKA' }); assert.ok(Math.abs(b.uiScale - .75) < 1e-12);
    for (const n of ['left', 'map', 'br', 'drift', 'wear', 'toast', 'mapFoot']) for (const c of ['x0', 'y0', 'x1', 'y1']) assert.ok(Math.abs(b[n][c] - a[n][c] * .75) < 1e-6, `${n}.${c}`);
    assert.equal(hud(640, 360).uiScale, undefined, '640×360 i więcej bez skalowania'); for (const [W, H] of [[1, 1], [50, 50], [100, 4000], [4000, 100], [639, 3000], [3000, 359]]) { const r = hud(W, H, { wear: true, toast: 'X' }); assert.ok(r.uiScale >= .25 - 1e-12 && r.uiScale <= 1, `${W}×${H}: ${r.uiScale}`); }
  });
  test('źródło: UiScale = Cl(.25, min(W/640, H/360), 1) tylko dla okien poniżej 640×360; układ w potomnej geometrii o rozmiarze W/UiScale × H/UiScale', () => {
    for (const g of ['const double UiScale = (W < 640 || H < 360) ? Cl(.25, FMath::Min(W / 640., H / 360.), 1.) : 1.;', 'const FGeometry G2 = UiScale < 1. ? G.MakeChild(FVector2f(W / UiScale, H / UiScale), FSlateLayoutTransform(float(UiScale))) : G;', 'W /= UiScale; H /= UiScale;']) assert.ok(src.includes(g), g);
    assert.ok(src.indexOf('if (!std::isfinite(W) || !std::isfinite(H) || W <= 0 || H <= 0) return Layer;') < src.indexOf('const double UiScale'), 'najpierw osłona NaN/0, potem skala');
  });
  test('640×360: pas środkowy i boczne bloki mieszczą się w pionie', () => { const r = hud(640, 360, { wear: true, pos: '6/6' }); assert.ok(r.br.y0 >= r.map.y1 - 1, `mapa kończy się ${r.map.y1.toFixed(0)}, tablica zaczyna ${r.br.y0.toFixed(0)}`); });
});
describe('geometria HUD: ograniczenia i zachowanie w przypadkach skrajnych', () => {
  test('marginesy trzymają się widełek (14–42 i 12–34) w całej siatce rozmiarów', () => { for (let W = 100; W <= 6000; W += 175) for (let H = 100; H <= 3000; H += 130) { const r = hudRaw(W, H); assert.ok(r.Mx >= 14 && r.Mx <= 42 && r.My >= 12 && r.My <= 34, `${W}×${H}`); } });
  test('rozmiary rosną monotonicznie z wysokością okna (mapa, tablica, prędkość)', () => { let a = 0, b = 0; for (let H = 200; H <= 2400; H += 40) { const r = hudRaw(1920, H); assert.ok(r.mapW >= a && r.brW >= b); a = r.mapW; b = r.brW; } });
  test('mapa nigdy nie jest szersza niż 196 px, tablica nie szersza niż 270 px', () => { for (const H of [100, 540, 1080, 2160, 8000]) { const r = hudRaw(1920, H); assert.ok(r.mapW <= 196 && r.brW <= 270); assert.ok(r.mapW >= 120 && r.brW >= 190); } });
  test('okno 0×0, 1×1 i 50×50: wszystkie współrzędne są skończone (bez NaN/Infinity)', () => {
    for (const [W, H] of [[0, 0], [1, 1], [50, 50], [10, 4000], [4000, 10]]) { const r = hud(W, H, { wear: true, toast: 'X', bonus: BONUS, pos: '1/6' }); for (const [k, v] of Object.entries(r)) { if (typeof v === 'number') assert.ok(Number.isFinite(v), `${W}×${H} ${k}`); else if (v && typeof v === 'object' && 'x0' in v) for (const n of Object.values(v)) assert.ok(Number.isFinite(n), `${W}×${H} ${k}`); } }
  });
  test('słupki obrotów mają dodatnią szerokość od najmniejszej tablicy (Wd=190): (190−63)/22 > 5 px', () => { assert.ok((190 - 63) / 22 > 5); });
  test('najdłuższa pozycja w wyścigu („6/6”) i wynik 9-cyfrowy nie wchodzą w środkowy blok na 1280×720', () => {
    const r = hud(1280, 720, { pos: '6/6', score: '888 888 888', rec: '888 888 888', clock: '88:88.888' }); assert.equal(overlap(r.left, r.drift), null, `lewy blok kończy się na ${r.left.x1.toFixed(0)}, środkowy zaczyna na ${r.drift.x0.toFixed(0)}`);
  });
  test('premie zaczynają się pod lewym blokiem (LeftBot + 26) i nie kończą poniżej tablicy prędkości na 1280×720', () => { const r = hud(1280, 720, { bonus: BONUS, pos: '6/6' }); assert.ok(r.bonus.y0 >= r.leftBot + 25.9); assert.equal(overlap(r.bonus, r.br), null); });
});

// ── ekran ładowania: ile wierszy opisu mieści się nad paskiem ─────────────────
describe('ekran ładowania HUD: układ od dołu', () => {
  const stack = (W, H, lines) => { const Qw = W / 100, Qh = H / 100, Bot = H - 7 * Qh, PtH = Math.max(normal(B500, 17), normal(S700, 17)), Pt = Bot - 11 - PtH, Ph = normal(B500, 22), Ptop = Pt - 5 - 30 - Ph * lines, Fs = cl(44, 11 * Qh, 120), Hh = Fs * .9; return { titleTop: Ptop - 12 - Hh, Ptop, Wd: W - 12 * Qw }; };
  test('model zgadza się ze źródłem', () => { for (const s of ['Bot = H - 7 * Qh, L = 6 * Qw, Wd = W - 12 * Qw', 'Pt = Bot - 11 - PtH', 'Ptop = Pt - 5 - 30 - Ph * Lines.Num()', 'FMath::Min(Wd, 34. * 22.)']) assert.ok(src.includes(s), s); });
  test('na 1280×720 mieści się co najmniej 6 wierszy opisu, zanim tytuł wyjdzie nad ekran', () => assert.ok(stack(1280, 720, 6).titleTop >= 0, String(stack(1280, 720, 6).titleTop)));
  test('na 640×360 mieszczą się co najmniej 4 wiersze', () => assert.ok(stack(640, 360, 4).titleTop >= 0));
  test('szerokość łamania to min(0,88·W, 748)', () => { assert.equal(Math.min(stack(1920, 1080, 1).Wd, 34 * 22), 748); assert.ok(Math.min(stack(800, 600, 1).Wd, 748) < 748); });
});

// ── funkcje pomocnicze HUD: porty z anonimowej przestrzeni nazw ───────────────
const THIN = '\u2009';
const Int = (V) => { if (!Number.isFinite(V)) return '0'; let S = String(BigInt(cl(-9e18, Math.floor(V + .5), 9e18))); const from = S.startsWith('-') ? 1 : 0; for (let i = S.length - 3; i > from; i -= 3) S = S.slice(0, i) + THIN + S.slice(i); return S; };
const Clock = (T) => { if (!Number.isFinite(T) || T <= 0) return '--:--.---'; T = Math.min(T, 3599999.999); const M = Math.trunc(T / 60); const p = (n, w) => String(n).padStart(w, '0'); return `${p(M, 2)}:${p(Math.trunc(T % 60), 2)}.${p(Math.trunc((T * 1000) % 1000), 3)}`; };
const Ease = (X) => { if (Number.isNaN(X)) return 0; X = cl(0, X, 1); let T = X; for (let i = 0; i < 6; i++) { const U = 1 - T, F = 3 * U * U * T * .25 + 3 * U * T * T * .25 + T * T * T - X, Q = 3 * U * U * .25 + 3 * T * T * .75; T = cl(0, T - F / Math.max(Q, 1e-5), 1); } const U = 1 - T; return 3 * U * U * T * .1 + 3 * U * T * T + T * T * T; };
describe('Int(), Clock(), Ease() z DriftHud.cpp', () => {
  test('porty zgadzają się ze źródłem', () => {
    assert.ok(src.includes('FString Int(double V) { if (!std::isfinite(V)) return TEXT("0"); FString S = FString::Printf(TEXT("%lld"), int64(FMath::Clamp(std::floor(V + .5), -9e18, 9e18))); const int32 From = S.StartsWith(TEXT("-")) ? 1 : 0; for (int32 I = S.Len() - 3; I > From; I -= 3) S.InsertAt(I, TCHAR(0x2009)); return S; }'));
    assert.ok(src.includes('if (!std::isfinite(T) || T <= 0) return TEXT("--:--.---"); T = FMath::Min(T, 3599999.999); const int32 M = int32(T / 60); return FString::Printf(TEXT("%02d:%02d.%03d"), M, int32(std::fmod(T, 60.)), int32(std::fmod(T * 1000, 1000.)));'));
    assert.ok(src.includes('double Ease(double X) { if (std::isnan(X)) return 0.; X = FMath::Clamp(X, 0., 1.);'));
    assert.ok(src.includes('const double U = 1 - T, F = 3 * U * U * T * .25 + 3 * U * T * T * .25 + T * T * T - X, Q = 3 * U * U * .25 + 3 * T * T * .75; T = FMath::Clamp(T - F / FMath::Max(Q, 1e-5), 0., 1.); } const double U = 1 - T; return 3 * U * U * T * .1 + 3 * U * T * T + T * T * T;'));
  });
  test('Int: tysiące oddziela wąska spacja; zero, ujemne, zaokrąglanie', () => {
    const c = [[0, '0'], [7, '7'], [999, '999'], [1000, `1${THIN}000`], [12450, `12${THIN}450`], [1234567, `1${THIN}234${THIN}567`], [-123, '-123'], [-1234, `-1${THIN}234`], [-1234567, `-1${THIN}234${THIN}567`], [0.49, '0'], [0.5, '1'], [2.5, '3'], [-0.4, '0'], [-0.6, '-1'], [999.5, `1${THIN}000`], [99999.5, `100${THIN}000`], [1e12, `1${THIN}000${THIN}000${THIN}000${THIN}000`]];
    for (const [v, w] of c) assert.equal(Int(v), w, String(v));
  });
  test('Int: nigdy nie zaczyna się od separatora i separator stoi co 3 cyfry od końca', () => { for (let v = -2e6; v <= 2e6; v += 99991) { const s = Int(v); assert.ok(!/^[-]?\u2009/.test(s), s); assert.ok(/^-?\d{1,3}(\u2009\d{3})*$/.test(s), s); assert.equal(Number(s.replace(/\u2009/g, '')), Math.floor(v + .5)); } });
  test('Int(NaN/±∞) daje „0”, a bardzo duże wartości są obcinane do ±9e18 (bez niezdefiniowanego rzutowania na int64)', () => {
    for (const v of [NaN, Infinity, -Infinity]) assert.equal(Int(v), '0', String(v));
    assert.equal(Int(1e30), `9${THIN}000${THIN}000${THIN}000${THIN}000${THIN}000${THIN}000`); assert.equal(Int(-1e30), `-9${THIN}000${THIN}000${THIN}000${THIN}000${THIN}000${THIN}000`); assert.equal(Int(Number.MAX_VALUE), Int(1e19));
    const body = src.slice(src.indexOf('FString Int('), src.indexOf('FString Clock(')); assert.ok(/isfinite/.test(body) && /FMath::Clamp\(std::floor/.test(body));
  });
  test('Safe(), Cl() i A() odrzucają NaN/∞: Cl daje dolną granicę, Safe wartość domyślną, kolor kryje 0..1', () => {
    for (const g of ['double Safe(double V, double Def = 0.) { return std::isfinite(V) ? V : Def; }', 'C.A = uint8(FMath::RoundToInt32(C.A * FMath::Clamp(Safe(K), 0., 1.)))', 'double Cl(double Lo, double V, double Hi) { return std::isfinite(V) ? FMath::Clamp(V, Lo, Hi) : Lo; }']) assert.ok(src.includes(g), g);
    const Safe = (v, d = 0) => (Number.isFinite(v) ? v : d), Cl = (lo, v, hi) => (Number.isFinite(v) ? Math.min(hi, Math.max(lo, v)) : lo);
    for (const v of [NaN, Infinity, -Infinity]) { assert.equal(Cl(14, v, 42), 14); assert.equal(Safe(v), 0); assert.equal(Safe(v, 7), 7); } assert.equal(Cl(14, 20, 42), 20); assert.equal(Cl(14, 1e9, 42), 42);
  });
  test('OnPaint i pióro: okno 0/NaN i skala DPI NaN nie psują rysowania (wczesne wyjście, Dpi ≥ .01)', () => {
    assert.ok(src.includes('if (!std::isfinite(W) || !std::isfinite(H) || W <= 0 || H <= 0) return Layer;'));
    assert.ok(src.includes('Dpi(FMath::Max(float(Safe(G.GetAccumulatedLayoutTransform().GetScale(), 1.)), .01f))'));
    assert.ok(src.includes('if (T.IsEmpty() || !std::isfinite(Alpha) || Alpha <= .003) return;'));
    assert.ok(src.includes('if (!std::isfinite(Dt) || Dt < 0.f) Dt = 0.f;'));
  });
  test('stan gry z NaN/∞ jest czyszczony przed rysowaniem (Score, Speed, Rpm, Throttle, Brake, Chain, Angle, Gap, Time, S, Record, zużycie)', () => {
    for (const f of ['Score', 'Speed', 'Rpm', 'Throttle', 'Brake', 'Chain', 'Angle', 'Gap', 'Time', 'Record', 'RecordTime', 'Flash', 'Dist']) assert.ok(src.includes(`D.${f} = Safe(D.${f}`), f);
    assert.ok(src.includes('D.S = Safe(D.S, StartS);')); assert.ok(src.includes('for (double& W : D.Wear) W = Safe(W);')); assert.ok(src.includes('if (!std::isfinite(D.Black)) D.Black = 0.f; if (!std::isfinite(D.Loaded)) D.Loaded = 0.f;'));
    assert.ok(src.includes('if (std::isfinite(E.Value)) { bDeltaGood = E.Value < 0;')); assert.ok(src.includes('FMath::Min(FMath::Abs(E.Value), 9999.99)'));
  });
  test('Clock(NaN/±∞) to kreski, a ogromny czas jest obcinany do 59999:59.999', () => {
    for (const v of [NaN, Infinity, -Infinity]) assert.equal(Clock(v), '--:--.---', String(v)); assert.equal(Clock(1e12), '59999:59.999'); assert.equal(Clock(3599999.999), '59999:59.999');
  });
  test('Clock: format MM:SS.mmm, zero i ujemne to kreski, minuty mogą przekroczyć 99', () => {
    for (const [v, w] of [[0, '--:--.---'], [-1, '--:--.---'], [0.001, '00:00.001'], [1, '00:01.000'], [59.9996, '00:59.999'], [60, '01:00.000'], [67.3425, '01:07.342'], [599.999, '09:59.999'], [3599.5, '59:59.500'], [6000, '100:00.000'], [12345.678, '205:45.678']]) assert.equal(Clock(v), w, String(v));
  });
  test('Clock: milisekundy zawsze 3 cyfry, sekundy 0–59, bez cofania się czasu (rosnące T daje niemalejące napisy)', () => { let prev = ''; for (let T = 0.001; T < 400; T += 0.0371) { const s = Clock(T); assert.match(s, /^\d{2,}:[0-5]\d\.\d{3}$/); assert.ok(s >= prev || s.length > prev.length, `${prev} → ${s}`); prev = s; } });
  test('Ease: punkty końcowe, monotoniczność i dokładność względem krzywej CSS cubic-bezier(.25,.1,.25,1)', () => {
    assert.equal(Ease(0), 0); assert.ok(Math.abs(Ease(1) - 1) < 1e-12); assert.equal(Ease(-5), 0); assert.ok(Math.abs(Ease(9) - 1) < 1e-12);
    // wzorzec: bisekcja po czasie t, x(t)=3(1-t)²t·.25+3(1-t)t²·.25+t³
    const ref = (x) => { let lo = 0, hi = 1; for (let i = 0; i < 80; i++) { const t = (lo + hi) / 2, u = 1 - t, xx = 3 * u * u * t * .25 + 3 * u * t * t * .25 + t ** 3; if (xx < x) lo = t; else hi = t; } const t = (lo + hi) / 2, u = 1 - t; return 3 * u * u * t * .1 + 3 * u * t * t + t ** 3; };
    let prev = -1, worst = 0; for (let i = 0; i <= 1000; i++) { const x = i / 1000, e = Ease(x); assert.ok(e >= prev - 1e-12, 'niemonotoniczne w ' + x); prev = e; worst = Math.max(worst, Math.abs(e - ref(x))); } assert.ok(worst < 1.5e-3, 'największy błąd ' + worst);
  });
  test('Ease(NaN) = 0 (jawna osłona), Ease(±∞) mieści się w [0,1]', () => { assert.equal(Ease(NaN), 0); assert.equal(Ease(-Infinity), 0); assert.ok(Math.abs(Ease(Infinity) - 1) < 1e-12); });
});

// ── Wrap(): łamanie opisu na ekranie ładowania ────────────────────────────────
// Port 1:1 w lib.mjs (wrapText, jednostki UTF-16 jak TCHAR); szerokość w tym teście: znak szeroki = 2, reszta = 1, spacja = 1 (liczone po jednostkach UTF-16).
const wide = (s) => { let w = 0; for (let i = 0; i < s.length; i++) { const c = s.charCodeAt(i); w += c >= 0x2E80 ? 2 : 1; } return w; };
const Wrap = (T, MaxW, Px) => wrapText(T, MaxW, Px, wide);
const nPoints = (l) => [...l].length;
describe('Wrap() ekranu ładowania', () => {
  test('port zgadza się ze źródłem (kluczowe linie, w tym obsługa par zastępczych UTF-16)', () => {
    for (const g of ['TArray<FString> Wrap(int32 F, double Px, const FString& T, double MaxW) const', 'if (T.IsEmpty() || !std::isfinite(MaxW) || MaxW <= Px) { Lines.Add(T); return Lines; }',
      'const auto IsHigh = [](TCHAR Ch) { return Ch >= 0xD800 && Ch <= 0xDBFF; };', 'const auto IsLow = [](TCHAR Ch) { return Ch >= 0xDC00 && Ch <= 0xDFFF; };',
      'const auto Step = [&](const FString& S, int32 I) { return I + (I + 1 < S.Len() && IsHigh(S[I]) && IsLow(S[I + 1]) ? 2 : 1); };',
      'const auto IsWideBreak = [&](TCHAR Ch) { return Ch >= 0x2E80 && !IsLow(Ch) && Ch != 0x3001 && Ch != 0x3002 && Ch != 0xFF0C && Ch != 0xFF0E; };',
      'else if (IsWideBreak(T[End])) { End = Step(T, End); while (End < T.Len() && (T[End] == 0x3001 || T[End] == 0x3002 || T[End] == 0xFF0C || T[End] == 0xFF0E)) End++; }',
      'else { while (End < T.Len() && T[End] != TEXT(\' \') && T[End] != TEXT(\'\\n\') && !IsWideBreak(T[End])) End = Step(T, End); }',
      'const FString Tok = T.Mid(Pos, FMath::Max(Step(T, Pos) - Pos, End - Pos));',
      'if (!Cur.IsEmpty() && !Tok.TrimStart().IsEmpty() && Wide(F, Px, (Cur + Tok).TrimEnd()) > MaxW) { Lines.Add(Cur.TrimEnd()); Cur.Reset(); continue; }',
      'if (Cur.IsEmpty() && Wide(F, Px, Tok) > MaxW)', 'int32 K = Step(Tok, 0);', 'if (K < Tok.Len())', 'while (K < Tok.Len()) { const int32 Next = Step(Tok, K); if (Wide(F, Px, Tok.Left(Next)) > MaxW) break; K = Next; }']) assert.ok(src.includes(g), g);
  });
  test('przypadki brzegowe: pusty tekst, jedno słowo, szerokość ≤ rozmiar (bez łamania), nowe linie, same spacje', () => {
    assert.deepEqual(Wrap('', 50, 10), ['']); assert.deepEqual(Wrap('abc', 50, 10), ['abc']); assert.deepEqual(Wrap('a b c d', 10, 10), ['a b c d']); assert.deepEqual(Wrap('ab\ncd', 100, 10), ['ab', 'cd']);
    assert.deepEqual(Wrap('ab\n\ncd', 100, 10), ['ab', '', 'cd']); assert.deepEqual(Wrap('ab\n', 100, 10), ['ab']); assert.deepEqual(Wrap('    ', 100, 10), ['']); assert.deepEqual(Wrap('  ab  ', 100, 10), ['ab']);
  });
  test('łamie po słowach i dzieli słowo dłuższe niż wiersz', () => {
    assert.deepEqual(Wrap('aaa bbb ccc', 7, 1), ['aaa bbb', 'ccc']); assert.deepEqual(Wrap('abcdefghij', 4, 1), ['abcd', 'efgh', 'ij']); assert.deepEqual(Wrap('x abcdefghij', 4, 1), ['x', 'abcd', 'efgh', 'ij']);
  });
  test('japoński/chiński: łamie między znakami, a znaki 、。，． zostają przy poprzednim znaku', () => {
    const l = Wrap('日本語のテキスト、続きです。終わり', 8, 1); assert.ok(l.length > 1); for (const x of l.slice(1)) assert.ok(!/^[、。，．]/.test(x), x);
  });
  test('właściwości (losowe teksty, 4000 prób): kończy się, nie gubi znaków, wiersze mieszczą się, brak pustych wierszy poza nowymi liniami', () => {
    let s = 12345; const rnd = (n) => { s = (s * 1103515245 + 12345) & 0x7fffffff; return s % n; }; const A = ['a', 'b', 'Zażółć', 'x', ' ', ' ', '  ', '\n', '日', '本', '語', '、', '。', '，', 'ー', 'ABCDEFGHIJKLMNOPQRSTUVWXYZ', '\u{20BB7}', '\u{1F600}', '\u{1F698}'];
    for (let n = 0; n < 4000; n++) {
      let t = ''; const len = rnd(60); for (let i = 0; i < len; i++) t += A[rnd(A.length)]; const maxW = 6 + rnd(30); const lines = Wrap(t, maxW, 1);
      assert.equal(lines.join('').replace(/\s/g, ''), t.replace(/\s/g, ''), JSON.stringify([t, maxW])); for (const l of lines) { assert.ok(wide(l) <= maxW || nPoints(l) === 1, JSON.stringify([l, maxW])); assert.ok(!/^[\uDC00-\uDFFF]/.test(l) && !/[\uD800-\uDBFF]$/.test(l) && !/[\uD800-\uDBFF][^\uDC00-\uDFFF]/.test(l), 'rozcięta para zastępcza: ' + JSON.stringify([t, maxW, l])); } assert.ok(lines.length >= 1);
      if (!t.includes('\n')) for (const l of lines) assert.ok(l === l.trim() && l.length > 0 || lines.length === 1, JSON.stringify([t, lines]));
    }
  });
  test('znaki spoza BMP (emotikony, kanji B) nie są rozcinane między parę zastępczą UTF-16', () => {
    for (const t of ['ab \u{20BB7}\u{20BB7}\u{20BB7}\u{20BB7}\u{20BB7}', '\u{1F600}\u{1F698}\u{1F600}\u{1F698}\u{1F600}', 'abcdefghij\u{1F600}klm\u{20BB7}\u{20BB7}nopqrstuvwxyz']) for (const maxW of [2, 3, 4, 5, 6, 9, 12]) {
      const lines = Wrap(t, maxW, 1); assert.equal(lines.join('').replace(/\s/g, ''), t.replace(/\s/g, ''));
      for (const l of lines) assert.ok(!/^[\uDC00-\uDFFF]/.test(l) && !/[\uD800-\uDBFF]$/.test(l), JSON.stringify([t, maxW, l]));
    }
  });
  test('para zastępcza bez drugiej połówki (uszkodzony napis) nie zawiesza łamania i niczego nie gubi', () => {
    for (const t of ['ab\uD83Dcd', '\uDE00x\uDE00', 'x\uD83D', '\uD83D\uD83D\uDE00', 'ab \uD83D']) for (const maxW of [2, 4, 8]) { const lines = Wrap(t, maxW, 1); assert.equal(lines.join('').replace(/\s/g, ''), t.replace(/\s/g, '')); }
  });
  test('rozstrzelenie liter (Spacing) idzie po punktach kodowych: para zastępcza zostaje w jednym kawałku', () => {
    assert.ok(src.includes("Len = J + 1 < T.Len() && T[J] >= 0xD800 && T[J] <= 0xDBFF && T[J + 1] >= 0xDC00 && T[J + 1] <= 0xDFFF ? 2 : 1; Text(F, Px, T.Mid(J, Len)"));
    const chunks = (T) => { const out = []; for (let J = 0, Len = 1; J < T.length; J += Len) { Len = J + 1 < T.length && T.charCodeAt(J) >= 0xD800 && T.charCodeAt(J) <= 0xDBFF && T.charCodeAt(J + 1) >= 0xDC00 && T.charCodeAt(J + 1) <= 0xDFFF ? 2 : 1; out.push(T.substr(J, Len)); } return out; };
    for (const t of ['ABC', 'A\u{1F600}B', '\u{20BB7}\u{20BB7}', 'x\uD83Dy']) assert.deepEqual(chunks(t).join(''), t);
    assert.deepEqual(chunks('A\u{1F600}B'), ['A', '\u{1F600}', 'B']); assert.equal(chunks('\u{20BB7}\u{20BB7}').length, 2);
  });
});

// ── cień napisów: 25 → 6 rysowań ──────────────────────────────────────────────
describe('cień napisów HUD: 6 zamiast 25 rysowań', () => {
  const git = (...a) => { try { return execFileSync('git', ['-C', P('.'), ...a], { encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] }).replace(/\r\n/g, '\n'); } catch { return null; } };
  // punkt odniesienia to ostatni commit ze starym cieniem (0.5.1); HEAD po commicie 0.5.2 ma już nowy
  const old = git('show', 'a2a84d2:Source/DriftApex/DriftHud.cpp');
  const oldCopies = () => { const m = /static const double R\[\] = \{([^}]+)\}, W\[\] = \{([^}]+)\}; for \(int32 J = 0; J < 4; J\+\+\) \{ const int32 N = J \? 8 : 1;/.exec(old); assert.ok(m, 'brak starego cienia w 0.5.1'); const R = m[1].split(',').map(Number), W = m[2].split(',').map(Number); return R.map((r, j) => ({ r, a: W[j], n: j ? 8 : 1 })); };
  const dirs = (g) => [...g.matchAll(/\{(-?[\d.]+), (-?[\d.]+)\}/g)].map((m) => [Number(m[1]), Number(m[2])]);
  const nu = () => { const a = /D1\[4\]\[2\] = (\{\{[^;]*?\}\}), D2\[2\]\[2\] = (\{\{[^;]*\}\})/.exec(src); assert.ok(a, 'brak D1[4][2]/D2[2][2] w Text()'); const d1 = dirs(a[1]), d2 = dirs(a[2]); return { d1, d2, n1: d1.length, n2: d2.length, n: d1.length + d2.length }; };
  test('liczby rysowań w źródle: stary cień 25, nowy 6 (4 + 2); komentarz w kodzie mówi prawdę', () => {
    assert.ok(src.includes('lżejszy cień (6 zamiast 25 rysowań, −76%)')); if (old) assert.equal(oldCopies().reduce((s, c) => s + c.n, 0), 25); const n = nu(); assert.deepEqual([n.n1, n.n2, n.n], [4, 2, 6]);
    // pętle rysujące: dokładnie po jednej na D2 i D1 w Text(), i żadnych dodatkowych rysowań cienia
    assert.ok(src.includes('for (const auto& O : D2) Raw(Q, Big, X + O[0] * R2, BaseY + Y2 + O[1] * R2, A(FColor::Black, .22 * Alpha), K, Scale, Pivot);')); assert.ok(src.includes('for (const auto& O : D1) Raw(Q, Big, X + O[0] * R1, BaseY + Y1 + O[1] * R1, A(FColor::Black, .42 * Alpha), K, Scale, Pivot);'));
    const body = src.slice(src.indexOf('if (bShadow)'), src.indexOf('Raw(Q, Big, X, BaseY, A(C, Alpha), K, Scale, Pivot)')); assert.equal((body.match(/\bRaw\(/g) || []).length, 2, 'w bloku cienia są tylko dwie pętle Raw');
  });
  test('redukcja liczby rysowań cienia wynosi co najmniej 75% (pierwotny cel)', (t) => {
    const o = old ? oldCopies().reduce((s, c) => s + c.n, 0) : 25, n = nu().n, red = 1 - n / o; t.diagnostic(`cień: ${o} → ${n} rysowań = redukcja ${(red * 100).toFixed(1)}%; do 75% trzeba najwyżej ${Math.floor(o * .25)} rysowań`);
    assert.ok(red >= .75, `${n}/${o} daje redukcję ${(red * 100).toFixed(1)}%, a cel to ≥75% (≤${Math.floor(o * .25)} rysowań cienia)`);
  });
  test('razem z rysowaniem samego napisu (cień + 1, a dla małego pisma + 2) łączna liczba rysowań spada o 73% i 70%: 26→7 i 27→8 (informacyjnie)', (t) => {
    const n = nu().n; for (const [o, k] of [[26, 1], [27, 2]]) t.diagnostic(`${o}→${n + k}: ${((1 - (n + k) / o) * 100).toFixed(1)}%`); assert.ok(1 - (n + 1) / 26 > .70 && 1 - (n + 2) / 27 > .65);
  });
  test('wygląd: szczytowa nieprzezroczystość cienia przy samej literze (wszystkie kopie się nakładają) nie jest mniejsza niż w starym', { skip: !old && 'brak commitu 0.5.1 do porównania ze starym cieniem' }, (t) => {
    const peakOld = old ? 1 - oldCopies().reduce((p, c) => p * (1 - c.a) ** c.n, 1) : NaN; const { n1, n2 } = nu(); const peakNew = 1 - (1 - .42) ** n1 * (1 - .22) ** n2;
    t.diagnostic(`szczyt starego cienia ${(peakOld * 100).toFixed(0)}%, nowego ${(peakNew * 100).toFixed(0)}%`); assert.ok(peakNew > peakOld);
  });
  test('promienie cienia rosną z rozmiarem pisma, ale najwyżej 1,8×; maks. odległość kopii od litery jest mniejsza niż w starym cieniu', () => {
    const S = (px) => cl(1, px / 32, 1.8); assert.equal(S(10), 1); assert.equal(S(32), 1); assert.equal(S(115.2), 1.8); assert.equal(S(500), 1.8);
    assert.ok(src.includes('const double S = Cl(1., Px / 32., 1.8), R1 = 1.3 * S, R2 = 3.2 * S, Y1 = .5 * S, Y2 = 1.2 * S;'));
    const { d2 } = nu(); const reachY = Math.max(...d2.map(([, y]) => 1.2 * 1.8 + y * 3.2 * 1.8)), reachX = Math.max(...d2.map(([x]) => Math.abs(x * 3.2 * 1.8))); assert.ok(Math.max(reachX, reachY) < 8.2 + 1, `dalekość ${reachX.toFixed(2)}×${reachY.toFixed(2)} px`);
  });
  test('kierunki cienia: 4 ostre po przekątnych (±.707) i 2 miękkie w dół po przekątnych; wszystkie jednostkowe, bez powtórzeń', () => {
    const { d1, d2 } = nu(); for (const [x, y] of [...d1, ...d2]) assert.ok(Math.abs(Math.hypot(x, y) - 1) < 2e-3, `${x},${y}`);
    assert.equal(new Set(d1.map((d) => d.join())).size, 4); assert.equal(new Set(d2.map((d) => d.join())).size, 2); for (const [x, y] of d1) assert.ok(Math.abs(Math.abs(x) - .707) < 1e-9 && Math.abs(Math.abs(y) - .707) < 1e-9);
    for (const [, y] of d2) assert.ok(y > 0, 'miękki cień leży pod napisem'); assert.ok(d2.some(([x]) => x < 0) && d2.some(([x]) => x > 0), 'miękki cień symetryczny');
  });
});
