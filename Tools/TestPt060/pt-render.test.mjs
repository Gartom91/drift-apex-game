// PT-08/09/10/11: wykonuje PRAWDZIWY C++ przejścia renderera (DriftMenu.cpp) i cały DriftQuality.cpp z atrapami silnika (stubs.h).
// Wymaga MSVC (vcvars64.bat; inna ścieżka w VCVARS). Nie uruchamia UE ani GPU. DRIFT_ROOT wskazuje inne drzewo źródeł (próby z celowo zepsutym kodem).
import { test, describe, after } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { execFileSync, spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = process.env.DRIFT_ROOT ? path.resolve(process.env.DRIFT_ROOT) : path.resolve(HERE, '..', '..');
const VCVARS = process.env.VCVARS || 'C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat';
const src = (f) => fs.readFileSync(path.join(ROOT, 'Source', 'DriftApex', f), 'utf8').replace(/^﻿/, '').replace(/\r\n/g, '\n');
const menu = src('DriftMenu.cpp');

/** Od nagłówka funkcji do klamry zamykającej; klamry w napisach, znakach i komentarzach się nie liczą. */
function cut(text, start) {
  const a = text.indexOf(start); assert.ok(a >= 0, `nie znaleziono: ${start}`);
  const skip = /\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])+'|[{}]/g; skip.lastIndex = a;
  let depth = 0, m;
  while ((m = skip.exec(text))) { if (m[0] === '{') depth++; else if (m[0] === '}' && --depth === 0) return text.slice(a, skip.lastIndex); }
  throw new Error(`brak końca: ${start}`);
}

const MENU = ['void UDriftMenu::Js(', 'void UDriftMenu::PageLoading(', 'void UDriftMenu::Ready(', 'bool UDriftMenu::Save(', 'FString UDriftMenu::ProfileWithPathTracingFallback(', 'void UDriftMenu::Settings(', 'void UDriftMenu::Leave(bool', 'void UDriftMenu::ResetLeave(', 'void UDriftMenu::CancelLeave(', 'bool UDriftMenu::CheckLeaveTimeout(', 'bool UDriftMenu::LeaveSaved(', 'void UDriftMenu::CompleteLeave(',
  'void UDriftMenu::Screen(', 'void UDriftMenu::Apply()', 'static void FreshShadows(', 'void UDriftMenu::TickRenderChange(', 'void UDriftMenu::FinishRenderChange(', 'void UDriftMenu::AbortRenderChange(', 'void UDriftMenu::EndRenderChange(',
  'void UDriftMenu::ApplySettingsNow(', 'void UDriftMenu::Travel(', 'void UDriftMenu::Restart(', 'void UDriftMenu::Resume(', 'void UDriftMenu::Pause(', 'void UDriftMenu::SceneReady(',
  'void UDriftMenu::Stick(', 'void UDriftMenu::Turn(', 'bool UDriftMenu::Key('];

const hasCl = process.platform === 'win32' && fs.existsSync(VCVARS);

describe('PT-08..15: przejście PT, timeouty, cvary, pauza, gałka, restart, CEF (prawdziwy C++)', { skip: !hasCl && `brak MSVC: ${VCVARS}` }, () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'drift-pt-'));
  after(() => fs.rmSync(dir, { recursive: true, force: true }));
  const put = (f, t) => fs.writeFileSync(path.join(dir, f), '﻿' + t);
  for (const f of ['stubs.h', 'menu_stub.h', 'cases.cpp']) put(f, fs.readFileSync(path.join(HERE, f), 'utf8').replace(/^﻿/, ''));
  const warm = [/static constexpr int32 WarmCabin = \d+; static constexpr int32 WarmFrames = \d+;/, /static constexpr int32 SettleFrames = \d+;/, /static constexpr double ShapesLimit = [\d.]+;/].map((r) => r.exec(src('DriftMenu.h'))?.[0]); assert.ok(warm.every(Boolean), 'brak stałych rozgrzewki w DriftMenu.h'); put('warm.gen.h', warm.join('\n') + '\n');
  const settings = /^struct FDriftSettings \{.*\};$/m.exec(src('DriftModel.h'))?.[0]; assert.ok(settings, 'brak FDriftSettings w DriftModel.h');
  put('CoreMinimal.h', `#pragma once\n#include "stubs.h"\n${settings}\n`);
  put('DriftQuality.h', src('DriftQuality.h'));
  put('DriftQuality.cpp', src('DriftQuality.cpp'));
  for (const h of ['DriftGameMode.h', 'Engine/World.h', 'DriftDraw.h', 'Misc/FileHelper.h', 'DriftApex.h', 'DriftModel.h', 'Engine/Engine.h', 'Engine/GameViewportClient.h', 'HAL/IConsoleManager.h', 'Misc/CommandLine.h', 'Misc/ConfigCacheIni.h', 'Misc/Parse.h', 'DriftFrames.h', 'StreamlineLibraryDLSSG.h', 'RenderUtils.h']) {
    fs.mkdirSync(path.join(dir, path.dirname(h)), { recursive: true }); put(h, '#pragma once\n#include "CoreMinimal.h"\n');
  }
  const analog = cut(menu, 'virtual bool HandleAnalogInputEvent(').replace('virtual ', '').replace(' override', '');
  const keys = `class FDriftKeys\n{\npublic:\n\texplicit FDriftKeys(UDriftMenu* M) { Menu = M; }\n\t${analog}\n\tTWeakRef Menu; double X = 0, Y = 0;\n};\n`;
  const json = /^static TSharedPtr<FJsonObject> Parse\(.*$/m.exec(menu)?.[0]; assert.ok(json, 'brak Parse');
  // IsProfile jest tu uproszczone (pełne reguły sprawdzają testy profilu)
  const profile = 'static bool IsProfile(const FString& T) { TSharedPtr<FJsonObject> J; return FJsonSerializer::Deserialize(T, J) && J->HasField("credits"); }';
  put('menu_under_test.inc', `${json}\n${profile}\n` + keys + MENU.map((n) => cut(menu, n)).join('\n') + '\n');

  fs.writeFileSync(path.join(dir, 'build.cmd'), `@call "${VCVARS}" >nul 2>nul\r\n@cl /nologo /std:c++20 /EHsc /utf-8 /W3 /I. /FIstubs.h cases.cpp DriftQuality.cpp /Fe:cases.exe\r\n`);
  const build = spawnSync('cmd', ['/d', '/c', '.\\build.cmd'], { cwd: dir, encoding: 'utf8' });
  const exe = path.join(dir, 'cases.exe');

  test('wycięty kod kompiluje się', () => { assert.equal(build.status, 0, build.stdout + build.stderr); });
  const names = build.status === 0 ? execFileSync(exe, ['--list'], { encoding: 'utf8' }).trim().split(/\r?\n/) : [];
  for (const n of names) test(n, () => { const r = spawnSync(exe, [n], { encoding: 'utf8', timeout: 60000 }); assert.equal(r.status, 0, r.stdout || `kod ${r.status} ${r.signal ?? ''}`); });

});
