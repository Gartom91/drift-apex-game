@echo off
setlocal & cd /d "%~dp0.."
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist Intermediate\sound mkdir Intermediate\sound
cl /nologo /MP /std:c++20 /O2 /EHsc /utf-8 /W3 /ISource\DriftCore\Public /FoIntermediate\sound\ /FeIntermediate\sound\sound.exe Tools\sound_main.cpp Source\DriftCore\Private\Sound.cpp Source\DriftCore\Private\Car.cpp Source\DriftCore\Private\Chassis.cpp Source\DriftCore\Private\Body.cpp Source\DriftCore\Private\Surfaces.cpp Source\DriftCore\Private\Damage.cpp Source\DriftCore\Private\Data.gen.cpp Source\DriftCore\Private\Track.cpp Source\DriftCore\Private\World.cpp Source\DriftCore\Private\Route.cpp Source\DriftCore\Private\Breeze.cpp Source\DriftCore\Private\Simulation.cpp Source\DriftCore\Private\Firm.cpp Source\DriftCore\Private\Drive.cpp Source\DriftCore\Private\Rivals.cpp Source\DriftCore\Private\Scenery.cpp Source\DriftCore\Private\Dynamics.cpp
