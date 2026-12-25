@echo off
rem Wersja do wydania w Build\Wydanie: zasoby z ostatniego pelnego pakowania, biblioteki Microsoftu obok programu.
setlocal & cd /d "%~dp0.." & call "%~dp0engine.cmd" || exit /b 1
start "" /b powershell -NoProfile -ExecutionPolicy Bypass -File Tools\szybko.ps1 -Ile 120
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=%cd%\DriftApex.uproject" -platform=Win64 -clientconfig=Development -build -skipcook -stage -pak -iostore -prereqs "-applocaldirectory=%UE%\Engine\Binaries\ThirdParty\AppLocalDependencies" -archive "-archivedirectory=%cd%\Build\Wydanie" -unattended -noP4 -utf8output -nodebuginfo || exit /b 1
copy /y Web\LICENCJE.txt Build\Wydanie\Windows\ >nul
python -I Tools\bez-nazwy.py Build\Wydanie\Windows\DriftApex\Binaries\Win64\DriftApex.exe || exit /b 1
python -I Tools\bez-nazwy.py Build\Wydanie\Windows\DriftApex.exe || exit /b 1
rem potem: python -I Tools\czesci.py Build\Wydanie\Windows Build\Czesci DRIFT-APEX-0.5-beta
