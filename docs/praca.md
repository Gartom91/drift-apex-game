# Praca nad grą

Polecenia uruchamia się z głównego folderu projektu. Ścieżki do silnika i do danych tras wpisz w `Tools/sciezki.local.sh`:

    SILNIK="/c/Program Files/Epic Games/UE_5.8"
    ORYGINAL="C:/folder/z/danymi/tras"

| Folder | Co w nim jest |
|---|---|
| `Source/DriftCore` | zasady gry i fizyka: zwykły C++ bez zależności od silnika |
| `Source/DriftApex` | gra: auto, kamera, efekty, HUD, menu, zapis |
| `Source/DriftDraw` | rysowanie cząstek przy path tracingu |
| `Source/DriftApexEditor` | import tras, aut i materiałów do silnika |
| `Shaders` | shadery; `Shaders/Mat` tworzy skrypt |
| `Web` | menu |
| `Tools` | generatory tras, miasta, aut i roślin oraz sprawdzenia |

## Uruchomienie

- Z edytora: `Tools\run.cmd`
- Przed pierwszą kompilacją: `node Tools/promienie.mjs "<folder UE_5.8>"`. Skrypt tworzy z zainstalowanego silnika oszczędniejszy shader path tracingu w `Shaders/Gen`. Bez niego gra działa, tylko path tracing jest wolniejszy.
- Shadery na zapas: `bash Tools/skompiluj.sh "<światy>" "M_*"`.
- Wersja bez edytora: `Tools\package.cmd`, potem `Build\Gra\Windows\DriftApex.exe`

Od 0.5.2 gra trzyma wspólny profil wydań w `%LOCALAPPDATA%\DriftApex\Saved\profil.json`. Jeśli go nie ma, gra najpierw sprawdza poprzednie ścieżki zapisu bieżącej instalacji. Potem sprawdza foldery `DRIFT-APEX-*-beta` obok folderu bieżącej paczki, od najwyższego niższego numeru wydania. Kopiuje pierwszy poprawny plik `DriftApex\Saved\profil.json` i zachowuje oryginał. Istniejący profil w `%LOCALAPPDATA%` ma pierwszeństwo. Jeśli gra nie może go odczytać, zachowuje plik, blokuje zapis i pokazuje komunikat w menu głównym.

Próby uruchomione z `-DriftMenu` bez `-UserDir` zapisują osobny plik `Saved\MenuTrials\<identyfikator>\proba.json` dla każdego uruchomienia. Aby zachować ten sam profil między próbami, wskaż ich własny katalog przez `-UserDir=<katalog>` i dodaj `-DriftKeep`. Wtedy gra odczytuje `<katalog>\Saved\proba.json`.

Część skryptów zakłada, że projekt leży w `C:\UE5\DriftApex`.

## Parametry do prób

| Parametr | Co robi |
|---|---|
| `-DriftTrack= -DriftCar= -DriftMode= -DriftLevel=0..2` | od razu trasa, auto, tryb i poziom, bez menu |
| `-DriftMode=endless -DriftTrack=endless_neon -DriftRoad=7` | tryb bez końca: typ mapy (`endless` to jesień z Akiyamy, dalej `endless_neon`, `_alpine`, `_canyon`, `_storm`, `_frost`, `_mud`) i numer drogi; bez numeru próby jadą drogą 1, a menu losuje |
| `-DriftRivals=0..5 -DriftDiff=0..2` | rywale i ich poziom |
| `-DriftQuality=LOW…REALISTIC -DriftUp=quality\|balanced\|perf\|ultra\|native` | jakość i tryb DLSS |
| `-DriftPt`, `-DriftFg=1..3` | path tracing (tylko REALISTIC), generowanie klatek |
| `-DriftBot`, `-DriftAt=2150` | auto jedzie samo, start w podanym miejscu |
| `-DriftParada=300` | ludzie i zwierzęta stoją w szeregu na jezdni w podanym miejscu, co 3 s w innym ruchu |
| `-DriftBoom=4`, `-DriftTellLife` | udawane zderzenie co 4 s przed autem; w dzienniku liczba ludzi, odskoków, kucnięć, ucieczek i spłoszonych zwierząt |
| `-DriftBench=60 -DriftSay=nazwa` | mierzy FPS i zapisuje `Saved/Bench/nazwa.json` |
| `-DriftTour=140` | mierzy FPS w miejscach co 140 m przez całą trasę |
| `-DriftCheck` | sprawdza powrót na drogę klatka po klatce |

## Praca nad projektem

| Polecenie | Co robi |
|---|---|
| `bash Tools/build.sh` | kompiluje kod i pokazuje skrót błędów |
| `bash Tools/proby.sh`, `tempo.sh`, `gora.sh` | czas karty dla ustawień, jazda przy różnych FPS, zdjęcia z kamer z góry; wszystko bez okna, `OKNO=1` je pokazuje |
| `Tools\package.cmd` | buduje wersję bez edytora |
| `Tools\import.cmd "<folder gry>"` | przenosi od nowa dane, tekstury, materiały i siatki z gry |
| `node Tools/shaders.mjs [test]` | tłumaczy materiały gry na shadery silnika; `test` kompiluje wszystkie |
| `bash Tools/mat-all.sh "" ""` | wczytuje materiały wszystkich tras |
| `bash Tools/ue.sh tex -run=DriftImport -Only=tex -Track=<trasa> "-Tex=<nazwa>_*" "-Game=<folder gry>" -nullrhi` | wczytuje od nowa wybrane tekstury; skany 4K i 8K z Poly Haven leżą w `C:/UE5/Pobrane/PolyHaven` (inny folder: `-Hd=`), a które skany ma trasa, mówi tabela `GRUNT` w `Tools/shaders.mjs` |
| `node Tools/menu.mjs "<folder gry>" "<folder z node_modules>"` | składa menu z ekranów gry i `Web/*.js` |
| `bash Tools/cars.sh "<auta>"`, `bash Tools/kabina.sh` | nadwozia i wnętrza aut |
| `bash Tools/trees.sh`, `grass.sh`, `rocks.sh` | drzewa, trawy, głazy (wymagają Blendera 5.3) |
| `node Tools/export-world.mjs "<folder gry>" endless_mud -`, potem `bash Tools/ue.sh imp -run=DriftImport -Only=world -Track=endless_mud "-Game=<folder gry>" -nullrhi` | odcinki jednego typu mapy trybu bez końca (`Tools/bezkonca.mjs`) |
| `Tools\szybko.ps1 -Ile 360` | import i pakowanie na szybkich rdzeniach procesora; Windows trzyma programy bez okna na wolnych |
| `bash Tools/rocketbox.sh` | pobiera darmowe modele i ruch ludzi i zwierząt (ok. 1,7 GB) do `Intermediate/Rocketbox` |
| `python -I Tools/rocketbox_wyciag.py`, `Tools/zwierzeta_wyciag.py` | wyjmują z pobranych plików siatki, kości i ruch |
| `blender -b --factory-startup -P Tools/przechodnie.py -- <część> <ile części>`, to samo z `Tools/zwierzeta.py` | składają postacie: cztery poziomy szczegółowości, arkusz tekstur i ruch zapisany w teksturze |
| `<python Blendera> -I Tools/folk_dax.py`, potem `bash Tools/ue.sh folk -run=DriftImport -Only=folk -AllowCommandletRendering` | wkłada postacie do gry i zapisuje numery ruchów w `DriftFolk.inl`; `-Barwy` zmienia same materiały |
| `bash Tools/teren.sh "<trasy>"`, `bash Tools/domy.sh "<trasy>"` | teren i budynki |

| Sprawdzenie | Co robi |
|---|---|
| `bash Tools/bench.sh <nazwa> <sekundy> <rozgrzewka> [parametry]` | pomiar FPS |
| `bash Tools/trasy-fps.sh <przedrostek> "<trasy>" <sekundy> [parametry]` | to samo na wielu trasach |
| `bash Tools/shots.sh`, `rec.sh`, `try.sh` | zdjęcia, nagranie klatka po klatce, próby ustawień |
| `bash Tools/menu-try.sh <nazwa> "<sekundy:polecenie\|…>"` | menu i jazda bez rąk, także z udawanym padem (`pad Gamepad_LeftX -0.6`) |
| `bash Tools/przelacznik.sh <nazwa> <stoi\|jazda> "<trasy>"` | włączanie i wyłączanie path tracingu w trasie, ze zdjęciami i pomiarem FPS |
| `python -X utf8 Tools/przyciecia.py <dziennik> [ms]` | przycięcia widoczne dla gracza, bez tych pod planszą i od zdjęć |
| `python Tools/porownaj-zdjecia.py <arkusz.jpg> <kolumny> <zdjęcia…>` | arkusz zdjęć i różnica między nimi (wymaga ffmpeg i numpy, np. z Pythona Blendera) |
| `bash Tools/zimna.sh <nazwa> <trasa>` | pierwszy przejazd bez shaderów w pamięci sterownika; `PROBA="…"` podmienia jego przebieg |
| `Tools\compare.cmd` | porównuje fizykę z oryginałem poza silnikiem |
| `-run=DriftCompare` | to samo wewnątrz silnika, wynik w `Saved/Compare/raport.md` |
| `Tools\petla.cmd` | sprawdza drogi trybu bez końca; wynik daje `Intermediate/Petla/petla.exe` |
| `bash Tools/laczenia.sh "<trasy>" <numer drogi>` | zdjęcia miejsc, w których łączą się odcinki |
| `Tools\zderzenia.cmd` | testy zderzeniowe, nawierzchnie i rywale; wynik daje `Intermediate/Zderzenia/zderzenia.exe` |
| `bash Tools/ue.sh check -run=DriftImport -Only=check -AllowCommandletRendering` | kompiluje i sprawdza wszystkie materiały |

## Ludzie i zwierzęta

- Każda postać to zwykła siatka z czterema poziomami szczegółowości. Ruch leży w teksturze: wiersz to klatka, trzy punkty to macierz jednej kości. Kości liczy więc karta (`FolkSkin` w `Shaders/Life.ush`), a procesor podaje tylko numer klatki.
- Zachowanie jest w `Source/DriftApex/DriftLife.cpp`. Uderzenia trafiają do `Life.Bangs` z `DriftCar.cpp`; im mocniejsze, tym dalej je słychać.
- Silnik domyślnie pokazuje instancje w promieniach bez ruchu. Dlatego `Config/DefaultEngine.ini` ustawia `EvaluateWPO=-1` i `SimulationCount=24`. Bez tego ludzie i zwierzęta stoją przy path tracingu w bezruchu. `DriftQuality.cpp` zmniejsza wtedy też `CullAngle` z 2 do 1 stopnia, bo przy domyślnym ludzie znikali w promieniach od ok. 100 m.
- Autorzy i licencje modeli są w `Tools/licencje-postaci.txt`. Modele CC BY wymagają podania autora, więc ten plik trafia do `Web/LICENCJE.txt` obok gry.

## Na co uważać

- Spakowana gra nie zgłasza błędów kontrolnych silnika (`ensure`), bo ich raport zatrzymywał obraz na kilka sekund. Przy szukaniu przyczyn uruchamiaj ją z `-DriftEnsure`.
- Próby bez okna Windows uważa za pracę w tle i daje im słabe rdzenie, gdy na wierzchu jest okno innego programu. Spakowana gra się przed tym broni, `-DriftEco` to wyłącza. Inne narzędzia i budowanie są wtedy wolniejsze, a pomiary procesora niepewne.
- Plików w `Shaders/Mat` nie zmienia się ręcznie, tworzy je `Tools/shaders.mjs`. Własne shadery leżą wprost w `Shaders`.
- Zmianę materiału ogląda się najszybciej bez pakowania: `bash Tools/try.sh <nazwa> <metr trasy> "drift.Eye <s;bok;wysokość;s celu;bok celu;wysokość celu;kąt>|…" -DriftTrack=<trasa> -DriftPt`. Pierwsze uruchomienie po zmianie kompiluje shadery ok. 1–2 minut, a pełna paczka to 15–40 minut.
- Zmiana w `Shaders/Dax.ush` kompiluje od nowa wszystkie materiały. Nawierzchnie mają własne pliki: `Podloze.ush`, `CoverGround.ush`, `CoverMud.ush`, `CoverSnow.ush`.
- Po `-Only=trees` trzeba uruchomić `-Only=join`, a potem `-Only=zgory` (drzewa `*_cut`, widok z góry) i `-Only=promienie` (drzewa `*_pt`, path tracing w każdej kamerze). Gęstość koron z path tracingiem ustala `Tris` w `UDriftImportCommandlet::Trees`; na próbę: `bash Tools/ue.sh promienie -run=DriftImport -Only=promienie "-Tree=fir_*" -Tris=2 -nullrhi` podwaja liczbę trójkątów.
- `r.RayTracing.Nanite.Mode 2` zawiesza kartę graficzną.
- Pomiar FPS ma sens dopiero po skompilowaniu shaderów. Gra czeka na to na ekranie ładowania.
- Generowanie klatek włącza się od następnego uruchomienia gry. Wybór jest w `Saved\klatki.txt`.
- Wtyczki NVIDII w `DriftApex.uproject` nie mogą mieć `"Optional": true`: wersja bez edytora po cichu je wtedy pomija i zamiast DLSS działa TSR. Komputer bez tych wtyczek wymaga usunięcia pięciu wpisów z tego pliku.
- Czy DLSS naprawdę działa, pokazuje `python Tools/gpu.py <nazwa> .3` po próbie z `-DriftGpu=8`: ma być `FDLSSSceneViewFamilyUpscaler`, a nie `TemporalSuperResolution`.
