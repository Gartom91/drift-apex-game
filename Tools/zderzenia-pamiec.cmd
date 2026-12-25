@echo off
rem Kompiluje probe zderzen i jazdy (Tools\zderzenia_main.cpp).
setlocal & cd /d "%~dp0.."
if not exist Intermediate\ZderzeniaA mkdir Intermediate\ZderzeniaA
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
cl /nologo /MP /std:c++20 /DDRIFT_SLAD /O2 /Zi /fsanitize=address /fp:precise /EHsc /utf-8 /W3 /ISource\DriftCore\Public /FoIntermediate\ZderzeniaA\ /FeIntermediate\ZderzeniaA\zderzenia.exe Tools\zderzenia_main.cpp Source\DriftCore\Private\Car.cpp Source\DriftCore\Private\Chassis.cpp Source\DriftCore\Private\Body.cpp Source\DriftCore\Private\Surfaces.cpp Source\DriftCore\Private\Damage.cpp Source\DriftCore\Private\Data.gen.cpp Source\DriftCore\Private\Track.cpp Source\DriftCore\Private\World.cpp Source\DriftCore\Private\Route.cpp Source\DriftCore\Private\Breeze.cpp Source\DriftCore\Private\Simulation.cpp Source\DriftCore\Private\Firm.cpp Source\DriftCore\Private\Drive.cpp Source\DriftCore\Private\Rivals.cpp Source\DriftCore\Private\Scenery.cpp Source\DriftCore\Private\Dynamics.cpp || exit /b 1 && copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" Intermediate\ZderzeniaA\ >nul
