@echo off
rem Kompiluje rdzen w C++ i porownuje go z nagraniem oryginalnej gry.
setlocal & cd /d "%~dp0.."
if not exist Intermediate\Compare mkdir Intermediate\Compare
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /MP /std:c++20 /O2 /fp:precise /EHsc /utf-8 /W3 /ISource\DriftCore\Public /FoIntermediate\Compare\ /FeIntermediate\Compare\compare.exe Tools\compare_main.cpp Source\DriftCore\Private\Car.cpp Source\DriftCore\Private\Chassis.cpp Source\DriftCore\Private\Body.cpp Source\DriftCore\Private\Surfaces.cpp Source\DriftCore\Private\Damage.cpp Source\DriftCore\Private\Data.gen.cpp Source\DriftCore\Private\Track.cpp Source\DriftCore\Private\World.cpp Source\DriftCore\Private\Route.cpp Source\DriftCore\Private\Breeze.cpp Source\DriftCore\Private\Simulation.cpp Source\DriftCore\Private\Firm.cpp Source\DriftCore\Private\Drive.cpp Source\DriftCore\Private\Rivals.cpp Source\DriftCore\Private\Scenery.cpp Source\DriftCore\Private\Dynamics.cpp Source\DriftCore\Private\Compare.cpp || exit /b 1
if "%1"=="build" exit /b 0
Intermediate\Compare\compare.exe Tools\reference.bin Intermediate\Compare\raport.md
