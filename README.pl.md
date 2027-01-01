# DRIFT // APEX

**Drift z lat 90. na sterydach. Ręczny, kontra, gaz i jeszcze jeden przejazd.**

[English version](README.md)

![Neon District nocą](docs/neon.jpg)

Darmowa gra o drifcie na Windows, zbudowana na Unreal Engine 5.8. Własna fizyka jazdy 240 Hz, siedem tras i losowana droga bez końca, osiem aut, dziesięć grup części do tuningu i siedem kamer.

| | |
|---|---|
| ![Akiyama Pass](docs/akiyama.jpg) | ![Alpine Reverse](docs/alpine.jpg) |
| ![Red Canyon](docs/canyon.jpg) | ![Tsuyu Road](docs/storm.jpg) |
| ![Frostbite Pass](docs/frost.jpg) | ![Mud Valley](docs/mud.jpg) |

## Pobieranie

**[DRIFT // APEX 0.6.0 beta](https://github.com/Gartom91/drift-apex-game/releases/latest)**, za darmo, na 64-bitowy Windows 10 i 11.

Gra to ok. 11,8 GB do pobrania i 13 GB na dysku, dlatego jest podzielona na siedem plików ZIP.

1. Pobierz wszystkie siedem części.
2. Rozpakuj każdą do tego samego folderu. W każdym pliku ZIP jest ten sam folder `DRIFT-APEX-0.6.0-beta`, a Windows połączy ich zawartość.
3. Uruchom `DriftApex.exe`.

Nie ma instalatora. Program nie jest podpisany, więc Windows może pokazać ostrzeżenie przy pierwszym uruchomieniu. Gra przygotowuje shadery dla karty graficznej, dlatego pierwszy start trwa na komputerze testowym ok. minuty, a na wolniejszych procesorach dłużej. Pierwsze wczytanie każdej trasy też jest wolniejsze niż następne.

**To wersja beta.** Była sprawdzana na jednym komputerze: GeForce RTX 5070 Laptop (8 GB), 64 GB pamięci, Windows 11. Na innych kartach nie była testowana. Znane braki opisuje [docs/port-ue5.md](docs/port-ue5.md).

### Przenoszenie profilu do 0.6.0

Przy aktualizacji do 0.6.0 rozpakuj nowy folder obok `DRIFT-APEX-0.5.2-beta`. Przy pierwszym uruchomieniu gra kopiuje pierwszy poprawny plik `DriftApex\Saved\profil.json`. Sprawdza bieżącą instalację, a potem sąsiednie foldery starszych bet od najwyższego numeru wersji. Oryginał zostaje w swoim folderze. Jeśli plik `%LOCALAPPDATA%\DriftApex\Saved\profil.json` już istnieje, ma pierwszeństwo.

Jeśli rozpakujesz 0.6.0 w innym miejscu, przed pierwszym uruchomieniem możesz skopiować starą wersję pliku `DriftApex\Saved\profil.json` do `%LOCALAPPDATA%\DriftApex\Saved\`, o ile folder docelowy nie zawiera jeszcze profilu.

## Trasy

| Trasa | Nawierzchnia | Długość | Zakręty |
|---|---|---|---|
| Akiyama Pass | suchy asfalt, jesienny zachód słońca | 4,3 km | 38 |
| Neon District | mokra ulica nocą, dwa tunele | 3,5 km | 35 |
| Alpine Reverse | górska droga w porannej mgle | 5,3 km | 48 |
| Red Canyon | gorący asfalt, długie szybkie łuki | 4,7 km | 30 |
| Tsuyu Road | leśna droga w letniej ulewie | 4,0 km | 38 |
| Frostbite Pass | ubity śnieg i lód | 3,8 km | 25 |
| Mud Valley | odcinek rajdowy, głębokie koleiny | 3,6 km | 26 |
| Endless Drift | jeden z siedmiu typów powyżej, ułożony losowo przy każdym starcie | ∞ | ∞ |

Mokry asfalt, kałuże, śnieg, lód, błoto i pobocze trzymają inaczej. Koła żłobią koleiny, roznoszą błoto, śnieg i wodę na następną nawierzchnię, a trawa i drzewa reagują na auto.

## Tryby i poziomy trudności

Free Drift, Drift Attack, Time Attack, wyścigi z rywalami, Endless Drift oraz kariera z 25 wydarzeniami.

- **Łatwy**: asysta driftu, spokojni rywale.
- **Średni**: bez asysty. Kontra i gaz należą do Ciebie.
- **Trudny**: nadmiar gazu obraca auto. Szybsi rywale, większe nagrody.

Zderzenia zostawiają ślady: karoseria się gnie, lampy pękają, części odpadają, a mocno uszkodzone auto gorzej jeździ. Rywali dotyczą te same zasady: można ich obrócić i wypchnąć z drogi. Klawisz R przywraca auto na drogę, ale kosztuje czas i niezaliczone punkty.

## Sterowanie

| Działanie | Klawiatura | Pad |
|---|---|---|
| Gaz | W / ↑ | RT, analogowo |
| Hamulec, cofanie | S / ↓ | LT, analogowo |
| Skręt | A D / ← → | lewa gałka |
| Hamulec ręczny | Spacja | A albo B |
| Bieg w dół / w górę | Shift lub Q / Ctrl lub E | LB / RB |
| Powrót na drogę | R | X |
| Kamera | C | Y |
| Poziom asysty | V | View |
| Pauza | Esc | Menu |
| Restart, licznik FPS, pełny ekran | Backspace, F, F11 | |

Pierwszy drift: rozpędź się do 60 km/h, skręć, na moment zaciągnij ręczny i trzymaj gaz. Więcej gazu to większy kąt, a skręt na zewnątrz zakrętu prostuje auto.

## Grafika

Pięć presetów: LOW, MEDIUM, HIGH, ULTRA i REALISTIC. REALISTIC pozwala włączyć **path tracing** liczony na sprzętowych rdzeniach ray tracingu. Na kartach GeForce RTX działają NVIDIA DLSS, DLAA i DLSS Frame Generation.

Średni FPS z czterech sekund jazdy z kamerą za autem, GeForce RTX 5070 Laptop (8 GB), 1920×1200, preset REALISTIC, DLSS JAKOŚĆ, bez generowania klatek:

| Trasa | Z path tracingiem | Bez path tracingu |
|---|---|---|
| Akiyama Pass | 62 | 93 |
| Neon District | 58 | 90 |
| Alpine Reverse | 61 | 82 |
| Red Canyon | 79 | 96 |
| Tsuyu Road | 58 | 82 |
| Frostbite Pass | 62 | 82 |
| Mud Valley | 69 | 81 |
| Endless Drift | 55 | 78 |

Inne kamery kosztują z path tracingiem więcej: w kabinie jest 53–60 FPS, a w widoku z góry na Neon District 46 FPS. Z DLSS Frame Generation w trybie AUTO i ekranem 165 Hz Neon District pokazuje ok. 160 klatek na sekundę z path tracingiem i 165 bez niego. Path tracing można włączać i wyłączać w czasie jazdy, obraz zatrzymuje się wtedy na ok. 1–3 s.

## Języki

English, Polski, Deutsch, Français, Español, Italiano, Português (Brasil), Українська, Русский, Türkçe, 日本語, 简体中文, 한국어.

## Praca nad grą

Opis poleceń jest w [docs/praca.md](docs/praca.md), a przebieg przenosin z poprzedniego silnika, pomiary i znane braki w [docs/port-ue5.md](docs/port-ue5.md).

W repozytorium są kod, shadery i skrypty, które tworzą trasy, auta i tekstury. Gotowych plików silnika (ok. 8 GB) tu nie ma: powstają ze skryptów. Potrzebne są Unreal Engine 5.8, Visual Studio 2022 lub 2026 z narzędziami MSVC 14.44, Node 22 i Blender 5.3, a do DLSS wtyczka NVIDIA pobrana osobno do folderu `Plugins`.

Kształt tras i część tekstur skrypty czytają z danych wcześniejszego prototypu gry, którego nie ma w tym repozytorium. Bez nich da się czytać i zmieniać kod, ale nie da się odtworzyć wszystkich zasobów od zera.

## Zasoby i licencje

Tekstury, skanowane modele i nieba HDR: [Poly Haven](https://polyhaven.com), CC0. Ludzie: Microsoft Rocketbox, MIT, a część odruchów z bazy nagrań ruchu CMU (mocap.cs.cmu.edu). Zwierzęta: Microsoft Rocketbox i Quaternius oraz modele, których autorami są Alexei Ostapenko, FourthGreen, PixelMannen, tomkranis, AsoboStudio i scurest, CC BY 4.0 lub CC0, po przeróbkach. Silnik: Unreal Engine 5, Epic Games. Kroje pisma: Saira Condensed i Barlow Condensed, SIL Open Font License 1.1. Wersja na Windows zawiera biblioteki NVIDIA DLSS, rozpowszechniane na licencji NVIDIA RTX SDKs License. NVIDIA i DLSS są znakami towarowymi NVIDIA Corporation. Unreal jest znakiem towarowym Epic Games, Inc. w Stanach Zjednoczonych i innych krajach. Pełne teksty licencji są w pliku `LICENCJE.txt` obok gry.

Wszystkie auta, marki i miejsca w grze są zmyślone.
