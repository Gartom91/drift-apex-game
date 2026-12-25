@echo off
rem Samodzielna gra (bez edytora) w Build\Gra albo w folderze podanym jako parametr: package.cmd Nowa
setlocal & cd /d "%~dp0.." & call "%~dp0engine.cmd" || exit /b 1
set "DO=Gra" & if not "%1"=="" set "DO=%1"
start "" /b powershell -NoProfile -ExecutionPolicy Bypass -File Tools\szybko.ps1 -Ile 120
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=%cd%\DriftApex.uproject" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -archive "-archivedirectory=%cd%\Build\%DO%" -unattended -noP4 -utf8output -nodebuginfo || exit /b 1
rem licencje obok gry; plik tworzy Tools\licencje.mjs
copy /y Web\LICENCJE.txt Build\%DO%\Windows\ >nul
