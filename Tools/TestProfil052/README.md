# Testy profilu 0.5.2 (poza silnikiem)

`Tools\TestProfil052\uruchom.cmd` albo `node --test --test-reporter=spec "Tools/TestProfil052/*.test.mjs"` (Node 22+).

| Plik | Co sprawdza |
|---|---|
| `profil-przeplyw.test.mjs` | prawdziwy kod menu z `Content/Web/menu.html` + model silnika: nagroda raz na mecie, wyjście/restart przed ekranem wyników, zapis natychmiastowy, free po restarcie, rekordy, błąd zapisu, uszkodzony JSON, migracja |
| `profil-zapis.test.mjs` | model `Save`/`LoadProfile`/`IsProfile` z `DriftMenu.cpp` na prawdziwych plikach: atomowość, stary plik przy awarii, nowszy zapis, migracja z przenośnego zapisu i ze starszych paczek ZIP (wybór wersji, wadliwe pliki, priorytet bieżącego), izolacja prób (`MenuTrials/<guid>`), odświeżenie po przeładowaniu, retry, 60 losowych przebiegów „brak utraty danych” |
| `profil-wyjscie.test.mjs` | kontrakt wyjścia `DA.leave(request,exit,live)` / `LeaveSaved(request,json)` / `CancelLeave(request)` / `DA.leaveCancelled(request)`: timeout 2,5 s czasu aktywnego (długa klatka liczy się najwyżej 0,25 s), niezależne stare odpowiedzi, pytanie natywne domyślnie „Nie”, przeładowanie strony, widoczność ostrzeżeń w prawdziwym `Web/screens.js` |
| `profil-kontrakt.test.mjs` | tekstowe sprawdzenie źródeł C++/JS: model nadal zgadza się z kodem (mutex, `Leave`/`LeaveSaved`/`CancelLeave`, `MB_DEFBUTTON2`, migracja ZIP, `textContent` w ostrzeżeniach), `DA.*` ↔ `UFUNCTION`, świeżość paczki menu, wersja 0.5.2 |
| `harness.mjs`, `profile-model.mjs` | atrapa DOM/zegara, model silnika, model zapisu |

Ograniczenie: C++ (`Save`, `LoadProfile`, `Leave`, `LeaveSaved`) nie jest tu kompilowany ani uruchamiany. Testuje go model w JS oraz kontrakt tekstowy. Zmiana logiki w `DriftMenu.cpp` wymaga zmiany `profile-model.mjs`.
`DRIFT_BUNDLE=<plik>` podstawia inną paczkę menu (do sprawdzania, czy testy wykrywają celowe błędy).
