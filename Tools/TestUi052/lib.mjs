// Wspólne narzędzia testów UI 0.5.2: odczyt źródeł, tabela tłumaczeń z menu.html, czytnik czcionek TTF i model układu HUD.
// Nic tu nie ładuje gry ani silnika; HUD C++ jest rysowany przez Slate, więc jego geometrię liczy model poniżej,
// a testy pilnują (wzorcami w źródle), że model nadal odpowiada DriftHud.cpp.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

// DRIFT_ROOT pozwala puścić testy na kopii drzewa (próba, czy testy łapią celowo zepsute źródła).
export const ROOT = process.env.DRIFT_ROOT ? path.resolve(process.env.DRIFT_ROOT) : path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
export const P = (...a) => path.join(ROOT, ...a);
export const read = (...a) => fs.readFileSync(P(...a), 'utf8').replace(/\r\n/g, '\n');
export const exists = (...a) => fs.existsSync(P(...a));
export const mtime = (...a) => fs.statSync(P(...a)).mtimeMs;

export const LANGS = ['pl', 'en', 'de', 'fr', 'es', 'it', 'pt', 'uk', 'ru', 'tr', 'ja', 'zh', 'ko'];

// ── tłumaczenia ──────────────────────────────────────────────────────────────
/** Pary „klucz\n12 wersji” z dowolnego tekstu (menu.html albo literał z strings.js); tak samo jak MORE w strings.js. */
export function parseRows(text) {
  const L = text.replace(/\r/g, '').split('\n'); const rows = new Map(); const dups = [];
  for (let i = 0; i < L.length - 1; i++) {
    const v = L[i + 1].split('|');
    if (v.length === 12 && L[i].length && !L[i].includes('|') && !L[i].startsWith(' ') && !L[i].includes('`')) { if (rows.has(L[i])) dups.push(L[i]); rows.set(L[i], v); i++; }
  }
  return { rows, dups };
}
/** Tylko dodatki z Web/strings.js: dokładnie ten sam podział co w pliku (para wierszy), z walidacją 12 wersji. */
export function parseMore() {
  const s = read('Web', 'strings.js'); const a = s.indexOf('const MORE = `') + 14; const b = s.indexOf('`;', a);
  const L = s.slice(a, b).trim().split('\n'); const out = []; const bad = [];
  if (L.length % 2) bad.push('nieparzysta liczba wierszy');
  for (let i = 0; i + 1 < L.length; i += 2) { const v = L[i + 1].split('|'); if (v.length !== 12) bad.push(`${L[i]}: ${v.length} wersji`); out.push([L[i], v]); }
  return { pairs: out, bad };
}
/** Pełna tabela z paczki menu.html (to ona jedzie do gry). Wersje: [pl, en, de, fr, es, it, pt, uk, ru, tr, ja, zh, ko]; PL = klucz. */
export function bundleTable() { const { rows } = parseRows(read('Content', 'Web', 'menu.html')); return rows; }
/** Co dostaje C++ w DA.sendStrings → UDriftMenu::Strings: tylko klucze, których tłumaczenie różni się od klucza i klucz <120 znaków (hudStrings). */
export function hudDict(table, lang) {
  const i = LANGS.indexOf(lang) - 1; const d = new Map(); if (i < 0) return d;
  for (const [k, v] of table) if (k.length < 120 && v[i] !== k) d.set(k, v[i]);
  return d;
}
export const tr = (dict, k) => (dict.has(k) ? dict.get(k) : k); // UDriftMenu::T

// ── wycinanie kodu ───────────────────────────────────────────────────────────
/** Zwraca tekst od `from` do pasującego nawiasu klamrowego (włącznie), pomijając napisy i szablony. */
export function braceBlock(text, from) {
  const o = text.indexOf('{', from); let d = 0, q = null;
  for (let i = o; i < text.length; i++) {
    const c = text[i];
    if (q) { if (c === '\\') i++; else if (c === q) q = null; continue; }
    if (c === '"' || c === "'" || c === '`') { q = c; continue; }
    if (c === '{') d++; else if (c === '}' && --d === 0) return text.slice(from, i + 1);
  }
  throw new Error('niedomknięty blok od ' + from);
}

// ── czcionki TTF ─────────────────────────────────────────────────────────────
export class Font {
  constructor(file) {
    this.file = file; const b = fs.readFileSync(file); const dv = new DataView(b.buffer, b.byteOffset, b.byteLength); this.dv = dv;
    const n = dv.getUint16(4); const t = {};
    for (let i = 0; i < n; i++) { const o = 12 + i * 16; t[b.toString('latin1', o, o + 4)] = { off: dv.getUint32(o + 8), len: dv.getUint32(o + 12) }; }
    this.t = t; this.upm = dv.getUint16(t.head.off + 18); this.nh = dv.getUint16(t.hhea.off + 34);
    this.cap = t['OS/2'] && t['OS/2'].len >= 96 && dv.getUint16(t['OS/2'].off) >= 2 ? dv.getInt16(t['OS/2'].off + 88) / this.upm : .7;
    if (!(this.cap > .3 && this.cap < 1)) this.cap = .7;
    this.map = this.#cmap();
  }
  #cmap() {
    const { dv, t } = this; const base = t.cmap.off; const n = dv.getUint16(base + 2); let best = null;
    for (let i = 0; i < n; i++) { const pid = dv.getUint16(base + 4 + i * 8), eid = dv.getUint16(base + 6 + i * 8), off = base + dv.getUint32(base + 8 + i * 8); const fmt = dv.getUint16(off); const score = fmt === 12 && pid === 3 && eid === 10 ? 3 : fmt === 4 && pid === 3 && eid === 1 ? 2 : fmt === 12 || fmt === 4 ? 1 : 0; if (score && (!best || score > best.score)) best = { score, off, fmt }; }
    if (!best) throw new Error('brak tablicy cmap: ' + this.file);
    const m = new Map(); const { off } = best;
    if (best.fmt === 12) { const g = dv.getUint32(off + 12); for (let i = 0; i < g; i++) { const o = off + 16 + i * 12; const s = dv.getUint32(o), e = dv.getUint32(o + 4), gl = dv.getUint32(o + 8); for (let c = s; c <= e && c - s < 70000; c++) m.set(c, gl + c - s); } }
    else {
      const sc = dv.getUint16(off + 6) / 2; const end = off + 14, st = end + sc * 2 + 2, dl = st + sc * 2, ro = dl + sc * 2;
      for (let i = 0; i < sc; i++) {
        const e = dv.getUint16(end + i * 2), s = dv.getUint16(st + i * 2), d = dv.getInt16(dl + i * 2), r = dv.getUint16(ro + i * 2);
        for (let c = s; c <= e && c !== 0xffff; c++) { let g; if (!r) g = (c + d) & 0xffff; else { const p = ro + i * 2 + r + (c - s) * 2; g = dv.getUint16(p); if (g) g = (g + d) & 0xffff; } if (g) m.set(c, g); }
      }
    }
    return m;
  }
  has(cp) { return (this.map.get(cp) || 0) > 0; }
  adv(cp) { const g = this.map.get(cp); if (!g) return null; const hm = this.t.hmtx.off; const i = Math.min(g, this.nh - 1); return this.dv.getUint16(hm + i * 4) / this.upm; }
}
const cache = new Map();
const font = (f) => { if (!cache.has(f)) cache.set(f, new Font(f)); return cache.get(f); };
const FACES = [['saira-condensed-600'], ['saira-condensed-700'], ['saira-condensed-800'], ['barlow-condensed-500'], ['barlow-condensed-600']];
const arial = 'C:/Windows/Fonts/ARIALNB.TTF'; const hasArial = fs.existsSync(arial);
/** Czcionki jednego kroju HUD w kolejności szukania glifu jak w DriftHud.cpp Font(): baza, -ext, potem (cyrylica) ARIALNB z Windows. */
export function faceFonts(F, withSystem = true) {
  const n = FACES[F][0]; const a = [font(P('Content', 'Drift', 'Fonts', n + '.ttf')), font(P('Content', 'Drift', 'Fonts', n + '-ext.ttf'))];
  if (withSystem && hasArial) a.push(font(arial));
  return a;
}
const isWide = (c) => (c >= 0x2E80 && c < 0xD800) || (c >= 0xF900 && c < 0xFB00) || (c >= 0xFF00 && c < 0xFFF0);
/** Szerokość tekstu w px CSS: sumy advance z hmtx (bez kerningu). Brakujące glify: pełna szerokość dla CJK, 0,55 em dla reszty; lista braków w `miss`. */
export function textWidth(F, px, text, miss = null) {
  const fs_ = faceFonts(F); let w = 0;
  for (const ch of text) {
    const cp = ch.codePointAt(0); if (cp === 0x2009) { w += px * .2; continue; }
    let a = null; for (const f of fs_) { a = f.adv(cp); if (a !== null) break; }
    if (a === null) { if (miss) miss.add(ch); a = isWide(cp) ? 1 : .55; }
    w += a * px;
  }
  return w;
}
/** Które znaki tekstu mają glif w krojach dołączonych do gry (bez czcionek systemowych): to, czego może zabraknąć na innym komputerze. */
export function missingInBundled(F, text) { const f = faceFonts(F, false); return [...new Set([...text].filter((ch) => { const cp = ch.codePointAt(0); return cp > 32 && cp !== 0x2009 && !f.some((x) => x.has(cp)); }))]; }
export const capHeight = (F) => faceFonts(F)[0].cap;

// ── model układu HUD (DriftHud.cpp OnPaint) ──────────────────────────────────
export const S600 = 0, S700 = 1, S800 = 2, B500 = 3, B600 = 4;
export const cl = (lo, v, hi) => Math.min(hi, Math.max(lo, v));
export const normal = (F, px) => (F < 3 ? Math.round(1.135 * px) + Math.round(.439 * px) : Math.round(px) + Math.round(.2 * px));
export const base = (F, px, line) => { const up = F < 3 ? 1.135 : 1, dn = F < 3 ? .439 : .2; const asc = Math.round(up * px), des = Math.round(dn * px); return Math.floor((line - asc - des) / 2) + asc; };
const box = (x0, y0, x1, y1) => ({ x0, y0, x1, y1 });
/** Widoczny prostokąt tekstu: od wysokości wersalików do 0,2 em pod linią pisma. */
const txt = (F, px, text, x, baseY, miss) => { const w = textWidth(F, px, text, miss); return box(x, baseY - capHeight(F) * px, x + w, baseY + .2 * px); };
const join = (...r) => box(Math.min(...r.map((q) => q.x0)), Math.min(...r.map((q) => q.y0)), Math.max(...r.map((q) => q.x1)), Math.max(...r.map((q) => q.y1)));
export const overlap = (a, b) => { const x = Math.min(a.x1, b.x1) - Math.max(a.x0, b.x0), y = Math.min(a.y1, b.y1) - Math.max(a.y0, b.y0); return x > 0 && y > 0 ? { x, y } : null; };

/**
 * Prostokąty elementów HUD dla okna W×H (jednostki Slate = px CSS), według wzorów z OnPaint.
 * s: napisy i stan (domyślnie najszersze rozsądne wartości).
 */
export function hud(W, H, s = {}) {
  // poniżej 640×360 układ liczy się w wirtualnej przestrzeni ≥ 640×360 i skaluje równomiernie (UiScale w OnPaint), min. .25
  const k = W < 640 || H < 360 ? cl(.25, Math.min(W / 640, H / 360), 1) : 1; if (!(W > 0 && H > 0) || k === 1) return hudRaw(W, H, s);
  const R = hudRaw(W / k, H / k, s); const sc = (v) => (typeof v === 'number' ? v * k : Array.isArray(v) ? v.map((x) => (typeof x === 'number' ? x * k : x)) : v && typeof v === 'object' && 'x0' in v ? box(v.x0 * k, v.y0 * k, v.x1 * k, v.y1 * k) : v);
  const out = {}; for (const [n, v] of Object.entries(R)) out[n] = n === 'driftFit' || n === 'miss' || n === 'toastLines' ? v : sc(v); out.uiScale = k; return out;
}
export function hudRaw(W, H, s = {}) {
  const o = {
    labels: { time: 'Czas', rec: 'Rekord', dist: 'Dystans', prog: 'Postęp', gas: 'Gaz', brk: 'Hamulec' }, score: '8 888 888', rec: '8 888 888', clock: '88:88.888', delta: '\u221288.88',
    pos: '', cab: false, endless: false, speed: '888', gear: '8', points: '888 888', under: '88\u00B0', mult: 'x8', toast: '', wear: false, bonus: [], drift: true, ...s,
  };
  const Qw = W / 100, Qh = H / 100, Mx = cl(14, 2.4 * Qw, 42), My = cl(12, 3.2 * Qh, 34); const miss = new Set(); const R = { Mx, My, miss };
  // lewy górny róg
  { const bPos = !!o.pos; const Fs = bPos ? 28 : cl(36, 6.2 * Qh, 60); let Y = My; const parts = [];
    if (bPos) { const Ps = cl(46, 8 * Qh, 84); parts.push(txt(S800, Ps, o.pos, Mx, Y + base(S800, Ps, Ps * .9), miss)); Y += Ps * .9; }
    parts.push(txt(S700, Fs, o.score, Mx, Y + base(S700, Fs, Fs * .95), miss)); Y += Fs * .95; const Hb = normal(S600, 22), Bl = base(S600, 22, Hb);
    for (let i = 0; i < 2; i++) { Y += 5; const lab = i ? o.labels.time : o.labels.rec; const val = i ? o.clock : o.rec; parts.push(txt(B500, 18, lab, Mx, Y + Bl, miss)); const X = Mx + textWidth(B500, 18, lab, miss) + 10; parts.push(txt(S600, 22, val, X, Y + Bl, miss)); if (i && o.delta) { const Tw = Math.max(textWidth(S600, 22, val, miss), textWidth(S600, 22, '88:88.888')); parts.push(txt(S600, 22, o.delta, X + Tw + 10, Y + Bl, miss)); } Y += Hb; }
    R.left = join(...parts); R.leftBot = Y; R.leftRight = Math.max(Mx, R.left.x1); }
  // prawy górny róg: mapa i postęp
  { const Wd = cl(120, 21 * Qh, 196), X = W - Mx - Wd; let Y = My; R.map = box(X, Y, X + Wd, Y + Wd); Y += Wd + 7; if (!o.endless) Y += 8;
    const lab = o.endless ? o.labels.dist : o.labels.prog, val = o.endless ? (o.dist || '88\u2009888 m') : '100%'; const bs = Y + base(B500, 17, normal(B500, 17));
    // podpis i wartość: gdy para nie mieści się z odstępem 8 px, pismo maleje (min. 10 px), a gdy i to nie wystarcza (Lw+Vw+6 > Wd), wartość schodzi do drugiego wiersza
    let Mf = 17; const PairW = textWidth(B500, Mf, lab, miss) + textWidth(S700, Mf, val, miss); if (PairW + 8 > Wd) Mf = cl(10, Mf * Math.max(1, Wd - 8) / Math.max(1, PairW), 17);
    const Lw = textWidth(B500, Mf, lab, miss), Vw = textWidth(S700, Mf, val, miss), Lh = normal(B500, Mf), Vh = normal(S700, Mf), two = !(Lw + Vw + 6 <= Wd);
    R.mapLabel = txt(B500, Mf, lab, X, Y + base(B500, Mf, Lh), miss); R.mapValue = txt(S700, Mf, val, X + Wd - Vw, Y + (two ? Lh : 0) + base(S700, Mf, Vh), miss);
    R.mapFoot = box(X, R.map.y0, X + Wd, Y + (two ? Lh + Vh : Math.max(Lh, Vh))); R.mapW = Wd; R.mapLeft = X; R.mapFont = Mf; R.mapTwoRows = two; R.mapGap = two ? Infinity : Wd - Lw - Vw; }
  // prawy dolny róg
  { const Wd = cl(190, 31 * Qh, 270), X = W - Mx - Wd, Bot = H - My, Ph = normal(B500, 15), Ped = Ph * 2 + 4; let Y = Bot - Ped;
    const Nm = [o.labels.gas, o.labels.brk]; const Lb = Math.max(textWidth(B500, 15, Nm[0], miss), textWidth(B500, 15, Nm[1], miss)) + 9; R.pedalLabel = Lb; R.pedalBar = Wd - Lb;
    R.pedals = box(X, Y, X + Wd, Bot); Y -= 9 + 13; R.rpm = box(X - 1, Y - 1, X + Wd + 1 + Math.tan(16 * Math.PI / 180) * 7, Y + 14); Y -= 14;
    const Vs = cl(62, 11.5 * Qh, 108), Gs = cl(28, 5 * Qh, 46); const Uw = textWidth(B500, 17, 'km/h', miss), Gw = Math.max(Uw, textWidth(S700, Gs, o.gear, miss), Gs * .7), Uy = Y - 3 - 17;
    const kmh = txt(B500, 17, 'km/h', X + Wd - Gw, Uy + base(B500, 17, 17), miss), gear = txt(S700, Gs, o.gear, X + Wd - textWidth(S700, Gs, o.gear, miss), Uy - Gs * .8 + base(S700, Gs, Gs * .8), miss);
    const sx = X + Wd - Gw - 12 - textWidth(S800, Vs, o.speed, miss); const spd = txt(S800, Vs, o.speed, sx, Y - Vs * .8 + base(S800, Vs, Vs * .8), miss);
    R.speed = join(kmh, gear, spd); R.speedX = sx; R.br = join(R.pedals, R.rpm, R.speed); R.brX = X; R.brW = Wd; R.brLeft = X;
    if (o.wear) { const Hd = cl(58, 11 * Qh, 96), K = Hd / 84, Dx = X - 16 - 44 * K; R.wear = box(Dx, Bot - Hd, Dx + 44 * K, Bot); R.brLeft = Math.min(R.brLeft, Dx); } }
  // góra, środek: drift (w wąskich oknach blok kurczy się do .55 i mieści między lewym blokiem a mapą, jak w OnPaint)
  if (o.drift) { let Fs = cl(40, 7.4 * Qh, 72), Ms = cl(25, 4.3 * Qh, 40), As = cl(22, 3.6 * Qh, 32), Cx = W / 2, BarW = 210; let Y = cl(10, 3 * Qh, 32); const y0 = Y;
    let PtsW, Mw, Mh, Aw, Ah, Lh; const measure = () => { PtsW = textWidth(S800, Fs, o.points, miss); Mw = Math.max(textWidth(S800, Ms, o.mult, miss), textWidth(S800, Ms, 'x8')) + 26; Mh = Ms + 7; Aw = Math.max(textWidth(S700, As, o.under, miss), textWidth(S700, As, '88\u00B0')); Ah = normal(S700, As); Lh = Math.max(Mh, Ah); };
    measure(); const dMin = R.leftRight + 10, dMax = R.mapLeft - 10, avail = dMax - dMin; R.driftAvail = avail; R.driftFit = 1;
    if (avail > 60) { BarW = Math.min(BarW, avail - 2); let half = Math.max(PtsW, Mw + 26 + Aw, BarW + 2) / 2;
      if (2 * half > avail) { const fit = cl(.55, avail / (2 * half), 1); R.driftFit = fit; Fs *= fit; Ms *= fit; As *= fit; measure(); half = Math.max(PtsW, Mw + 26 + Aw, BarW + 2) / 2; }
      if (Cx - half < dMin) Cx = Math.min(dMax - half, dMin + half); else if (Cx + half > dMax) Cx = Math.max(dMin + half, dMax - half); }
    const pts = box(Cx - PtsW / 2, Y + base(S800, Fs, Fs * .92) - capHeight(S800) * Fs, Cx + PtsW / 2, Y + base(S800, Fs, Fs * .92) + .2 * Fs); Y += Fs * .92 + 5;
    const X = Cx - (Mw + 26 + Aw) / 2; const row = box(X, Y, X + Mw + 26 + Aw, Y + Lh); Y += Lh + 10; const bar = box(Cx - BarW / 2 - 1, Y - 1, Cx + BarW / 2 + 1, Y + 4);
    R.drift = join(pts, row, bar); R.driftY0 = y0; }
  // premie
  if (o.bonus.length) { const Fs = cl(23, 3.9 * Qh, 36), X = cl(20, 2.2 * Qw, 44); let Y = Math.max((o.cab ? 37.5 : 24) * Qh, R.leftBot + 26); const rs = [];
    for (const b of o.bonus) { const Bw = textWidth(S800, Fs, b[0], miss), Tw = Bw + 12 + textWidth(S800, Fs, b[1], miss); rs.push(box(X, Y, X + Tw, Y + Fs)); Y += Fs + 3; } R.bonus = join(...rs); }
  // komunikat u dołu: odsuwa się od tablicy prędkości/ikony uszkodzeń, w razie potrzeby zmniejsza pismo (min. 12 px) i zawija
  if (o.toast) { let Tpx = 20, Tw = textWidth(B600, Tpx, o.toast, miss), Th = normal(B600, Tpx), Bw = Tw + 47, Bh = Th + 18, X = W / 2 - Bw / 2, Y = H - cl(24, 9 * Qh, 90) - Bh;
    const limR = Math.min(W - Mx, R.brLeft - 12), maxW = limR - Mx; R.toastLimR = limR;
    if ((X + Bw > limR || X < Mx) && maxW > 80) { if (Bw > maxW) { Tpx = cl(12, Tpx * Math.max(1, maxW - 47) / Math.max(1, Tw), 20); Tw = textWidth(B600, Tpx, o.toast, miss); Th = normal(B600, Tpx); Bw = Tw + 47; Bh = Th + 18; Y = H - cl(24, 9 * Qh, 90) - Bh; } X = Math.max(Mx, Math.min(X, limR - Bw)); }
    const lines = Bw > maxW && maxW > 80 ? wrapText(o.toast, Math.max(Tpx + 1, maxW - 47), Tpx, (s) => textWidth(B600, Tpx, s)) : [o.toast];
    if (lines.length > 1) { let mw = 0; for (const l of lines) mw = Math.max(mw, textWidth(B600, Tpx, l)); Bw = Math.min(maxW, mw + 47); Bh = Th * lines.length + 18; X = Math.max(Mx, Math.min(W / 2 - Bw / 2, limR - Bw)); Y = Math.max(My, H - cl(24, 9 * Qh, 90) - Bh); R.toastLines = lines; }
    R.toast = box(X, Y, X + Bw, Y + Bh); R.toastText = Tw; R.toastPx = Tpx; R.toastLineWidths = lines.map((l) => textWidth(B600, Tpx, l)); }
  return R;
}

// ── Wrap() z DriftHud.cpp (jednostki UTF-16 jak TCHAR; para zastępcza nie jest rozcinana) ──
const trimEnd = (s) => s.replace(/\s+$/, ''), trimStart = (s) => s.replace(/^\s+/, '');
/** Port 1:1 FPen::Wrap; `Wide` mierzy szerokość napisu (w teście HUD: prawdziwe metryki czcionki, w teście Wrap: jednostki). */
export function wrapText(T, MaxW, Px, Wide) {
  const Lines = []; if (!T.length || !Number.isFinite(MaxW) || MaxW <= Px) { Lines.push(T); return Lines; }
  const code = (i) => T.charCodeAt(i), IsHigh = (c) => c >= 0xD800 && c <= 0xDBFF, IsLow = (c) => c >= 0xDC00 && c <= 0xDFFF;
  const Step = (S, I) => I + (I + 1 < S.length && IsHigh(S.charCodeAt(I)) && IsLow(S.charCodeAt(I + 1)) ? 2 : 1);
  const IsWideBreak = (c) => c >= 0x2E80 && !IsLow(c) && c !== 0x3001 && c !== 0x3002 && c !== 0xFF0C && c !== 0xFF0E;
  let Cur = '', Pos = 0, guard = 0;
  while (Pos < T.length) {
    if (++guard > 100000) throw new Error('pętla bez końca');
    if (!Cur.length) { while (Pos < T.length && T[Pos] === ' ') Pos++; if (Pos >= T.length) break; }
    if (T[Pos] === '\n') { Lines.push(trimEnd(Cur)); Cur = ''; Pos++; continue; }
    let End = Pos;
    if (T[End] === ' ') { while (End < T.length && T[End] === ' ') End++; }
    else if (IsWideBreak(code(End))) { End = Step(T, End); while (End < T.length && (code(End) === 0x3001 || code(End) === 0x3002 || code(End) === 0xFF0C || code(End) === 0xFF0E)) End++; }
    else { while (End < T.length && T[End] !== ' ' && T[End] !== '\n' && !IsWideBreak(code(End))) End = Step(T, End); }
    const Tok = T.slice(Pos, Pos + Math.max(Step(T, Pos) - Pos, End - Pos));
    if (Cur.length && trimStart(Tok).length && Wide(trimEnd(Cur + Tok)) > MaxW) { Lines.push(trimEnd(Cur)); Cur = ''; continue; }
    if (!Cur.length && Wide(Tok) > MaxW) {
      let K = Step(Tok, 0);
      if (K < Tok.length) { while (K < Tok.length) { const Next = Step(Tok, K); if (Wide(Tok.slice(0, Next)) > MaxW) break; K = Next; } Lines.push(Tok.slice(0, K)); Pos += K; continue; }
    }
    Cur += Tok; Pos += Tok.length;
  }
  if (trimEnd(Cur).length) Lines.push(trimEnd(Cur)); if (!Lines.length) Lines.push(''); return Lines;
}
