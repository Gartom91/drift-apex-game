# Testy przełączania path tracingu w trakcie jazdy

`node --test --test-reporter=spec "Tools/TestPt060/*.test.mjs"` (Node 22+, MSVC Build Tools; inna ścieżka: `VCVARS`). Bez UE i GPU.

- `pt-render.test.mjs` wycina prawdziwe funkcje z `DriftMenu.cpp`, bierze cały `DriftQuality.cpp` i kompiluje je z atrapami (`stubs.h`, `menu_stub.h`). Scenariusze są w `cases.cpp`: plansza, rozgrzewka nowego trybu, limity czasu, powrót po błędzie, pauza, restart, wyjście i zapis. `DRIFT_ROOT` wskazuje inne drzewo źródeł.
- `strona.test.mjs` uruchamia zbudowaną stronę menu (`Content/Web/menu.html`): DLAA i DLSS razem z path tracingiem, wyłączony ray tracing, stare zapisy, komunikat po przerwanym przełączaniu. Po zmianie w `Web` najpierw trzeba ją przebudować (`node Tools/menu.mjs <folder oryginalnej gry>`). `DRIFT_BUNDLE` podstawia inną paczkę.

Poza zasięgiem: prawdziwe fence'y GPU, kompilacja PSO, Slate/CEF, `FDriftRenderChange`, `ADriftGameMode::UpdateTrackRenderMode`, `ADriftCar::WarmUp`. To wymaga próby w grze: `Tools/przelacznik.sh` przełącza tryb na postoju albo w jeździe, `Tools/przyciecia.py` wypisuje z dziennika przycięcia widoczne dla gracza, a `Tools/porownaj-zdjecia.py` porównuje kadry.
