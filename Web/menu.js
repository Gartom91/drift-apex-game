// Menu gry w silniku: ekrany, sklep, części, kariera i 13 języków to kod oryginału (src/ui/ui.js, storage.js, career.js, upgrades.js, i18n).
// Tutaj jest tylko zaplecze, z którym te ekrany rozmawiają: zamiast three.js odpowiada silnik przez window.ue.drift.
import '@fontsource/saira-condensed/latin-600.css'; import '@fontsource/saira-condensed/latin-ext-600.css'; import '@fontsource/saira-condensed/latin-700.css'; import '@fontsource/saira-condensed/latin-ext-700.css'; import '@fontsource/saira-condensed/latin-800.css'; import '@fontsource/saira-condensed/latin-ext-800.css';
import '@fontsource/barlow-condensed/latin-500.css'; import '@fontsource/barlow-condensed/latin-ext-500.css'; import '@fontsource/barlow-condensed/latin-600.css'; import '@fontsource/barlow-condensed/latin-ext-600.css';
import '@game/ui/style.css'; import './menu.css'; import './strings.js';
import { load, save, wipe } from '@game/core/storage.js';
import { T, dec, detect, setLang } from '@game/i18n/index.js';
import { EVENTS, medalFor } from '@game/game/career.js';
import { racePay, placeOf } from '@game/game/rivals.js';
import { LEVELS } from '@game/physics/levels.js';
import { ASSISTS } from '@game/physics/car.js';
import { TRACKS, TRACK_IDS } from '@game/track/tracks.js';
import { CARS } from '@game/cars/specs.js';
import { effective } from '@game/cars/upgrades.js';
import { fmtInt, fmtTime } from '@game/core/util.js';
import { Screens } from './screens.js';
import { hudStrings } from './strings.js';

const ue = () => window.ue?.drift, call = (f, ...a) => { try { return ue()?.[f.toLowerCase()]?.(...a); } catch (e) { console.error(f, e); } };
const CAMS = ['IZOMETRYCZNA', 'BLISKA', 'DALEKA', 'OBROTOWA', 'ZA AUTEM', 'Z MASKI', 'Z KABINY'];
/** Auto w garażu: ekrany wołają te same metody co na modelu z oryginału, a silnik dostaje gotowy opis. */
class Garage {
  constructor(app) {
    const G = this; this.app = app; this.f = 'menu'; this.S = {};
    this.model = { get id() { return G.S.car; }, get S() { return { wing: G.S.wing || CARS[G.S.car]?.wing || 'lip' }; }, get rimStyle() { return G.S.rim ?? CARS[G.S.car]?.rim; }, setColor(c) { G.set({ color: c }); }, setRim(i, k) { G.set({ rim: i, rimColor: k ?? G.S.rimColor }); }, setHeight(h) { G.set({ height: h }); } };
  }
  get focus() { return this.f; } set focus(v) { if (v !== this.f) { this.f = v; this.send(); } }
  setCar(id, t = {}) { const c = CARS[id]; this.S = { car: id, color: t.color || c.color, rim: t.rim ?? c.rim ?? 0, rimColor: t.rimColor ?? 0, height: t.height ?? 0, wing: t.wing || '' }; this.send(); }
  set(o) { Object.assign(this.S, o); this.send(); }
  send() { if (this.S.car) call('Garage', JSON.stringify({ ...this.S, focus: this.f })); }
}
class App {
  constructor() { this.race = null; this.paused = false; this.busy = false; this.saveAttempt = 0; this.garage = new Garage(this); this.audio = { ui: (n) => call('Sound', n) }; this.pipe = { ext: {}, opts: {}, mb: 0, setSharp: () => this.applySettings() }; this.q = { blur: true, name: '' }; this.input = { touch: {} }; this.view = null; this.autoQ = 'ULTRA'; }
  /** Pierwsze wywołanie z silnika: zapis gry, język systemu, ekran i karta. */
  boot(b) {
    if (b.save) localStorage.setItem('drift-apex-v1', JSON.stringify(b.save)); else localStorage.removeItem('drift-apex-v1'); // prawdziwy zapis trzyma silnik, pamięć przeglądarki to tylko kopia robocza
    this.save = load(); const s = this.save.settings; if (!b.save) this.fresh(s); s.touch = 'off'; this.fill(s); // ray tracing: osobny klucz, bo „pt” w oryginale znaczy śledzenie ścieżek i jest domyślnie wyłączone
    // zapis z 0.5.2: path tracing działał tam mimo wyłączonego ray tracingu; teraz nie działa, więc wraca też wybrany wcześniej DLAA
    if (s.upWas && !(s.rt && s.quality === 'REALISTIC' && s.pt)) { if (s.up === 'quality') s.up = s.upWas; delete s.upWas; }
    if (b.ptFallbackUp != null) {
      this.restoreRenderSettings(s, b.ptFallbackUp);
      this.ptFallbackNotice = true;
    }
    this.gpu = b.gpu; this.weak = !!b.weak; this.view = b.dlss ? { W: b.w, H: b.h, hz: b.hz, fg: !!b.fg, fgOn: !!b.fgOn, fgMax: b.fgMax || 1, scale: 1 } : null; this.scr = b;
    window.desktop = { view: this.view, langs: b.langs, quit: () => call('Leave', true), fullscreen: () => call('Fullscreen'), api: () => '' };
    this.ui = new Screens(document.getElementById('ui'), this); this.ui.setLang((s.lang ??= detect(b.langs))); this.sendStrings(); this.garage.setCar(this.save.car, this.save.tunes[this.save.car]); this.applySettings(); this.ui.loading(true, 'DRIFT // APEX', 'Ręczny. Kontra. Gaz.');
    if (b.ptFallbackUp != null) void this.persistNow();
  }
  /** Ustawienia, których nie zna oryginał. */
  /** Ustawienia nowego profilu, także po usunięciu postępów. */ fresh(s) { s.quality = 'auto'; s.cap = 'max'; s.up = 'quality'; s.cam = 4; s.mblur = 0.35; }
  fill(s) { s.rt ??= true; s.dof ??= true; s.lens ??= true; }
  get W() { return this.scr?.w || innerWidth; } get H() { return this.scr?.h || innerHeight; }
  resize(w, h, hz) { Object.assign(this.scr, { w, h, hz }); if (this.view) Object.assign(this.view, { W: w, H: h, hz }); if (this.ui.cur === 'settings') this.ui.draw('settings'); }
  hz() { return this.scr?.hz || 60; }
  capFps() { const c = this.save.settings.cap; if (c === 'max') return 0; const k = +/^d(\d)$/.exec(c)?.[1]; return k && this.hz() / k >= 50 ? this.hz() / k : 60; }
  caps() { const h = this.hz(); return [['60', '60'], ...[3, 2].filter((k) => h / k >= 50 && Math.abs(h / k - 60) > 1.5).map((k) => [`d${k}`, String(Math.floor(h / k))]), ['max', 'BEZ LIMITU']]; }
  fgWant() { const s = this.save.settings; return s.fg && !this.capFps() ? s.fgx || (this.scr?.fgMax > 1 ? 4 : 1) : 0; }
  persist() { clearTimeout(this.pt); this.pt = setTimeout(() => this.persistNow(), 120); }
  async persistNow() {
    clearTimeout(this.pt);
    save(this.save);
    const json = JSON.stringify(this.save);
    if (!ue()) return;
    const attempt = ++this.saveAttempt, result = this.result;
    let saved = false;
    try { saved = await call('Save', json) === true; } catch (e) { console.error('Save', e); }
    if (attempt !== this.saveAttempt) return;
    if (result && this.result === result) {
      result.saveFailed = !saved;
      this.ui.updateResultSaveWarning();
    } else if (!saved && JSON.stringify(this.save) === json) this.profileError('Nie udało się zapisać profilu.');
  }
  profileError(message) { this.ui.toast(T(message)); }
  applySettings() { const s = this.save.settings; call('Settings', JSON.stringify({ ...s, cap: this.capFps(), fg: this.fgWant(), quality: s.quality === 'auto' ? this.autoQ : s.quality })); }
  applyQuality() { this.applySettings(); } setupPipe() { this.applySettings(); }
  sendStrings() { call('Strings', JSON.stringify(hudStrings())); }
  wipe() { const { lang } = this.save.settings; wipe(); this.save = load(); this.fresh(this.save.settings); this.fill(this.save.settings); this.save.settings.lang = lang; this.save.settings.touch = 'off'; this.persist(); this.garage.setCar(this.save.car, this.save.tunes[this.save.car]); this.applySettings(); }
  record(t, m) { return this.save.records[`${t}:${m}`]; }
  setLevel(i) { this.save.settings.level = i; if (this.race) this.race.level = i; this.setAssist(LEVELS[i].assist); }
  setAssist(i) { this.save.settings.assist = i; this.persist(); this.applySettings(); }
  onScreen(n) { if (!['garage', 'tuning'].includes(n)) this.garage.focus = 'menu'; if (n === 'main' && !this.race && this.garage.S.car !== this.save.car) this.garage.setCar(this.save.car, this.save.tunes[this.save.car]); call('Screen', n || '', !!n && !['main', 'garage', 'tuning'].includes(n)); if (n) this.showPathTracingFallback(); }
  // ── przebieg gry ──
  async start({ track, mode, event }) {
    if (this.busy || this.leaving) return; const S = this.save, level = S.settings.level, rivals = event?.n ?? S.rivals ?? 3, diff = event?.diff ?? level, id = mode === 'endless' ? 'endless' : track, D = TRACKS[id]; if (!event && id !== 'endless') { S.track = track; S.mode = mode; this.persist(); }
    if (this.scr.tracks && !this.scr.tracks.includes(id)) { this.ui.toast('TA TRASA JEST JESZCZE W BUDOWIE'); return; }
    // bez końca: przy każdym starcie losowy typ mapy, inny niż poprzednio; samą drogę losuje silnik. DA.road wymusza typ w próbach
    let run = id, title = event ? event.name : D.name, tip = event ? event.tip : D.blurb;
    if (id === 'endless') { const file = (k) => (k === 'akiyama' ? 'endless' : `endless_${k}`), all = TRACK_IDS.filter((k) => !this.scr.tracks || this.scr.tracks.includes(file(k))), pool = all.length > 1 ? all.filter((k) => k !== S.road) : all, k = this.road || pool[(Math.random() * pool.length) | 0]; S.road = k; this.persist(); run = file(k); title = `${T(title)}: ${T(TRACKS[k].name)}`; if (!event) tip = TRACKS[k].blurb; }
    this.busy = true; this.ui.show(null, false); this.ui.stack = []; this.ui.loading(true, title, tip); const t = S.tunes[S.car], rec = S.records[`${id}:${mode}`];
    this.race = { trackId: id, mode, carId: S.car, level, diff, event: event || null, nRiv: mode === 'race' ? rivals : 0, def: D, phase: 'load' };
    call('Start', JSON.stringify({ track: run, mode, car: S.car, tune: effective(t), look: { color: t.color || CARS[S.car].color, rim: t.rim ?? CARS[S.car].rim ?? 0, rimColor: t.rimColor ?? 0, height: t.height ?? 0, wing: t.wing || '' }, level, assist: S.settings.assist, damage: S.settings.damage ?? 2, rivals: this.race.nRiv, diff, seed: event ? event.id.charCodeAt(1) : (Math.random() * 8) | 0, event: event ? event.id : '', record: rec || null }));
  }
  restart() {
    if (!this.race || this.busy || this.leaving) return;
    this.ui.show(null, false);
    this.ui.stack = [];
    call('Restart');
  }
  resetRun() {
    if (this.race) {
      this.race.phase = 'run';
      this.race.result = null;
    }
    this.result = null;
    this.paused = false;
  }
  pause() { if (!this.race || this.paused || this.race.phase !== 'run' || this.busy) return; this.paused = true; this.ui.show('pause', false); }
  resume() { if (!this.race || this.leaving) return; this.paused = false; this.ui.show(null, false); this.ui.stack = []; call('Resume'); }
  quit(to) {
    if (!this.race || this.busy || this.leaving) return;
    this.quitTo = to;
    call('Leave', false);
  }
  leaveCancelled(request) {
    if (this.leaving === request) this.leaving = null;
  }
  async leave(request, exit, live) {
    this.leaving = request;
    try {
      clearTimeout(this.pt);
      const R = this.race, fallbackVersion = this.ptFallbackVersion;
      const draft = R?.mode === 'free' && !R.result && live?.score > 0 ? structuredClone(this.save) : this.save;
      if (draft !== this.save) this.reward(R, live, draft);
      const proceed = await call('LeaveSaved', request, JSON.stringify(draft));
      if (this.leaving !== request) return;
      if (typeof proceed !== 'boolean') throw new Error('Brak odpowiedzi LeaveSaved');
      if (!proceed || exit) return;
      if (draft !== this.save && fallbackVersion !== this.ptFallbackVersion) {
        this.restoreRenderSettings(draft.settings, this.save.settings.up);
      }
      this.save = draft;
      save(draft);
      this.resetRun();
      this.race = null;
      this.busy = true;
      this.after = this.quitTo;
      this.garage.setCar(this.save.car, this.save.tunes[this.save.car]);
    } catch (e) {
      if (this.leaving === request) {
        Promise.resolve(call('CancelLeave', request)).catch((error) => console.error('CancelLeave', error));
        this.profileError('Nie udało się zapisać profilu.');
      }
      console.error('LeaveSaved', e);
    } finally {
      this.leaveCancelled(request);
    }
  }
  // ── z silnika ──
  progress(p, t) { this.ui.progress(p, t); }
  loaded() { this.busy = false; if (this.race) this.race.phase = 'run'; else { this.ui.home(); if (this.after) this.ui.show(this.after); this.after = null; } this.ui.loading(false); }
  failed() { this.race = null; this.busy = false; this.ui.loading(false); this.ui.home(); this.ui.toast('NIE UDAŁO SIĘ WCZYTAĆ TRASY'); }
  commitResult(r) {
    const R = this.race;
    if (!R || R.result) return;
    R.result = r;
    this.result = { race: R, rewards: this.reward(R, r) };
    void this.persistNow();
  }
  finish() {
    const R = this.race;
    if (!R?.result || R.phase === 'done') return;
    R.phase = 'done';
    this.audio.ui('bank');
    this.ui.show('result', false);
  }
  /** Nagroda, rekord i medal: przepisane z src/main.js, tylko wynik przychodzi z silnika. Czysty przejazd dostaje premię. */
  reward(R, r, S = this.save) {
    const k = `${R.trackId}:${R.mode}`, o = S.records[k], w = { rec: false, cr: 0, medal: 0 }; const better = R.mode === 'time' || R.mode === 'race' ? r.finished && (!(o?.time > 0) || r.time < o.time) : r.score > (o?.score || 0); if (better) { S.records[k] = { score: Math.round(r.score), best: Math.max(r.best, o?.best || 0), time: r.time, car: R.carId, level: R.level, splits: r.splits }; w.rec = true; } else if (o && r.best > (o.best || 0)) o.best = r.best;
    w.cr = Math.round((Math.min(9000, r.score / 45) + (r.finished ? 250 : 0)) * LEVELS[R.level].pay); if (R.mode === 'race' && r.finished) w.cr += w.race = racePay(r.place, R.nRiv, R.diff, R.event ? R.level : -1);
    // premia za jazdę bez wypadków: 25 % za przejazd bez uderzeń, 10 % za same lekkie otarcia
    if (r.finished && r.crashes !== undefined && R.mode !== 'free') { const c = r.returns ? 0 : r.bumps === 0 ? 0.25 : r.crashes === 0 ? 0.1 : 0; if (c) { w.clean = Math.max(100, Math.round((w.cr * c) / 10) * 10); w.cr += w.clean; w.cleanFull = c === 0.25; } }
    if (R.event) { const e = R.event, m = medalFor(e, r), old = S.medals[e.id] || 0; w.medal = m; if (m > old) { w.cr += Math.round((e.cr * (m - old)) / 3) + (old ? 0 : e.cr * 0.5); S.medals[e.id] = m; } if (m < 3) { const t = e.m[m]; w.next = e.goal === 'race' ? T('Do następnego: {0}', T('{0}. miejsce', t)) : T('Do następnego: {0}', e.goal === 'time' ? fmtTime(t).slice(0, 5) : fmtInt(t)); } } S.credits += Math.round(w.cr); return w;
  }
  /** Zmiany w trakcie jazdy: kamera, asysta i skrzynia zapamiętują się tak jak w oryginale. */
  restoreRenderSettings(settings, up) {
    settings.pt = false;
    settings.up = up;
    delete settings.upWas;
  }
  showPathTracingFallback() {
    if (!this.ptFallbackNotice) return;
    this.ptFallbackNotice = false;
    this.ui.toast(T('Wyłączono Path Tracing i przywrócono tryb RT/Lumen.'));
  }
  pathTracingFallback(up, restorePause) {
    this.ptFallbackVersion = (this.ptFallbackVersion ?? 0) + 1;
    this.restoreRenderSettings(this.save.settings, up);
    const saved = this.persistNow();
    if (this.ui.cur === 'settings') this.ui.show('settings', false);
    if (restorePause && !this.ui.cur) {
      this.paused = false;
      this.pause();
    }
    // po zapisie, bo komunikat o jego niepowodzeniu zająłby to samo miejsce; znacznik dopiero teraz, żeby otwarcie ekranu powyżej go nie zużyło
    this.ptFallbackNotice = true;
    void saved.then(() => { if (this.ui.cur) this.showPathTracingFallback(); });
  }
  changed(o) { const s = this.save.settings; Object.assign(s, o); this.persist(); }
  fps(on, t) { this.ui.fps(on, t); }
  /** Klawisze i pad w menu; w jeździe steruje silnik. */
  action(a) {
    if (!this.ui.cur) return; const k = { padup: [0, -1], paddown: [0, 1], padleft: [-1, 0], padright: [1, 0], up: [0, -1], down: [0, 1], left: [-1, 0], right: [1, 0] }[a];
    if (k) this.ui.move(...k); else if (a === 'padok' || a === 'ok') this.ui.ok(); else if (a === 'padback' || a === 'back' || a === 'pause') this.ui.back(); else if (a === 'padon') this.ui.toast('KONTROLER POŁĄCZONY');
  }
}
addEventListener('keydown', (e) => { const A = window.DA; if (!A?.ui?.cur) return; const k = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', KeyW: 'up', KeyS: 'down', KeyA: 'left', KeyD: 'right', Enter: 'ok', NumpadEnter: 'ok', Escape: 'back' }[e.code]; if (k) { e.preventDefault(); if (k === 'back' || k === 'ok' ? !e.repeat : true) A.action(k); } });
// obracanie auta w garażu przeciąganiem pustego miejsca
let drag = null; addEventListener('pointerdown', (e) => { const A = window.DA; if (A?.ui && !A.race && ['main', 'garage', 'tuning'].includes(A.ui.cur) && !e.target.closest('button,input,.side')) drag = e.clientX; }); addEventListener('pointermove', (e) => { if (drag !== null) { call('Drag', e.clientX - drag); drag = e.clientX; } }); addEventListener('pointerup', () => (drag = null));
addEventListener('contextmenu', (e) => e.preventDefault());
const app = (window.DA = new App()); app.EVENTS = EVENTS; app.CAMS = CAMS; app.ASSISTS = ASSISTS; app.placeOf = placeOf; app.dec = dec; app.setLang = setLang;
// silnik podpina swój obiekt chwilę po wczytaniu strony; w zwykłej przeglądarce (podgląd ekranów) dane są zastępcze
let n = 0; const wait = setInterval(() => { if (ue()) { clearInterval(wait); call('Ready'); } else if (++n > 40 && !window.ue) { clearInterval(wait); document.documentElement.style.background = '#334'; app.boot({ langs: ['pl'], gpu: 'Podgląd', w: innerWidth, h: innerHeight, hz: 165, dlss: true, fg: true, fgMax: 3 }); app.loaded(); } }, 50);
