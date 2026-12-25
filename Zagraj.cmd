@echo off
rem Uruchamia gre prosto z projektu, bez pakowania. Pierwsze wczytanie trwa dluzej.
setlocal & cd /d "%~dp0" & call Tools\engine.cmd || (pause & exit /b 1)
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%cd%\DriftApex.uproject" -game -fullscreen -ResX=1920 -ResY=1200 -nosplash
