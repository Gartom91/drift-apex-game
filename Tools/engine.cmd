@echo off
rem Ustawia UE na folder Unreal Engine 5.8: instalacja dla konta (HKCU) albo dla calego komputera (HKLM).
set "UE="
for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.8" /v InstalledDirectory 2^>nul ^| %SystemRoot%\System32\findstr.exe InstalledDirectory') do set "UE=%%b"
for /f "tokens=2,*" %%a in ('reg query "HKCU\SOFTWARE\Epic Games\Unreal Engine\Builds" /v 5.8 2^>nul ^| %SystemRoot%\System32\findstr.exe REG_SZ') do set "UE=%%b"
if not defined UE (echo Nie znaleziono Unreal Engine 5.8 & exit /b 1)
if "%UE:~-1%"=="\" set "UE=%UE:~0,-1%"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" (echo Niepelna instalacja: %UE% & exit /b 1)
rem Gdy pamiec podreczna silnika lezy na innym dysku za skrotem katalogu, serwer Zen nie umie przez skrot zakladac folderow (blad 500 przy pakowaniu). Dostaje wiec prawdziwa sciezke.
for /f "usebackq delims=" %%a in (`powershell -NoProfile -Command "$i = Get-Item -Force (Join-Path $env:LOCALAPPDATA 'UnrealEngine\Common\Zen') -ErrorAction SilentlyContinue; if ($i.LinkType) { Join-Path @($i.Target)[0] 'Data' }"`) do set "UE-ZenDataPath=%%a"
