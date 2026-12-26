@echo off
rem Testy poprawek fizyki 0.5.2: buduje Intermediate\Test052\<nazwa>\test052.exe i go uruchamia.
rem   Tools\Test052\test052.cmd [a b c d e f g]        zrodla z biezacego drzewa
rem   Tools\Test052\test052.cmd baza [a b ...]         zrodla z HEAD (git archive), z -DBASELINE: pokazuje, ze testy lapia stare bledy
setlocal & cd /d "%~dp0..\.."
set "NAME=biezace" & set "SRC=%cd%" & set "DEF="
if "%1"=="baza" (
  set "NAME=baza" & set "DEF=/DBASELINE" & set "SRC=%cd%\Intermediate\Test052\baza-src" & shift
  if exist "%cd%\Intermediate\Test052\baza-src" rmdir /s /q "%cd%\Intermediate\Test052\baza-src"
  mkdir "%cd%\Intermediate\Test052\baza-src" || exit /b 1
  git archive HEAD Source/DriftCore | tar -x -C Intermediate/Test052/baza-src || exit /b 1
)
set "OUT=%cd%\Intermediate\Test052\%NAME%"
if not exist "%OUT%" mkdir "%OUT%"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set "P=%SRC%\Source\DriftCore\Private"
cl /nologo /MP /std:c++20 %DEF% /O2 /fp:precise /EHsc /utf-8 /W3 "/I%SRC%\Source\DriftCore\Public" "/Fo%OUT%\\" "/Fe%OUT%\test052.exe" Tools\Test052\test052_main.cpp "%P%\Car.cpp" "%P%\Chassis.cpp" "%P%\Body.cpp" "%P%\Surfaces.cpp" "%P%\Damage.cpp" "%P%\Data.gen.cpp" "%P%\Track.cpp" "%P%\World.cpp" "%P%\Route.cpp" "%P%\Breeze.cpp" "%P%\Simulation.cpp" "%P%\Firm.cpp" "%P%\Drive.cpp" "%P%\Rivals.cpp" "%P%\Scenery.cpp" "%P%\Dynamics.cpp" || exit /b 1
"%OUT%\test052.exe" %1 %2 %3 %4 %5 %6 %7
exit /b %errorlevel%
