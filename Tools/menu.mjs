// Składa menu gry do jednego pliku Content/Web/menu.html. Kod ekranów pochodzi wprost z oryginału, nic nie jest w nim zmieniane.
// node Tools/menu.mjs <folder oryginalnej gry> [folder z node_modules, gdy oryginał go nie ma]
import path from 'node:path'; import fs from 'node:fs'; import { createRequire } from 'node:module'; import { pathToFileURL, fileURLToPath } from 'node:url';
const ROOT = path.join(path.dirname(fileURLToPath(import.meta.url)), '..'), GAME = path.resolve(process.argv[2]), MODS = path.resolve(process.argv[3] ?? GAME), req = createRequire(path.join(MODS, 'package.json')), OUT = path.join(ROOT, 'Content', 'Web');
const { build } = await import(pathToFileURL(req.resolve('vite')).href.replace(/index\.cjs$/, 'dist/node/index.js'));
// Klucze z Web/strings.js nadpisują wpisy z oryginału bez duplikowania ich w wynikowej paczce menu.html.
const moreKeys = (() => {
  const s = fs.readFileSync(path.join(ROOT, 'Web', 'strings.js'), 'utf8').replace(/\r\n/g, '\n'), m = /const MORE = `([\s\S]*?)`;/.exec(s);
  const L = m ? m[1].trim().split('\n') : [], K = new Set();
  for (let i = 0; i + 1 < L.length; i += 2) K.add(L[i]);
  return K;
})();
const dedupeI18n = {
  name: 'dedupe-i18n',
  transform(code, id) {
    if (!/[\\/]src[\\/]i18n[\\/]table\d+\.js$/.test(id)) return null;
    const norm = code.replace(/\r\n/g, '\n'), m = /(export\s+default\s+`)([\s\S]*?)(`;?)/.exec(norm);
    if (!m) return null;
    const L = m[2].trim().split('\n');
    if (L.length % 2 !== 0) return null;
    const kept = [];
    for (let i = 0; i < L.length; i += 2) if (!moreKeys.has(L[i])) kept.push(L[i], L[i + 1]);
    if (kept.length === L.length) return null;
    return `${norm.slice(0, m.index)}${m[1]}\n${kept.join('\n')}\n${m[3]}${norm.slice(m.index + m[0].length)}`;
  },
};
const r = await build({ root: path.join(ROOT, 'Web'), configFile: false, logLevel: 'warn', cacheDir: path.join(ROOT, 'Intermediate/vite'), plugins: [dedupeI18n], resolve: { alias: [{ find: '@game', replacement: path.join(GAME, 'src') }, { find: /^(three|@fontsource\/.*)$/, replacement: path.join(MODS, 'node_modules').replace(/\\/g, '/') + '/$1' }] }, server: { fs: { strict: false } }, build: { write: false, target: 'chrome128', assetsInlineLimit: 1e8, cssCodeSplit: false, modulePreload: false, rollupOptions: { output: { format: 'iife', codeSplitting: false } } } });
const out = [r].flat().flatMap((q) => q.output), js = out.filter((q) => q.type === 'chunk').map((q) => q.code).join('\n'), css = out.filter((q) => q.fileName.endsWith('.css')).map((q) => q.source).join('\n'), rest = out.filter((q) => q.type === 'asset' && !/\.(css|html)$/.test(q.fileName)).map((q) => q.fileName);
fs.mkdirSync(OUT, { recursive: true }); fs.writeFileSync(path.join(OUT, 'menu.html'), `<!doctype html><html lang="pl"><head><meta charset="utf-8"><title>DRIFT // APEX</title><style>${css}</style></head><body><div id="ui"></div><script>${js.replace(/<\/script/g, '<\\/script')}</script></body></html>`);
console.log(`menu.html ${(fs.statSync(path.join(OUT, 'menu.html')).size / 1024).toFixed(0)} KB${rest.length ? ', pliki poza stroną: ' + rest.join(', ') : ''}`);
