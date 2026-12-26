@echo off
rem Testy UI 0.5.2 (HUD, podpowiedzi pad/klawiatura, lokalizacja, wersja, splash, obrot w garazu, CEF). Nie uruchamia gry ani silnika.
rem   Tools\TestUi052\ui052.cmd            wszystkie pliki, raport w jezyku polskim (spec)
rem   Tools\TestUi052\ui052.cmd hud        tylko pliki pasujace do nazwy (hud, i18n, hints, splash)
rem Wymaga Node 22+. Nieudane testy "todo" nie psuja kodu wyjscia; zwykle porazki tak.
rem Zmienna DRIFT_ROOT wskazuje inne drzewo zrodel (np. kopie do proby z celowo zepsutym kodem).
setlocal & cd /d "%~dp0..\.."
if "%1"=="" (node --test --test-reporter=spec "Tools\TestUi052\*.test.mjs") else (node --test --test-reporter=spec Tools\TestUi052\%1*.test.mjs)
exit /b %errorlevel%
