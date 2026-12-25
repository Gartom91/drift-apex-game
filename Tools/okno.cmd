@echo off
rem Kompiluje nagrywarke okna gry (Tools\okno.cpp).
setlocal & cd /d "%~dp0.."
if not exist Intermediate\Okno mkdir Intermediate\Okno
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
cl /nologo /std:c++20 /O2 /EHsc /utf-8 /W3 /D_CRT_SECURE_NO_WARNINGS /I"%WindowsSdkDir%Include\%WindowsSDKVersion%cppwinrt" /FoIntermediate\Okno\ /FeIntermediate\Okno\okno.exe Tools\okno.cpp d3d11.lib dxgi.lib windowsapp.lib user32.lib || exit /b 1
