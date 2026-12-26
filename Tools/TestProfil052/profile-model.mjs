// Model logiki zapisu profilu 0.5.2 z Source/DriftApex/DriftMenu.cpp (Profile, IsProfile, ProfileReleaseVersion,
// AddPreviousReleaseProfiles, LoadProfile, Save) na prawdziwym systemie plików.
// To NIE jest kod C++: silnik UE5.8 nie jest tu dostępny. Testy pilnują założeń (kolejność, warunki, brak nadpisania),
// a profil-kontrakt.test.mjs sprawdza w źródle C++, że te założenia nadal tam stoją.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

/** Odpowiednik IsProfile(): wymagane credits (liczba), car (tekst), owned (niepusta tablica tekstów); records/medals/settings/tunes, jeśli są, muszą być obiektami. */
export function isProfile(text) {
  let j;
  try { j = JSON.parse(text); } catch { return false; }
  if (!j || typeof j !== 'object' || Array.isArray(j)) return false;
  if (typeof j.credits !== 'number' || typeof j.car !== 'string') return false;
  if (!Array.isArray(j.owned) || j.owned.length === 0 || j.owned.some((c) => typeof c !== 'string')) return false;
  for (const k of ['records', 'medals', 'settings', 'tunes']) {
    if (k in j && (j[k] === null || typeof j[k] !== 'object' || Array.isArray(j[k]))) return false;
  }
  return true;
}

/**
 * Odpowiednik ProfileReleaseVersion(): "major.minor[.patch]", 2–3 człony, tylko cyfry, do 5 znaków, każdy ≤ 65535.
 * Zwraca BigInt (klucz 16 bitów na człon; brak patcha = 0) albo null.
 */
export function releaseVersion(text) {
  const parts = String(text).split('.');
  if (parts.length < 2 || parts.length > 3) return null;
  let key = 0n;
  for (const p of parts) {
    if (p === '' || p.length > 5 || !/^[0-9]+$/.test(p)) return null;
    const n = parseInt(p, 10);
    if (n > 65535) return null;
    key = (key << 16n) | BigInt(n);
  }
  return parts.length === 2 ? key << 16n : key;
}

/** Operacje na plikach, które testy mogą podmieniać, żeby wywołać awarię w wybranym miejscu. */
export const realOps = {
  exists: (p) => fs.existsSync(p),
  isDir: (p) => fs.existsSync(p) && fs.statSync(p).isDirectory(),
  read: (p) => { try { return fs.readFileSync(p, 'utf8'); } catch { return null; } },
  mkdir: (p) => { try { fs.mkdirSync(p, { recursive: true }); return true; } catch { return false; } },
  /** Zapis tymczasowy + Flush(true) (fsync). */
  writeFlushed: (p, text) => { try { const fd = fs.openSync(p, 'w'); try { fs.writeSync(fd, Buffer.from(text, 'utf8')); fs.fsyncSync(fd); } finally { fs.closeSync(fd); } return true; } catch { return false; } },
  /** MoveFileExW: bez MOVEFILE_REPLACE_EXISTING nie wolno nadpisać istniejącego celu. */
  move: (from, to, replace) => { try { if (!replace && fs.existsSync(to)) return false; fs.renameSync(from, to); return true; } catch { return false; } },
  del: (p) => { try { fs.rmSync(p, { force: true }); return true; } catch { return false; } },
  listDirs: (p) => { try { return fs.readdirSync(p, { withFileTypes: true }).filter((d) => d.isDirectory()).map((d) => d.name); } catch { return []; } },
  mtime: (p) => { try { return fs.statSync(p).mtimeMs; } catch { return -Infinity; } },
};

export class ProfileStore {
  /**
   * @param {object} o
   * @param {string} o.dir          katalog profilu użytkownika (UserSettingsDir/DriftApex/Saved); w próbie z -UserDir to ProjectSavedDir
   * @param {string[]} [o.legacy]   ProjectSavedDir i ProjectDir/Saved (w tej kolejności)
   * @param {object} [o.releases]   { parent, current, projectDir }: foldery starszych paczek ZIP obok bieżącej (DRIFT-APEX-<wersja>-beta)
   * @param {boolean} [o.trial]     -DriftMenu
   * @param {boolean} [o.keep]      -DriftKeep
   * @param {boolean} [o.userDir]   w próbie podano -UserDir (wtedy proba.json leży bezpośrednio w katalogu zapisu)
   * @param {string} [o.savedDir]   ProjectSavedDir dla prób bez -UserDir (profil: Saved/MenuTrials/<guid>/proba.json)
   * @param {string} [o.guid]       identyfikator próby
   * @param {boolean} [o.noUserDir] UserSettingsDir() puste
   */
  constructor({ dir, legacy = [], releases = null, trial = false, keep = false, userDir = false, savedDir = null, guid = null, noUserDir = false, ops = {} }) {
    this.dir = dir; this.legacyDirs = legacy; this.releases = releases; this.trial = trial; this.keep = keep;
    this.ops = { ...realOps, ...ops };
    this.guid = guid ?? crypto.randomUUID().replace(/-/g, '');
    if (trial) this.dir = userDir ? dir : path.join(savedDir ?? dir, 'MenuTrials', this.guid);
    this.name = trial ? 'proba.json' : 'profil.json';
    this.target = noUserDir && !trial ? '' : path.join(this.dir, this.name);
    this.booted = false;              // bBooted: strona już raz wystartowała (przy przeładowaniu próba nie jest "świeża")
    this.onDisk = undefined;          // TOptional<FString> ProfileOnDisk
    this.blocked = false; this.warning = false; this.warningPath = '';
    this.mutexBusy = false;           // drugi proces trzyma mutex zapisu dłużej niż 100 ms
    this.beforeMove = null;           // haczyk: coś dzieje się między zapisem pliku tymczasowego a podmianą
    this.log = [];
  }

  /** AddPreviousReleaseProfiles(): profile starszych wydań, najnowsza wersja pierwsza, potem świeższy plik, potem ścieżka. */
  previousReleaseProfiles() {
    const r = this.releases; if (!r) return [];
    const current = releaseVersion(r.current); if (current === null) return [];
    const install = path.dirname(r.projectDir), parent = path.dirname(install);
    const out = [];
    for (const dir of this.ops.listDirs(parent)) {
      const m = /^DRIFT-APEX-(.*)-beta$/i.exec(dir); if (!m) continue;
      const older = releaseVersion(m[1]);
      if (older === null || older >= current) continue;
      const pkg = path.join(parent, dir);
      if (path.resolve(pkg).toLowerCase() === path.resolve(install).toLowerCase()) continue;
      const p = path.join(pkg, 'DriftApex', 'Saved', 'profil.json');
      out.push({ version: older, modified: this.ops.mtime(p), path: p });
    }
    out.sort((a, b) => (a.version !== b.version ? (a.version > b.version ? -1 : 1) : a.modified !== b.modified ? b.modified - a.modified : a.path < b.path ? -1 : a.path > b.path ? 1 : 0));
    return out.map((c) => c.path);
  }

  /** LoadProfile(): zwraca tekst profilu do przekazania stronie ("" = brak). Stan (blokada, ostrzeżenie) jest przy każdym wywołaniu zerowany, więc przeładowanie strony widzi poprawiony plik. */
  load() {
    const o = this.ops;
    this.onDisk = undefined; this.warningPath = ''; this.blocked = this.warning = false;
    if (!this.target) { this.log.push('brak katalogu profilu użytkownika'); this.warning = this.blocked = true; return ''; }
    const fresh = this.trial && !this.booted && !this.keep;
    const exists = (p) => o.exists(p) || o.isDir(p);
    const read = (p) => {
      const t = o.isDir(p) ? null : o.read(p);
      if (t !== null && isProfile(t)) return t;
      this.log.push(`nie można wczytać ${p}; plik zachowany`);
      return null;
    };
    const readTarget = () => {
      const t = read(this.target);
      if (t !== null) this.onDisk = t; else { this.warningPath = this.target; this.warning = this.blocked = true; }
      return fresh ? '' : (t ?? '');
    };
    if (exists(this.target)) return readTarget();
    if (this.trial) return '';

    const legacy = [...this.legacyDirs.map((d) => path.join(d, this.name)), ...this.previousReleaseProfiles()];
    let firstUnreadable = '';
    for (const p of legacy) {
      if (path.resolve(p) === path.resolve(this.target) || !exists(p)) continue;
      const t = read(p);
      if (t === null) { if (!firstUnreadable) firstUnreadable = p; continue; }
      if (!this.save(t)) {
        if (exists(this.target)) return readTarget(); // inna instancja zdążyła utworzyć zapis
        this.warning = true; this.warningPath = p; this.log.push(`profil z ${p}; kopia do ${this.target} nieudana`);
      }
      return t;
    }
    this.warningPath = firstUnreadable; this.warning = this.blocked = firstUnreadable !== '';
    return '';
  }

  /** Save(): true tylko gdy profil rzeczywiście leży na dysku (albo już był identyczny). */
  save(json) {
    const o = this.ops;
    if (!this.target || this.blocked || !isProfile(json)) return false;
    if (this.mutexBusy) return false;
    const replace = this.onDisk !== undefined;
    let current = null;
    if (replace) {
      current = o.read(this.target);
      if (current === null || current !== this.onDisk) { this.log.push('profil zmienił się poza grą'); return false; }
      if (current === json) return true;
    }
    const temp = `${this.target}.${crypto.randomUUID().replace(/-/g, '')}.tmp`;
    let flushed = false;
    if (o.mkdir(path.dirname(this.target))) flushed = o.writeFlushed(temp, json);
    let saved = false;
    if (flushed) {
      this.beforeMove?.(temp);
      saved = o.move(temp, this.target, replace);
    }
    if (saved) this.onDisk = json;
    else { o.del(temp); this.log.push('nie udało się zapisać profilu'); }
    return saved;
  }

  /** Pliki .tmp pozostawione obok profilu (po udanym albo nieudanym zapisie ma ich nie być). */
  leftovers() { try { return fs.readdirSync(this.dir).filter((f) => f.endsWith('.tmp')); } catch { return []; } }
}
