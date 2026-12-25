// Zdjęcia z oryginalnej gry (tylko odczyt, osobny katalog danych), do porównań obok siebie. electron Tools/oryg.cjs <folder gry> <parametry strony> "<sekundy:kod|sekundy:zdjecie nazwa|...>"
// Zegar rusza, gdy gra jest gotowa, i stoi, gdy wczytuje trasę. Zdjęcia: Saved/Bench/<nazwa>.png. W kodzie A to obiekt gry (window.__da). Bez dźwięku.
const { app, BrowserWindow } = require('electron'), fs = require('fs'), path = require('path');
const [GAME, Q, CUES] = process.argv.slice(-3), ROOT = path.resolve(__dirname, '..'), W = +(process.env.W || 1920), H = +(process.env.H || 1200);
app.setPath('userData', path.join(ROOT, 'Intermediate/oryg-dane')); app.commandLine.appendSwitch('force-device-scale-factor', '1'); app.commandLine.appendSwitch('force_high_performance_gpu'); app.commandLine.appendSwitch('ignore-gpu-blocklist'); app.commandLine.appendSwitch('mute-audio');
const wait = (ms) => new Promise((r) => setTimeout(r, ms));
app.whenReady().then(async () => {
  const w = new BrowserWindow({ show: true, x: 0, y: 0, width: W, height: H, useContentSize: true, frame: false, enableLargerThanScreen: true, webPreferences: { backgroundThrottling: false } }); w.webContents.on('console-message', (e) => { if (e.level === 'error' || /^\[/.test(e.message)) console.log('strona:', String(e.message).slice(0, 300)); });
  await w.loadFile(path.join(GAME, 'dist/index.html'), { search: Q }); await w.webContents.executeJavaScript(`localStorage.clear()`); w.webContents.reload(); await wait(300); const js = (c) => w.webContents.executeJavaScript(`(async()=>{const A=window.__da;${c}})()`).catch((e) => console.log('błąd:', c.slice(0, 80), e.message));
  const ready = async () => { for (let i = 0; i < 900; i++) { if (await js(`return !!(A&&A.last&&!A.busy&&!document.getElementById('load').classList.contains('on'))`)) return; await wait(100); } console.log('gra nie wstała'); app.exit(2); };
  await ready(); let t = Date.now(); for (const c of CUES.split('|')) {
    const i = c.indexOf(':'), at = +c.slice(0, i) * 1000, q = c.slice(i + 1).trim(), left = at - (Date.now() - t); if (left > 0) await wait(left); if (q.startsWith('zdjecie ')) { const f = path.join(ROOT, 'Saved/Bench', q.slice(8) + '.png'); fs.writeFileSync(f, (await w.webContents.capturePage()).toPNG()); console.log('zdjęcie', f); } else { const r = await js(q.startsWith('@') ? fs.readFileSync(q.slice(1), 'utf8') : q); if (r !== undefined) console.log(JSON.stringify(r)); }
    const b = Date.now(); await ready(); t += Date.now() - b;
  } app.exit(0);
});
