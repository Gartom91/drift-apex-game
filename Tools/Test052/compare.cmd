@echo off
rem Porownanie fizyki z nagraniem oryginalnej gry dla zrodel biezacych i z HEAD; raporty obok siebie w Intermediate\Test052\compare-*.md.
rem Zrodla HEAD bierze z "git archive" (nic nie zmienia w repozytorium).
setlocal & cd /d "%~dp0..\.."
if exist Intermediate\Test052\baza-src rmdir /s /q Intermediate\Test052\baza-src
mkdir Intermediate\Test052\baza-src || exit /b 1
git archive HEAD Source/DriftCore | tar -x -C Intermediate/Test052/baza-src || exit /b 1
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
for %%V in (biezace baza) do (
  if "%%V"=="biezace" (set "SRC=%cd%") else (set "SRC=%cd%\Intermediate\Test052\baza-src")
  if not exist "Intermediate\Test052\cmp-%%V" mkdir "Intermediate\Test052\cmp-%%V"
  call set "P=%%SRC%%\Source\DriftCore\Private"
  call cl /nologo /MP /std:c++20 /O2 /fp:precise /EHsc /utf-8 /W3 "/I%%SRC%%\Source\DriftCore\Public" "/FoIntermediate\Test052\cmp-%%V\\" "/FeIntermediate\Test052\cmp-%%V\compare.exe" Tools\compare_main.cpp "%%P%%\Car.cpp" "%%P%%\Chassis.cpp" "%%P%%\Body.cpp" "%%P%%\Surfaces.cpp" "%%P%%\Damage.cpp" "%%P%%\Data.gen.cpp" "%%P%%\Track.cpp" "%%P%%\World.cpp" "%%P%%\Route.cpp" "%%P%%\Breeze.cpp" "%%P%%\Simulation.cpp" "%%P%%\Firm.cpp" "%%P%%\Drive.cpp" "%%P%%\Rivals.cpp" "%%P%%\Scenery.cpp" "%%P%%\Dynamics.cpp" "%%P%%\Compare.cpp" || exit /b 1
  "Intermediate\Test052\cmp-%%V\compare.exe" Tools\reference.bin "Intermediate\Test052\compare-%%V.md" > "Intermediate\Test052\compare-%%V.txt"
  echo %%V: kod wyjscia %errorlevel%
)
fc /b Intermediate\Test052\compare-biezace.md Intermediate\Test052\compare-baza.md && echo RAPORTY IDENTYCZNE BAJT W BAJT
