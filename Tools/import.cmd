@echo off
rem Pelny import: dane z oryginalnej gry, a potem zasoby silnika. import.cmd "<folder gry>" [tylko: tex,mat,sky,check,world,car]
setlocal & cd /d "%~dp0.."
if "%~1"=="" (echo Podaj folder oryginalnej gry & exit /b 1)
call "%~dp0engine.cmd" || exit /b 1
if "%~2"=="" ( node Tools\export-textures.mjs "%~1" && node Tools\shaders.mjs && node Tools\export-world.mjs "%~1" || exit /b 1 )
set "ONLY=%~2" & if "%~2"=="" set "ONLY=tex,mat,sky,car,world,check"
set "ED="%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%cd%\DriftApex.uproject" -run=DriftImport "-Game=%~1" -unattended -nopause -nosplash"
rem Tools\import.sh robi to samo, ale siatki trasy buduje w 4 procesach naraz
%ED% "-Only=%ONLY%" -AllowCommandletRendering
