@echo off
rem Regresje po przegladzie: miedzyczasy, respawn/off, reset/okrazenie, premia po podbiciach.
rem   Tools\Test052\regresje.cmd [s r p]        zrodla biezace
rem   Tools\Test052\regresje.cmd mut <1-5> [..] zrodla ze zmutowanym Drive.cpp (Tools\Test052\mutuj.mjs): test ma wtedy zawiesc
setlocal & cd /d "%~dp0..\.."
set "NAME=regresje" & set "SRC=%cd%"
if "%1"=="mut" (
  set "NAME=mut%2" & set "SRC=%cd%\Intermediate\Test052\mut%2-src"
  if exist "Intermediate\Test052\mut%2-src" rmdir /s /q "Intermediate\Test052\mut%2-src"
  mkdir "Intermediate\Test052\mut%2-src\Source" || exit /b 1
  xcopy /e /i /q /y Source\DriftCore "Intermediate\Test052\mut%2-src\Source\DriftCore" >nul || exit /b 1
  node Tools\Test052\mutuj.mjs %2 "Intermediate\Test052\mut%2-src\Source\DriftCore\Private\Drive.cpp" || exit /b 1
  shift & shift
)
set "OUT=%cd%\Intermediate\Test052\%NAME%"
if not exist "%OUT%" mkdir "%OUT%"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set "P=%SRC%\Source\DriftCore\Private"
cl /nologo /MP /std:c++20 /O2 /fp:precise /EHsc /utf-8 /W3 "/I%SRC%\Source\DriftCore\Public" "/Fo%OUT%\\" "/Fe%OUT%\regresje.exe" Tools\Test052\regresje_main.cpp "%P%\Car.cpp" "%P%\Chassis.cpp" "%P%\Body.cpp" "%P%\Surfaces.cpp" "%P%\Damage.cpp" "%P%\Data.gen.cpp" "%P%\Track.cpp" "%P%\World.cpp" "%P%\Route.cpp" "%P%\Breeze.cpp" "%P%\Simulation.cpp" "%P%\Firm.cpp" "%P%\Drive.cpp" "%P%\Rivals.cpp" "%P%\Scenery.cpp" "%P%\Dynamics.cpp" || exit /b 1
"%OUT%\regresje.exe" %1 %2 %3 %4
exit /b %errorlevel%
