// Ekrany oryginału z kilkoma zmianami, które wynikają z silnika: napisy o silniku, śledzenie promieni i premia za czystą jazdę.
import { UI, MODES } from '@game/ui/ui.js'; import { T, localize } from '@game/i18n/index.js'; import { fmtInt } from '@game/core/util.js';
const el = (h) => { const t = document.createElement('template'); t.innerHTML = h.trim(); return t.content.firstElementChild; };
/** Numer wydania w menu głównym; ten sam jest w ProjectVersion w Config/DefaultGame.ini. */
const WERSJA = '0.6.0 beta';
export class Screens extends UI {
  r_main(s) {
    super.r_main(s);
    this.syncFoot(s);
    const foot = s.querySelector('.foot');
    foot?.append(el(`<span>${WERSJA}</span>`));
    const { profileWarning, profilePath } = this.app.scr;
    if (foot && profileWarning) {
      const notice = el('<div class="profile-warning" role="alert"></div>');
      notice.textContent = T(profileWarning);
      if (profilePath) {
        const path = el('<small dir="ltr"></small>');
        path.textContent = profilePath;
        notice.append(path);
      }
      foot.before(notice);
    }
  }
  /** Podpowiedzi klawiszy/przycisków w stopce menu głównego dopasowane do ostatniego wejścia. */
  setPad(on) { if (this.pad === !!on) return; this.pad = !!on; if (this.cur === 'main' && this.screens?.main) this.syncFoot(this.screens.main); }
  syncFoot(s) { const B = s?.querySelectorAll('.foot span > b'); if (!B || B.length < 3) return; const K = this.pad ? ['D-Pad', 'A / ✕', 'B / ○'] : ['↑ ↓', 'Enter', 'Esc']; for (let i = 0; i < 3; i++) B[i].textContent = K[i]; }
  setLang(l) { super.setLang(l); this.app.sendStrings?.(); }
  /** Śledzenie ścieżek liczy każdy piksel, więc w pełnej rozdzielczości (DLAA) jest za wolne. Razem z nim włącza się wtedy DLSS Jakość, a po wyłączeniu wraca DLAA; pozostałych trybów nic nie zmienia. */
  act(a, v) {
    const t = this.app.save.settings, on = () => t.rt !== false && t.quality === 'REALISTIC' && !!t.pt, was = on(); if (a === 'up') delete t.upWas; /* własny wybór zostaje po wyłączeniu */ const r = super.act(a, v); if (on() === was) return r;
    if (!was) { if (!t.up || t.up === 'native') { t.upWas = 'native'; super.act('up', 'quality'); } } else if (t.upWas) { const u = t.upWas; delete t.upWas; if (t.up === 'quality') super.act('up', u); }
    return r;
  }
  /** Przy śledzeniu ścieżek silnik liczy tryb ZRÓWNOWAŻONY w 55% (DriftQuality.cpp), więc podana rozdzielczość musi się zgadzać. */
  dlssRows(t) {
    const V = this.app.view, max = V.fgMax || 1, want = this.app.fgWant(), X = [[0, 'WYŁĄCZONE'], [1, 'x2'], [2, 'x3'], [3, 'x4']]; let h = super.dlssRows(t);
    // AUTO: karty z x3 i x4 same dobierają liczbę dodatkowych klatek do odświeżania ekranu (DriftFrames.cpp)
    if (V.fg) { const seg = this.seg('fgx', X.slice(0, 2 + max), want), L = X.slice(0, 1 + max); if (max > 1) L.splice(1, 0, [4, 'AUTO']); if (!h.includes(seg)) console.warn('brak wiersza generowania klatek'); h = h.replace(seg, this.seg('fgx', L, want)); if (max > 1) h = h.replace(T('Działa tylko bez limitu FPS.'), (m) => `${m} ${T('AUTO dobiera liczbę klatek do odświeżania ekranu, więc ruch jest najrówniejszy.')}`); }
    const K = t.up === 'balanced' ? [.58, .55] : null; if (!K || t.rt === false || t.quality !== 'REALISTIC' || !t.pt) return h;
    const f = (k) => `${Math.round(V.W * k)}×${Math.round(V.H * k)}`; return h.replace(f(K[0]), f(K[1]));
  }
  r_settings(s) {
    super.r_settings(s); const box = s.querySelector('.set'); if (!box) return; const L = [...box.children];
    // śledzenie promieni jest przy każdej jakości, śledzenie ścieżek jak w oryginale tylko przy REALISTIC; dotyku tu nie ma
    for (let i = 0; i < L.length; i++) { const t = L[i].firstChild?.nodeValue || ''; if (t === 'Sterowanie dotykowe') { L[i].remove(); L[i + 1].remove(); } }
    const Q = [...box.querySelectorAll('[data-a=quality]')].pop()?.parentElement, on = this.app.save.settings.rt !== false; if (Q) Q.after(el('<label>Ray tracing<p style="color:var(--mu);margin:4px 0 0;line-height:1.3;font-size:.85em">Światło odbite i odbicia liczone śledzeniem promieni. Wyłączenie przyspiesza grę.</p></label>'), el(`<div class="seg"><button data-a="tog" data-v="rt" class="${on ? 'on' : ''}">${on ? 'WŁĄCZONE' : 'WYŁĄCZONE'}</button></div>`));
    // rozmycie tła jak w obiektywie: garaż, menu i widok z kabiny
    { const M = [...box.querySelectorAll('[data-s=mblur]')].pop()?.closest('.set > div'), dof = this.app.save.settings.dof !== false; if (M) M.after(el(`<label>Głębia ostrości<p style="color:var(--mu);margin:4px 0 0;line-height:1.3;font-size:.85em">Tło w garażu i menu oraz deska w kabinie są lekko rozmyte, jak w obiektywie.</p></label>`), el(`<div class="seg"><button data-a="tog" data-v="dof" class="${dof ? 'on' : ''}">${dof ? 'WŁĄCZONE' : 'WYŁĄCZONE'}</button></div>`), el(`<label>Krople i blask na obiektywie<p style="color:var(--mu);margin:4px 0 0;line-height:1.3;font-size:.85em">Deszcz zostawia krople na szkle kamery, a mocne światła ciągną smugi.</p></label>`), el(`<div class="seg"><button data-a="tog" data-v="lens" class="${this.app.save.settings.lens !== false ? 'on' : ''}">${this.app.save.settings.lens !== false ? 'WŁĄCZONE' : 'WYŁĄCZONE'}</button></div>`)); }
    { const pt = box.querySelector('[data-a=tog][data-v=pt]'); if (pt && !on) { pt.disabled = true; pt.classList.remove('on'); pt.textContent = T('WYŁĄCZONE'); } const P = pt?.parentElement?.previousElementSibling; P?.querySelector('p')?.remove(); P?.append(el(`<p style="color:var(--mu);margin:4px 0 0;line-height:1.3;font-size:.85em">${on ? T('Path tracing działa płynnie z DLSS Jakość lub niższym. DLAA mocno obniża liczbę klatek.') : T('Path tracing wymaga włączonego ray tracingu.')}</p>`)); }
    // moduł NVIDII wczytuje się razem z grą, więc pierwsze włączenie wymaga ponownego uruchomienia
    const V = this.app.view; if (V?.fg && !V.fgOn && this.app.fgWant()) { const F = [...box.querySelectorAll('[data-a=fgx]')].pop()?.parentElement; F?.previousElementSibling?.append(el(`<p style="color:var(--ac,#ff5a1f);margin:4px 0 0;line-height:1.3;font-size:.85em">${T('Zmiana działa od następnego uruchomienia gry.')}</p>`)); }
  }
  /** Trasa bez końca losuje typ mapy i drogę przy starcie, a nie powstaje w trakcie jazdy. */
  r_tracks(s) { super.r_tracks(s); if ((this.app.save.mode || 'attack') !== 'endless') return; const p = s.querySelector('.body p.sub'); if (p) p.textContent = T(MODES.endless[1]) + ' ' + T('Typ mapy i droga są losowane przy każdym starcie, wybór trasy nie ma tu znaczenia.'); }
  r_about(s) { super.r_about(s); const R = s.querySelectorAll('td'); for (let i = 0; i < R.length; i += 2) { const k = R[i].textContent; if (k === 'Silnik grafiki') R[i + 1].textContent = 'Unreal Engine 5.8, Epic Games'; if (k === 'Okno aplikacji') R[i + 1].textContent = 'Chromium Embedded Framework, BSD'; } const p = [...s.querySelectorAll('p.sub')].pop(); p?.before(el('<p class="sub" style="max-width:none">Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.</p>')); }
  r_result(s) {
    super.r_result(s);
    const w = this.app.result.rewards;
    if (w.clean) s.querySelector('.g')?.append(el(`<div><b class="cr">+${fmtInt(w.clean)} CR</b><span>${w.cleanFull ? T('Jazda bez wypadków') : T('Ostrożna jazda')}</span></div>`));
    const notice = el('<div class="profile-warning" role="alert" hidden></div>');
    s.querySelector('.res > .row:last-child')?.before(notice);
    this.updateResultSaveWarning(s);
    localize(s);
  }
  updateResultSaveWarning(s = this.screens.result) {
    const notice = s.querySelector('.profile-warning');
    if (!notice) return;
    notice.hidden = !this.app.result?.saveFailed;
    notice.textContent = notice.hidden ? '' : T('Nie udało się zapisać profilu.');
  }
}
