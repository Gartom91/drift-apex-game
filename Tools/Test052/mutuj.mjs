// Tworzy zmutowana kopie Drive.cpp (tylko w Intermediate): node mutuj.mjs <nr> <plik>. Kazda mutacja cofa jedna poprawke; regresje musza to wykryc.
import fs from 'node:fs';
const [nr, file] = [process.argv[2], process.argv[3]]; let s = fs.readFileSync(file, 'utf8').replace(/\r\n/g, '\n');
const M = {
  // 1: stary kod po dodaniu kontaktu: kazdy start serii po przerwie dostaje +0,35, takze po podbiciu
  1: ['\t\tif (!active && groundBreak && gapT > 0) AddMult(0.35);', '\t\tif (!active && gapT > 0) AddMult(0.35);'],
  // 2: przerwanie na ziemi nie jest zapamietywane: nigdy +0,35
  2: ['\tif (contact && !ok) groundBreak = true;', ''],
  // 3: punkty kontrolne licza sie takze przy off
  3: ['if (mode == Mode::Free || length <= 0 || sim.off || back.On()) return;', 'if (mode == Mode::Free || length <= 0 || back.On()) return;'],
  // 4: Restart nie czysci punktow
  4: ['fresh.clear(); splits.clear(); }', 'fresh.clear(); }'],
  // 5: punkty kontrolne licza sie takze w trakcie powrotu klawiszem R
  5: ['if (mode == Mode::Free || length <= 0 || sim.off || back.On()) return;', 'if (mode == Mode::Free || length <= 0 || sim.off) return;'],
  // 6: punkt zapisywany z czasem sprzed kroku (zegar wyscigu bez biezacego kroku)
  6: ['splits.push_back(time);', 'splits.push_back(time - kDt);'],
  // 7: wszystkie progi na raz zamiast po kolei (brak kolejnosci): prog 4 przed 3
  7: ['while (splits.size() < count && sim.s > path.startS + length * (splits.size() + 1) / (count + 1))', 'while (splits.size() < count && sim.s > path.startS + length * (count - splits.size()) / (count + 1))'],
};
const m = M[nr]; if (!m) { console.error('brak mutacji ' + nr); process.exit(1); } if (!s.includes(m[0])) { console.error('mutacja ' + nr + ': nie znaleziono tekstu do zmiany'); process.exit(1); }
fs.writeFileSync(file, s.replace(m[0], m[1])); console.log('mutacja ' + nr + ' zastosowana');
