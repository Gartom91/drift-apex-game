@echo off
rem Uruchamia prototyp w 1920x1200. Dodatkowe parametry: -DriftBot -DriftBench=60 -DriftShots -DriftLevel=0..2 -DriftDamage
setlocal & cd /d "%~dp0.." & call "%~dp0engine.cmd" || exit /b 1
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%cd%\DriftApex.uproject" -game -ResX=1920 -ResY=1200 -fullscreen -log %*
