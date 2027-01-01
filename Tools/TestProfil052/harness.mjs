// Uruchamia PRAWDZIWY zbudowany kod menu (Content/Web/menu.html, skrypt z paczki) w Node (vm) z atrapą DOM,
// a w miejsce silnika podstawia model UDriftMenu/ADriftCar (Leave, LeaveSaved, CancelLeave, timeout 2,5 s, Save, Restart, Ready/przeładowanie,
// CommitResult, Finish, ResetRun). Model odwzorowuje kolejność wywołań z DriftMenu.cpp i DriftCar.cpp;
// profil-kontrakt.test.mjs pilnuje, że źródło C++ się z nim zgadza.
// Ekrany menu głównego i wyniku (Web/screens.js) działają na prawdziwym kodzie ze źródła, na minimalnej atrapie DOM (FakeEl).
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';
import { ProfileStore } from './profile-model.mjs';

export const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
/** DRIFT_BUNDLE pozwala podstawić zmutowaną kopię paczki, żeby sprawdzić, że testy wykrywają błędy. */
export const BUNDLE = process.env.DRIFT_BUNDLE || path.join(ROOT, 'Content', 'Web', 'menu.html');

export const tick = () => new Promise((r) => setImmediate(r));
export const tmpDir = (name) => fs.mkdtempSync(path.join(os.tmpdir(), `drift-${name}-`));

/** Wirtualny zegar (ms): setTimeout/setInterval strony i tickery silnika działają tylko, gdy test przesuwa czas. */
export class Clock {
  constructor() { this.now = 0; this.n = 1; this.q = new Map(); }
  setTimeout = (fn, ms = 0, tag = 'page') => { const id = this.n++; this.q.set(id, { fn, at: this.now + ms, tag }); return id; };
  clearTimeout = (id) => { this.q.delete(id); };
  setInterval = (fn, ms = 0, tag = 'page') => { const id = this.n++; this.q.set(id, { fn, at: this.now + ms, every: ms, tag }); return id; };
  clearInterval = (id) => { this.q.delete(id); };
  get pending() { return [...this.q.values()].filter((t) => t.tag === 'page').length; }
  /** Zablokowany wątek gry: czas płynie, a żaden ticker ani licznik się nie wykonuje; potem zaległe odpalają raz. */
  stall(ms) { this.now += ms; for (const t of this.q.values()) if (t.at < this.now) t.at = this.now + (t.every ?? 0); }
  /** Nowa strona: znikają liczniki starej strony, tickery silnika zostają. */
  clearPage() { for (const [id, t] of this.q) if (t.tag === 'page') this.q.delete(id); }
  async advance(ms) {
    const end = this.now + ms;
    for (;;) {
      const due = [...this.q.entries()].filter(([, t]) => t.at <= end).sort((a, b) => a[1].at - b[1].at)[0];
      if (!due) break;
      const [id, t] = due; this.now = Math.max(this.now, t.at);
      if (t.every) t.at += Math.max(1, t.every); else this.q.delete(id);
      t.fn(); await tick();
    }
    this.now = end; await tick();
  }
}

/** Atrapa ekranów: zapisuje wywołania, nic nie rysuje. */
export function fakeUi() {
  const ui = { calls: [], stack: [], cur: null };
  return new Proxy(ui, { get: (t, k) => (k in t ? t[k] : (...a) => { t.calls.push([String(k), ...a]); }), set: (t, k, v) => { t[k] = v; return true; } });
}
export const toasts = (ui) => ui.calls.filter((c) => c[0] === 'toast').map((c) => c[1]);

// ── minimalna atrapa DOM dla Web/screens.js ──
export class FakeEl {
  constructor(tag = 'div', attrs = {}) { this.tag = tag; this.attrs = { ...attrs }; this.children = []; this.parent = null; this._text = ''; this.hidden = 'hidden' in attrs; this.sel = {}; }
  get className() { return this.attrs.class || ''; }
  get firstElementChild() { return this.children[0] ?? null; }
  get textContent() { return this._text + this.children.map((c) => c.textContent).join(''); }
  set textContent(v) { this._text = String(v); this.children = []; }
  append(...nodes) { for (const n of nodes) { n.parent = this; this.children.push(n); } }
  before(node) { const p = this.parent; if (!p) return; node.parent = p; p.children.splice(p.children.indexOf(this), 0, node); }
  matches(sel) { if (sel.startsWith('.')) return this.className.split(/\s+/).includes(sel.slice(1)); return this.tag === sel; }
  findAll(sel, out = []) { for (const c of this.children) { if (c.matches(sel)) out.push(c); c.findAll(sel, out); } return out; }
  querySelector(sel) { return this.sel[sel] ?? this.findAll(sel)[0] ?? null; }
  querySelectorAll(sel) { return this.sel[sel] ?? (/[ >:]/.test(sel) ? [] : this.findAll(sel)); }
}
function parseHtml(html) {
  const root = new FakeEl('root'); const stack = [root];
  for (const m of html.matchAll(/<(\/?)([a-zA-Z][\w-]*)([^>]*)>|([^<]+)/g)) {
    if (m[4] !== undefined) { stack.at(-1)._text += m[4]; continue; }
    if (m[1]) { stack.pop(); continue; }
    const attrs = {}; for (const a of m[3].matchAll(/([\w-]+)(?:="([^"]*)")?/g)) attrs[a[1]] = a[2] ?? '';
    const el = new FakeEl(m[2], attrs); stack.at(-1).append(el); stack.push(el);
  }
  return root;
}
const fakeDocument = { createElement: () => ({ set innerHTML(h) { this.content = parseHtml(h); }, content: null }) };

let screensCtx;
/** Prawdziwa klasa Screens z Web/screens.js (bez bazowej klasy UI z oryginalnej gry, którą zastępuje atrapa). */
export function loadScreensClass() {
  if (screensCtx) return screensCtx.Screens;
  const src = fs.readFileSync(path.join(ROOT, 'Web', 'screens.js'), 'utf8').replace(/^import .*$/gm, '').replace('export class Screens extends UI', 'class Screens extends UI');
  const ctx = vm.createContext({
    document: fakeDocument, console, MODES: {}, fmtInt: (n) => String(n), localize() {},
    T: (s, ...a) => a.reduce((t, v, i) => t.replace(`{${i}}`, v), String(s)),
    UI: class { r_main() {} r_result() {} setLang() {} act() {} },
  });
  vm.runInContext(`${src}\nthis.Screens = Screens;`, ctx, { filename: 'screens.js' });
  return (screensCtx = ctx).Screens;
}
/** Ekrany z prawdziwego screens.js: show('result') buduje ekran wyniku, mainScreen() menu główne; wywołania zapisane w calls. */
export function realUi(app) {
  const Screens = loadScreensClass(); const ui = new Screens();
  // jak w prawdziwym UI: wszystkie sekcje istnieją od początku (puste), a show()/draw() wypełnia wybraną
  const screens = Object.fromEntries(['main', 'tracks', 'career', 'garage', 'tuning', 'records', 'settings', 'controls', 'about', 'pause', 'result'].map((n) => [n, new FakeEl('section')]));
  Object.assign(ui, {
    app, calls: [], stack: [], cur: null, screens,
    toast(m) { this.calls.push(['toast', m]); }, loading(...a) { this.calls.push(['loading', ...a]); }, home() { this.calls.push(['home']); }, progress() {}, fps() {},
    show(name, ...r) {
      this.calls.push(['show', name, ...r]); this.cur = name;
      if (name === 'result' || name === 'main') this.build(name);
    },
    /** draw(): czyści sekcję i buduje ją prawdziwym r_main / r_result. */
    build(name) {
      const s = this.screens[name]; s.children = []; s._text = ''; s.sel = {};
      if (name === 'main') s.append(new FakeEl('div', { class: 'foot' }));
      if (name === 'result') { const res = new FakeEl('div', { class: 'res' }), last = new FakeEl('div', { class: 'row' }); res.append(new FakeEl('div', { class: 'row' }), last); s.append(new FakeEl('div', { class: 'g' }), res); s.sel['.res > .row:last-child'] = last; }
      this[`r_${name}`](s); return s;
    },
  });
  return ui;
}
/** Teksty widocznych ostrzeżeń na zbudowanym ekranie (element .profile-warning, tylko niezwinięty). */
export function visibleWarning(screen) {
  const n = screen.querySelector('.profile-warning');
  return n && !n.hidden ? { text: n._text, path: n.children[0]?.textContent ?? null, el: n } : null;
}

function loadBundle(win, clock) {
  const html = fs.readFileSync(BUNDLE, 'utf8');
  const code = html.slice(html.lastIndexOf('<script>') + 8, html.lastIndexOf('</script>'));
  const mem = new Map();
  Object.assign(win, {
    console: { log() {}, info() {}, warn() {}, debug() {}, error: (...a) => win.__errors.push(a.map(String).join(' ')) },
    structuredClone, innerWidth: 1920, innerHeight: 1080, devicePixelRatio: 1,
    localStorage: { getItem: (k) => (mem.has(k) ? mem.get(k) : null), setItem: (k, v) => mem.set(k, String(v)), removeItem: (k) => mem.delete(k), _mem: mem },
    document: { documentElement: { style: {} }, getElementById: () => null, addEventListener() {}, createElement: () => ({ style: {} }), querySelector: () => null },
    navigator: { language: 'pl', languages: ['pl'] }, addEventListener() {}, matchMedia: () => ({ matches: false, addEventListener() {} }),
    setTimeout: clock.setTimeout, clearTimeout: clock.clearTimeout, setInterval: clock.setInterval, clearInterval: clock.clearInterval,
  });
  win.window = win; win.self = win; win.globalThis = win; win.__errors = [];
  vm.runInContext(code, vm.createContext(win), { filename: 'menu-bundle.js' });
  clock.q.forEach((t, id) => { if (t.tag === 'page' && t.every === 50) clock.q.delete(id); }); // sonda ue() ze strony: Ready() wołamy sami
  return win.DA;
}

/** Wynik przejazdu w kształcie ResultJson() silnika. */
export const result = (o = {}) => ({ score: 9000, best: 3000, time: 61.5, finished: true, splits: [20, 40], crashes: 0, bumps: 0, returns: 0, place: 1, ...o });

const guid = () => Math.random().toString(16).slice(2).padEnd(32, '0').slice(0, 32);

/**
 * Model silnika po stronie C++: UDriftMenu (Ready, Leave, LeaveSaved, CancelLeave, CheckLeaveTimeout, Save, Restart, …) i fragment ADriftCar
 * (Finish → CommitResult, po 1,5 s Finish(), Again → ResetRun). Zapis idzie do ProfileStore (model Save/LoadProfile z DriftMenu.cpp).
 */
export class Engine {
  constructor({ clock, store, dialog = 'No', makeUi }) {
    Object.assign(this, { clock, store, dialog, makeUi });
    this.win = null; this.calls = []; this.dialogs = []; this.exited = false; this.travelled = 0; this.reloadResets = 0; this.dialogHook = null;
    this.bReady = false; this.bBooted = false; this.bRace = false; this.bScene = false; this.bPaused = false;
    this.bLeaving = false; this.bExitAfterSave = false; this.bLeaveDialog = false; this.leaveRequest = ''; this.leaveWaited = 0; this.leaveTickAt = 0; this.leaveTick = null; this.carPausedForLeave = null;
    this.car = { pauseEvents: 0, paused: false, told: false, done: false, doneT: 0, run: null, liveFree: null, finishes: 0, commits: 0 };
    this.pending = []; this.requests = [];
    const rec = (name, fn) => (...a) => { this.calls.push([name, ...a]); return fn?.(...a); };
    this.drift = {
      ready: rec('Ready'),
      save: rec('Save', (json) => Promise.resolve(this.store.save(json))),
      leave: rec('Leave', (exit) => this.leave(exit)),
      leavesaved: rec('LeaveSaved', (req, json) => Promise.resolve(this.leaveSaved(req, json))),
      cancelleave: rec('CancelLeave', (req) => Promise.resolve(this.cancelLeave(req))),
      restart: rec('Restart', () => this.restart()),
      resume: rec('Resume', () => { this.bPaused = false; this.car.paused = false; }),
      start: rec('Start', () => { this.bRace = true; this.bScene = false; }),
      garage: rec('Garage'), settings: rec('Settings'), strings: rec('Strings'), sound: rec('Sound'), screen: rec('Screen'), drag: rec('Drag'), fullscreen: rec('Fullscreen'),
    };
  }
  get DA() { return this.win.DA; }
  count(name) { return this.calls.filter((c) => c[0] === name).length; }
  get now() { return this.clock.now; }
  /** Js(): wykonuje się tylko, gdy strona jest gotowa (bReady); w czasie przeładowania wywołania przepadają. */
  js(fn) { if (this.bReady) fn(this.win.DA); }

  /** Wczytanie strony menu (PageLoading → nowy kontekst JS). */
  loadPage() {
    this.bReady = false; this.clock.clearPage();
    const win = {}; loadBundle(win, this.clock); win.ue = { drift: this.drift }; this.win = win; return win;
  }
  /** UDriftMenu::Ready(): po przeładowaniu zeruje wychodzenie i przejazd, wczytuje profil i wywołuje DA.boot() z ostrzeżeniem. */
  ready() {
    if (this.bBooted) {
      this.resetLeave(true);
      if (this.bRace) { this.bRace = this.bScene = this.bPaused = false; this.car.paused = true; this.reloadResets++; }
    }
    this.bReady = true; this.store.booted = this.bBooted;
    const prof = this.store.load();
    const warn = !this.store.warning ? '' : this.store.blocked ? 'Nie można odczytać profilu. Plik zachowano, zapis jest zablokowany.' : 'Nie udało się przenieść profilu. Oryginał zachowano.';
    try { this.DA.boot({ save: prof ? JSON.parse(prof) : null, langs: ['pl'], gpu: 'test', weak: 0, w: 1920, h: 1080, hz: 60, dlss: false, fg: false, fgMax: 1, profileWarning: warn, profilePath: this.store.warningPath }); } catch { /* Screens wymaga prawdziwego DOM */ }
    this.DA.ui = this.makeUi(this.DA); this.bBooted = true;
  }
  /** Przeładowanie strony: PageLoading, nowy kod menu, Ready. */
  reloadPage({ finish = true } = {}) { this.loadPage(); if (finish) this.ready(); }

  /** SceneReady(): scena (garaż albo trasa) wczytana. */
  sceneReady() { this.bScene = true; this.DA.loaded(); }

  // ── wychodzenie (DriftMenu.cpp: Leave / ResetLeave / CancelLeave / CheckLeaveTimeout / LeaveSaved / CompleteLeave) ──
  leave(exit) {
    if (!this.bBooted || this.bLeaveDialog || (!exit && !this.bRace)) return;
    if (this.bLeaving) { if (!exit || this.bExitAfterSave) return; this.resetLeave(true); }
    this.bLeaving = true; this.bExitAfterSave = exit;
    this.leaveRequest = guid(); this.requests.push(this.leaveRequest); this.leaveTickAt = this.now; this.leaveWaited = 0;
    this.leaveTick = this.clock.setInterval(() => this.checkLeaveTimeout(), 50, 'engine');
    let live = null;
    if (this.bRace && this.bScene) {
      if (!this.car.paused && !this.car.told) { this.carPausedForLeave = this.car; this.car.paused = true; this.car.pauseEvents++; }
      if (this.win.DA.race?.mode === 'free') live = this.car.liveFree;
    }
    if (this.bReady) { const p = this.win.DA.leave(this.leaveRequest, exit, live); this.pending.push(p); return p; } // Js("DA.leave(...)")
  }
  resetLeave(resume) {
    if (this.leaveTick !== null) this.clock.clearInterval(this.leaveTick);
    this.leaveTick = null; this.leaveRequest = ''; this.leaveTickAt = this.leaveWaited = 0; this.bLeaving = false; this.bExitAfterSave = false;
    if (resume && this.carPausedForLeave && !this.bPaused) this.carPausedForLeave.paused = false;
    this.carPausedForLeave = null;
  }
  cancelLeave(req) { if (this.bLeaving && !this.bLeaveDialog && req === this.leaveRequest) this.resetLeave(true); }
  /** Natywne pytanie: domyślnie "Nie" (MB_DEFBUTTON2); test wybiera odpowiedź przez engine.dialog. */
  confirmLeaveWithoutSave(msg) {
    this.bLeaveDialog = true;
    try { this.dialogs.push(msg); this.dialogHook?.(msg); const a = typeof this.dialog === 'function' ? this.dialog(msg) : this.dialog; return a === 'Yes'; } finally { this.bLeaveDialog = false; }
  }
  checkLeaveTimeout() {
    // czas aktywny: jedna długa klatka (CEF też wtedy stał) liczy się najwyżej jako 0,25 s
    this.leaveWaited += Math.min(this.now - this.leaveTickAt, 250); this.leaveTickAt = this.now;
    if (this.bLeaveDialog || this.leaveWaited < 2500) return;
    this.clock.clearInterval(this.leaveTick); this.leaveTick = null;
    const req = this.leaveRequest;
    if (this.bExitAfterSave && this.confirmLeaveWithoutSave('Menu nie odpowiada. Czy wyjść bez zapisywania?')) { if (req === this.leaveRequest) this.completeLeave(); }
    else if (req === this.leaveRequest) { this.resetLeave(true); this.js((DA) => DA.leaveCancelled(req)); }
  }
  leaveSaved(req, json) {
    if (!this.bLeaving || this.bLeaveDialog || req !== this.leaveRequest) return false;
    const proceed = this.store.save(json) || this.confirmLeaveWithoutSave('Nie udało się zapisać profilu. Czy wyjść bez zapisywania?');
    if (req !== this.leaveRequest) return false;
    if (proceed) this.completeLeave(); else this.resetLeave(true);
    return proceed;
  }
  completeLeave() {
    const exit = this.bExitAfterSave; this.resetLeave(false);
    if (exit) this.exited = true; else { this.bRace = false; this.bPaused = false; this.travelled++; }
  }
  /** WindowCloseRequested(): zamknięcie okna idzie przez zapis; silnik wychodzi dopiero po LeaveSaved (albo po decyzji w oknie pytania). */
  windowCloseRequested() { if (!this.bBooted) return true; this.leave(true); return false; }

  /** Powtórka zgłoszona w czasie wychodzenia czeka na jego koniec; prawdziwy C++ sprawdza TestPt060 (deferred_restart_*), a strona sama nie woła wtedy Restart. */
  restart() { if (this.bLeaving || !this.bRace || !this.bScene) return; this.bPaused = false; this.again(); }

  // ── ADriftCar ──
  /** Tick() w chwili przekroczenia mety: Finish() → CommitResult (raz, bo Run->done), a ekran wyniku po 1,5 s. */
  crossFinish(res) {
    if (this.car.done) return; // `if (Run->finished && !Run->done)`
    this.car.finishes++; this.car.done = true; this.car.doneT = 0; this.car.told = false; this.car.run = res;
    this.car.commits++; this.win.DA.commitResult(res);
  }
  /** Tick(dt): po 1,5 s od mety jedno M->Finish(). */
  carTick(dt) {
    const c = this.car;
    if (c.done && !c.told && (c.doneT += dt) > 1.5) { c.told = true; this.win.DA.finish(); }
  }
  /** ADriftCar::Again(): zeruje przejazd i woła M->ResetRun(). */
  again() { const c = this.car; c.done = false; c.told = false; c.doneT = 0; c.run = null; this.win.DA.resetRun(); }
}

/**
 * Gotowa sesja: katalog tymczasowy, model zapisu, prawdziwy kod menu i silnik.
 * Układ: <base>/user/DriftApex/Saved (profil), <base>/game/Saved, <base>/project/Saved (stare miejsca),
 * <base>/pakiety/DRIFT-APEX-0.5.2-beta/DriftApex (bieżąca paczka), obok niej starsze paczki.
 */
export function startSession({ files = {}, legacy = {}, dialog = 'No', trial = false, userDir = false, keep = false, storeOpts = {}, boot = true, base = tmpDir('profil'), ui = 'fake', version = '0.5.2', noUserDir = false } = {}) {
  const dir = path.join(base, 'user', 'DriftApex', 'Saved');
  const legacyDirs = [path.join(base, 'game', 'Saved'), path.join(base, 'project', 'Saved')];
  const parent = path.join(base, 'pakiety'), projectDir = path.join(parent, `DRIFT-APEX-${version}-beta`, 'DriftApex');
  const put = (d, name, text) => { fs.mkdirSync(d, { recursive: true }); fs.writeFileSync(path.join(d, name), text, 'utf8'); };
  const name = trial ? 'proba.json' : 'profil.json';
  if (files.profil !== undefined) put(dir, name, files.profil);
  if (legacy.saved !== undefined) put(legacyDirs[0], name, legacy.saved);
  if (legacy.project !== undefined) put(legacyDirs[1], name, legacy.project);
  const store = new ProfileStore({ dir, legacy: legacyDirs, releases: { parent, current: version, projectDir }, trial, keep, userDir, savedDir: legacyDirs[0], noUserDir, ...storeOpts });
  const clock = new Clock();
  const makeUi = (app) => (ui === 'real' ? realUi(app) : fakeUi());
  const engine = new Engine({ clock, store, dialog, makeUi });
  engine.loadPage();
  const s = {
    base, dir, legacyDirs, parent, projectDir, store, clock, engine, file: store.target,
    get win() { return engine.win; }, get DA() { return engine.win.DA; }, get ui() { return engine.win.DA.ui; },
    disk: () => (fs.existsSync(store.target) ? fs.readFileSync(store.target, 'utf8') : null),
    diskJson: () => JSON.parse(fs.readFileSync(store.target, 'utf8')),
    releaseFile: (v) => path.join(parent, `DRIFT-APEX-${v}-beta`, 'DriftApex', 'Saved', 'profil.json'),
    putRelease(v, text, mtime) { const f = this.releaseFile(v); put(path.dirname(f), 'profil.json', text); if (mtime) fs.utimesSync(f, mtime, mtime); return f; },
    cleanup: () => fs.rmSync(base, { recursive: true, force: true }),
  };
  if (boot) engine.ready();
  return s;
}

/** Rozpoczyna przejazd na prawdziwym kodzie strony (DA.start), a silnik ładuje scenę. */
export function beginRace(s, { mode = 'time', track = 'akiyama', event } = {}) {
  s.DA.start({ track, mode, event });
  s.engine.sceneReady();
  return s.DA.race;
}
