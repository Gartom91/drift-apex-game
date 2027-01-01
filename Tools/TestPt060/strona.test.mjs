// Przełącznik path tracingu po stronie strony menu: PRAWDZIWA paczka Content/Web/menu.html (ui.js z oryginału i Web/screens.js, menu.js) na atrapie DOM.
// Uruchomienie: node --test "Tools/TestPt060/*.test.mjs"; DRIFT_BUNDLE podstawia zmienioną kopię paczki.
import { test, describe } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { Engine, Clock, FakeEl, loadScreensClass, tick, BUNDLE } from '../TestProfil052/harness.mjs';

/** Element, który na wszystko odpowiada i niczego nie rysuje. */
function stub() {
  const e = { style: { setProperty() {} }, dataset: {}, children: [], classList: { add() {}, remove() {}, toggle() {}, contains: () => false }, innerHTML: '', textContent: '', hidden: false };
  Object.assign(e, { append() {}, before() {}, after() {}, remove() {}, focus() {}, addEventListener() {}, setAttribute() {}, querySelectorAll: () => [], querySelector: () => stub(), closest: () => null, getContext: () => new Proxy({}, { get: () => () => {}, set: () => true }) });
  Object.defineProperty(e, 'firstElementChild', { get: () => stub() }); e.content = { get firstElementChild() { return stub(); } };
  return e;
}
async function page(settings = {}, profile = {}, boot = {}) {
  const save = { tv: 2, credits: 777, owned: ['s13x'], car: 's13x', tunes: { s13x: {} }, records: { 'akiyama:time': { time: 61.5 } }, medals: {}, track: 'akiyama', mode: 'free', ...profile, settings: { lang: 'pl', quality: 'REALISTIC', up: 'native', rt: true, pt: false, cap: 'max', cam: 4, ...settings } };
  const store = { json: JSON.stringify(save), saves: 0, load() { return this.json; }, save(j) { this.json = j; this.saves++; return true; } };
  const e = new Engine({ clock: new Clock(), store, makeUi: (DA) => DA.ui });
  e.loadPage(); const D = e.win.document; D.getElementById = stub; D.createElement = stub; D.querySelector = stub; D.body = stub(); const start = e.DA.boot.bind(e.DA); e.DA.boot = (b) => start({ ...b, ...boot }); e.ready(); await tick();
  const A = e.DA, ui = A.ui; assert.equal(typeof ui?.act, 'function', 'strona nie zbudowała ekranów: ' + e.win.__errors.join('; '));
  const said = []; ui.toast = (m) => said.push(m); ui.draw = () => {}; ui.cur = 'settings'; ui.show = (n) => { ui.cur = n; A.onScreen(n); };
  const sent = () => JSON.parse(e.calls.filter((c) => c[0] === 'Settings').at(-1)[1]);
  return { e, A, ui, store, said, sent, get s() { return A.save.settings; }, saved: async () => { await A.persistNow(); return JSON.parse(store.json); } };
}
/** To, co strona pokazuje, silnik dostał, a plik zapisał. */
async function agree(p, want) {
  const f = (await p.saved()).settings, g = p.sent();
  for (const [k, v] of Object.entries(want)) { assert.equal(p.s[k], v, `strona ${k}`); assert.equal(f[k], v, `zapis ${k}`); assert.equal(g[k], v, `silnik ${k}`); }
}

describe('path tracing i DLSS w ustawieniach', () => {
  test('DLAA: włączenie PT daje Jakość, wyłączenie przywraca DLAA', async () => {
    const p = await page(); p.ui.act('tog', 'pt'); await agree(p, { pt: true, up: 'quality', upWas: 'native' }); p.ui.act('tog', 'pt'); await agree(p, { pt: false, up: 'native', upWas: undefined });
  });
  for (const up of ['quality', 'balanced', 'perf', 'ultra']) test(`${up}: PT nie zmienia trybu DLSS`, async () => {
    const p = await page({ up }); p.ui.act('tog', 'pt'); await agree(p, { pt: true, up, upWas: undefined }); p.ui.act('tog', 'pt'); await agree(p, { pt: false, up });
  });
  test('własny wybór w trakcie PT zostaje po wyłączeniu, także gdy to Jakość', async () => {
    const p = await page(); p.ui.act('tog', 'pt'); p.ui.act('up', 'balanced'); p.ui.act('up', 'quality'); p.ui.act('tog', 'pt'); await agree(p, { pt: false, up: 'quality', upWas: undefined });
  });
  test('zmiana na HIGH wyłącza PT i przywraca DLAA, powrót na REALISTIC włącza oba', async () => {
    const p = await page(); p.ui.act('tog', 'pt'); p.ui.act('quality', 'HIGH'); await agree(p, { quality: 'HIGH', up: 'native', upWas: undefined }); p.ui.act('quality', 'REALISTIC'); await agree(p, { pt: true, up: 'quality', upWas: 'native' });
  });
  test('wyłączony ray tracing działa tak samo', async () => {
    const p = await page(); p.ui.act('tog', 'pt'); p.ui.act('tog', 'rt'); await agree(p, { rt: false, up: 'native', upWas: undefined }); p.ui.act('tog', 'rt'); await agree(p, { rt: true, pt: true, up: 'quality', upWas: 'native' });
  });
});
describe('wiersz Path Tracing na ekranie ustawień (prawdziwe r_settings)', () => {
  const row = (rt) => {
    const Screens = loadScreensClass(), base = Object.getPrototypeOf(Screens.prototype); base.r_settings ??= () => {}; const ui = new Screens(), cls = new Set(['on']);
    ui.app = { save: { settings: { rt, pt: true, quality: 'REALISTIC', up: 'quality' } }, view: null, fgWant: () => 0 };
    const label = new FakeEl('label'), old = new FakeEl('p'); old.textContent = 'Zmiana działa od następnego wczytania trasy.'; old.remove = () => { label.children = label.children.filter((c) => c !== old); }; label.append(old); const b = new FakeEl('button'), box = new FakeEl('div', { class: 'set' }), s = new FakeEl('section'); b.textContent = 'WŁĄCZONE'; b.disabled = false; b.classList = { remove: (c) => cls.delete(c), contains: (c) => cls.has(c) }; b.parentElement = { previousElementSibling: label };
    Object.assign(box.sel, { '[data-a=tog][data-v=pt]': b, '[data-a=quality]': [], '[data-s=mblur]': [], '[data-a=fgx]': [] }); s.append(box); ui.r_settings(s); return { b, on: cls.has('on'), text: label.textContent, notes: label.children.length };
  };
  test('ray tracing wyłączony: wyłączony, nieaktywny, z powodem', () => { const r = row(false); assert.equal(r.b.disabled, true); assert.equal(r.on, false); assert.equal(r.b.textContent, 'WYŁĄCZONE'); assert.match(r.text, /wymaga włączonego ray tracingu/); });
  test('ray tracing włączony: pokazuje wybór gracza', () => { const r = row(true); assert.equal(r.b.disabled, false); assert.equal(r.on, true); assert.equal(r.b.textContent, 'WŁĄCZONE'); assert.match(r.text, /DLAA/); });
  for (const rt of [true, false]) test(`ray tracing ${rt}: stara uwaga o następnym wczytaniu trasy znika`, () => { const r = row(rt); assert.equal(r.notes, 1); assert.doesNotMatch(r.text, /wczytania trasy/); });
});
describe('wczytanie zapisu', () => {
  test('0.5.2: PT bez ray tracingu, wraca DLAA, a postęp zostaje', async () => {
    const p = await page({ rt: false, pt: true, up: 'quality', upWas: 'native' }); await agree(p, { rt: false, up: 'native', upWas: undefined }); const f = await p.saved(); assert.equal(f.credits, 777); assert.deepEqual(f.records, { 'akiyama:time': { time: 61.5 } });
  });
  test('działający PT z automatyczną Jakością przechodzi bez zmian', async () => { const p = await page({ pt: true, up: 'quality', upWas: 'native' }); await agree(p, { pt: true, up: 'quality', upWas: 'native' }); });
  test('po usunięciu postępów pierwsze kliknięcie wyłącza ray tracing', async () => { const p = await page(); p.A.wipe(); assert.equal(p.s.rt, true); p.ui.act('tog', 'rt'); await agree(p, { rt: false }); });
  test('po usunięciu postępów ustawienia są takie jak w nowej grze', async () => {
    const p = await page({ cam: 2, cap: '60', mblur: 0.9, dof: false }), n = await page({}, {}, { save: null }); p.A.wipe();
    for (const k of ['quality', 'cap', 'up', 'cam', 'mblur', 'rt', 'pt', 'dof', 'lens']) assert.equal(p.s[k], n.s[k], k); assert.equal(n.s.cam, 4); assert.equal(n.s.up, 'quality'); assert.equal(n.s.cap, 'max'); await agree(p, { cam: 4, up: 'quality', mblur: 0.35 });
  });
});
describe('zbudowana strona i silnik', () => {
  const html = fs.readFileSync(BUNDLE, 'utf8'), web = (f) => fs.readFileSync(new URL(`../../${f}`, import.meta.url), 'utf8');
  test('komunikat jest nad ekranami, pod ekranem wczytywania i nie łapie myszy', () => {
    const z = (sel) => [...html.matchAll(/([^{}]+)\{([^{}]*)\}/g)].filter((m) => m[1].split(',').some((s) => s.trim() === sel)).map((m) => /(?:^|;)z-index:(\d+)/.exec(m[2])?.[1]).filter(Boolean).map(Number).at(-1);
    const t = z('#toast'); assert.ok(t > (z('.screen') ?? 0), `#toast ${t}, .screen ${z('.screen')}`); assert.ok(t < z('#load'), `#toast ${t}, #load ${z('#load')}`); assert.match(html, /#toast\{[^}]*pointer-events:none/);
  });
  test('nieaktywny przycisk nie zabiera zaznaczenia myszy', () => assert.match(html, /\.seg button\[disabled\]\{[^}]*pointer-events:none/));
  test('rozdzielczość trybu Zrównoważonego na stronie jest taka jak w silniku', () => {
    const K = /t\.up === 'balanced' \? \[([.\d]+), ([.\d]+)\]/.exec(web('Web/screens.js')), q = web('Source/DriftApex/DriftQuality.cpp'), P = /PathTracingBalancedScale = ([.\d]+)f/.exec(q)[1], B = /PathTracingBalancedScale : ([.\d]+)f/.exec(q)[1];
    assert.deepEqual([+K[1] * 100, +K[2] * 100].map(Math.round), [+B, +P]);
  });
});
describe('silnik przerwał przełączanie', () => {
  test('strona wczytana po przerwaniu: stary zapis nie włącza PT, zapis raz, komunikat raz', async () => {
    const p = await page({ pt: true, up: 'quality', upWas: 'native' }, {}, { ptFallbackUp: 'native' }); const f = JSON.parse(p.store.json); assert.equal(p.store.saves, 1); assert.equal(f.settings.pt, false); assert.equal(f.settings.up, 'native'); assert.equal(f.settings.upWas, undefined); assert.equal(f.credits, 777);
    p.A.onScreen('main'); p.A.onScreen('settings'); assert.equal(p.said.length, 1); await agree(p, { pt: false, up: 'native' });
  });
  test('nieudany zapis: komunikat o path tracingu jest ostatni', async () => {
    const p = await page(); p.ui.act('tog', 'pt'); p.store.save = () => false; p.A.pathTracingFallback('native', false); for (let i = 0; i < 5; i++) await tick(); assert.equal(p.said.length, 2); assert.match(p.said.at(-1), /Path Tracing/);
  });
  test('przerwanie w czasie wychodzenia z jazdy swobodnej: nagroda zostaje, PT jest wyłączony', async () => {
    const p = await page({ pt: true, up: 'quality', upWas: 'native' }), A = p.A; A.race = { mode: 'free', track: 'akiyama', level: 1 }; A.reward = (R, live, S) => { S.credits += 100; return {}; }; A.ui.home = () => {}; A.ui.loading = () => {};
    let done; p.e.win.ue.drift.leavesaved = (req, json) => { p.store.json = json; return new Promise((r) => { done = () => r(true); }); }; const gone = A.leave('abc', false, { score: 50 }); await tick(); A.pathTracingFallback('native', false); await tick(); done(); await gone; await tick();
    assert.equal(A.save.credits, 877); assert.equal(A.save.settings.pt, false); assert.equal(A.save.settings.up, 'native'); assert.equal(A.save.settings.upWas, undefined);
  });
  for (const cur of ['settings', 'pause', null]) test(`ekran ${cur}: ustawienia, zapis i jeden komunikat`, async () => {
    const p = await page(); p.ui.act('tog', 'pt'); p.ui.cur = cur; p.A.pathTracingFallback('native', false); await tick(); const f = JSON.parse(p.store.json);
    assert.equal(f.settings.pt, false); assert.equal(f.settings.up, 'native'); assert.equal(f.settings.upWas, undefined); assert.equal(f.credits, 777); assert.deepEqual(f.owned, ['s13x']);
    assert.equal(p.said.length, cur ? 1 : 0); p.A.onScreen('settings'); p.A.onScreen('pause'); assert.equal(p.said.length, 1); assert.match(p.said[0], /Path Tracing/);
  });
});
