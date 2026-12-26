// Sprawdza zasady z FDaxFile::Load(File, bTrack) (Source/DriftApex/DaxFile.cpp, 0.5.2) na prawdziwych plikach .dat i na przypadkach negatywnych.
// To lustro logiki w JS (UE nie jest tu uruchamiane); zgodnosc tekstu zrodla z lustrem pilnuje zrodla.mjs.
// Uzycie (z folderu projektu): node Tools/Test052/dax-valid.mjs [folder z .dat/.dax, domyslnie Content/Drift]
import fs from 'node:fs'; import path from 'node:path';
let pass = 0, fail = 0; const check = (c, m) => { if (c) pass++; else { fail++; console.log('  FAIL ' + m); } };
const INT32_MAX = 2147483647;
/** Odpowiednik FDaxFile::Load po wczytaniu bajtow: zwraca { ok, why, head }. */
export function load(bytes, bTrack) {
  if (bytes.length < 8 || bytes.subarray(0, 4).toString('latin1') !== 'DAX1') return { ok: false, why: 'magic/rozmiar' };
  const len = bytes[4] | (bytes[5] << 8) | (bytes[6] << 16) | (bytes[7] * 16777216);
  if (len >= INT32_MAX || len > bytes.length - 8) return { ok: false, why: 'dlugosc naglowka' };
  let parsed; try { parsed = JSON.parse(bytes.subarray(8, 8 + len).toString('utf8')); } catch { return { ok: false, why: 'json' }; }
  if (parsed === null || typeof parsed !== 'object' || Array.isArray(parsed)) return { ok: false, why: 'nie obiekt' };
  if (bTrack) {
    if (!Array.isArray(parsed.place)) return { ok: false, why: 'brak place' };
    for (const v of parsed.place) { const at = v && typeof v === 'object' && !Array.isArray(v) ? v.at : undefined; if (!Array.isArray(at) || at.length !== 3 || at.some((a) => typeof a !== 'number' || !Number.isFinite(a))) return { ok: false, why: 'place.at' }; }
  }
  return { ok: true, head: parsed };
}
const mk = (head, extra = 0, lenOverride) => { const j = Buffer.from(typeof head === 'string' ? head : JSON.stringify(head)); const h = Buffer.alloc(8); h.write('DAX1', 0, 'latin1'); h.writeUInt32LE(lenOverride ?? j.length, 4); return Buffer.concat([h, j, Buffer.alloc(extra)]); };
if (process.argv[1] && import.meta.url.endsWith(path.basename(process.argv[1]))) {
  const dir = process.argv[2] || 'Content/Drift';
  console.log('[dax] prawdziwe pliki');
  const files = fs.readdirSync(dir).filter((f) => /\.(dat|dax)$/.test(f)).sort(); check(files.length > 0, `brak plikow .dat/.dax w ${dir}`);
  for (const f of files) {
    const fd = fs.openSync(path.join(dir, f), 'r'); const st = fs.fstatSync(fd); const h8 = Buffer.alloc(8); fs.readSync(fd, h8, 0, 8, 0); const len = h8.readUInt32LE(4); const full = Buffer.alloc(8 + Math.min(len, st.size - 8)); fs.readSync(fd, full, 0, full.length, 0); fs.closeSync(fd);
    // plik skrocony do samego naglowka: dlugosc sprawdzamy wzgledem prawdziwego rozmiaru, wiec dopelniamy zerami do rozmiaru pliku bez wczytywania ciala
    const probe = Buffer.concat([full, Buffer.alloc(0)]); const r = load(probe, false); const rt = load(probe, true);
    const nPlace = r.ok && Array.isArray(r.head.place) ? r.head.place.length : -1; const isTrack = f.endsWith('.dat') && nPlace >= 0;
    console.log(`  ${f.padEnd(24)} ${(st.size / 1048576).toFixed(1).padStart(7)} MB, naglowek ${len} B, ${r.ok ? 'JSON ok' : 'BLAD ' + r.why}, place: ${nPlace}, bTrack=true: ${rt.ok ? 'przechodzi' : 'ODRZUCONY ' + rt.why}`);
    check(len < INT32_MAX && len <= st.size - 8, `${f}: dlugosc naglowka ${len} poza plikiem ${st.size}`); check(r.ok, `${f}: naglowek DAX1 nie przechodzi bTrack=false (${r.why})`);
    if (f.endsWith('.dat')) check(rt.ok, `${f}: plik trasy odrzucony przez bTrack=true (${rt.why}) - gra by sie nie uruchomila na tej trasie`);
  }
  console.log('[dax] przypadki negatywne i graniczne');
  const P = (at) => ({ place: [{ at }] });
  const N = [
    ['za krotki (7 B)', Buffer.from('DAX1\0\0\0'), false, false], ['zla sygnatura', Buffer.concat([Buffer.from('DAX2'), Buffer.alloc(8)]), false, false],
    ['dlugosc > plik', mk({ a: 1 }, 0, 9999), false, false], ['dlugosc 0xFFFFFFFF', mk({ a: 1 }, 0, 0xffffffff), false, false], ['dlugosc 0x80000000', mk({ a: 1 }, 0, 0x80000000), false, false], ['dlugosc 0x7FFFFFFF', mk({ a: 1 }, 0, 0x7fffffff), false, false],
    ['dlugosc = reszta pliku', mk({ a: 1 }, 0), true, false], ['dlugosc 0 (pusty JSON)', mk('', 4, 0), false, false], ['JSON uszkodzony', mk('{"a":'), false, false], ['JSON to tablica', mk('[1,2,3]'), false, false], ['JSON to liczba', mk('5'), false, false], ['JSON null', mk('null'), false, false],
    ['bez place, bTrack=false ok', mk({ a: 1 }), true, false], ['bez place, bTrack=true', mk({ a: 1 }), true, false], ['place nie tablica', mk({ place: 5 }), true, false], ['place pusta tablica', mk({ place: [] }), true, true],
    ['at poprawne', mk(P([1, 2, 3])), true, true], ['at ujemne i zera', mk(P([-1e6, 0, 1e-9])), true, true], ['at 2 liczby', mk(P([1, 2])), true, false], ['at 4 liczby', mk(P([1, 2, 3, 4])), true, false], ['at brak', mk({ place: [{ x: 1 }] }), true, false], ['at nie tablica', mk(P('abc')), true, false],
    ['at null w srodku', mk('{"place":[{"at":[1,null,3]}]}'), true, false], ['at string w srodku', mk('{"place":[{"at":[1,"2",3]}]}'), true, false], ['at bool', mk('{"place":[{"at":[1,true,3]}]}'), true, false], ['at 1e999 = inf', mk('{"place":[{"at":[1,1e999,3]}]}'), true, false], ['at -1e999 = -inf', mk('{"place":[{"at":[-1e999,2,3]}]}'), true, false],
    ['element null', mk('{"place":[null]}'), true, false], ['element liczba', mk('{"place":[7]}'), true, false], ['element tablica', mk('{"place":[[1,2,3]]}'), true, false], ['jeden zly z wielu', mk({ place: [{ at: [1, 2, 3] }, { at: [4, 5, 6] }, { at: [7, 8] }] }), true, false], ['dopelnienie spacjami za JSON', Buffer.concat([mk('{"place":[{"at":[1,2,3]}]}  ', 0)]), true, true],
  ];
  for (const [name, b, wantFalse, wantTrue] of N) { const a = load(b, false).ok, t = load(b, true).ok; check(a === wantFalse, `${name}: bTrack=false dalo ${a}, oczekiwano ${wantFalse}`); check(t === wantTrue, `${name}: bTrack=true dalo ${t}, oczekiwano ${wantTrue}`); }
  // wartosc dlugosci w bajtach o wysokim bicie (uint32 bez znaku, a nie int32 ze znakiem) czytana poprawnie
  { const b = mk({ a: 1 }); b.writeUInt32LE(0xfffffff0, 4); check(load(b, false).ok === false, 'dlugosc z wysokim bitem nie jest odrzucona'); }
  // zapis w kolejnosci little-endian zamiast reinterpret_cast: bajty 4..7 = 0x0000011F -> 287
  { const j = Buffer.from(JSON.stringify({ place: [{ at: [1, 2, 3] }], pad: 'x'.repeat(287 - 45) })); const pad = 287 - j.length; const body = pad >= 0 ? Buffer.concat([j, Buffer.alloc(pad, 0x20)]) : j; const h = Buffer.alloc(8); h.write('DAX1'); h.writeUInt32LE(body.length, 4); check(load(Buffer.concat([h, body]), true).ok, 'little-endian 287 B'); }
  console.log(`\n${fail ? 'BLEDY' : 'OK'}: ${pass} sprawdzen OK, ${fail} bledow`); process.exit(fail ? 1 : 0);
}
