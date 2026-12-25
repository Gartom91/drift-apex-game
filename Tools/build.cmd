@echo off
rem Kompiluje kod: build.cmd (edytor) albo build.cmd game
setlocal & cd /d "%~dp0.." & call "%~dp0engine.cmd" || exit /b 1
set "T=DriftApexEditor" & if "%1"=="game" set "T=DriftApex"
call "%UE%\Engine\Build\BatchFiles\Build.bat" %T% Win64 Development "-Project=%cd%\DriftApex.uproject" -WaitMutex -NoHotReload
