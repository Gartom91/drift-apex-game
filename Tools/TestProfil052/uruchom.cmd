@echo off
rem Testy profilu 0.5.2 (bez silnika UE, bez pakowania). Wymaga Node 22+. Uruchamiaj z dowolnego folderu.
node --test --test-reporter=spec "%~dp0*.test.mjs"
