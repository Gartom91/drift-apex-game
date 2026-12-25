@echo off
rem Jak package.cmd, ale tylko nowy program i menu: trasy i materialy z ostatniego pelnego pakowania (kilka minut).
setlocal & cd /d "%~dp0.." & call "%~dp0engine.cmd" || exit /b 1
start "" /b powershell -NoProfile -ExecutionPolicy Bypass -File Tools\szybko.ps1 -Ile 120
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=%cd%\DriftApex.uproject" -platform=Win64 -clientconfig=Development -build -skipcook -stage -pak -iostore -archive "-archivedirectory=%cd%\Build\Gra" -unattended -noP4 -utf8output -nodebuginfo || exit /b 1
rem licencje obok gry; plik tworzy Tools\licencje.mjs
copy /y Web\LICENCJE.txt Build\Gra\Windows\ >nul
