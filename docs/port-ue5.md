# DRIFT // APEX na Unreal Engine 5

Stan na 26.12.2026, wydanie 0.5.1 beta. Wzorcem była wcześniejsza wersja gry na innym silniku (1.1.1), w tekście: oryginał.

Cel: obraz na poziomie Forza Horizon 6 i co najmniej 60 FPS w 1920×1200 na laptopowej RTX 5070 (8 GB VRAM). Polecenia i narzędzia opisuje [praca.md](praca.md).

Nowsze wyniki, od 0.6.0, są w [planie rozwoju](plan-rozwoju.md). Skala JAKOŚĆ z path tracingiem wynosi od 0.6.0 66,7%, a nie 60% jak w opisach poniżej.

## Ustalenia

| Sprawa | Decyzja | Powód |
|---|---|---|
| Wersja silnika | UE 5.8 | Do 5.9 NVIDIA ma na razie tylko wtyczkę DLSS w wersji beta, nieprzeznaczoną do wydawania gier |
| DLSS | Od razu, wtyczka NVIDIA do UE 5.8 | Prototyp ma dać się porównać z grą, która też używa DLSS |
| Język | C++ | Fizyka działa w stałym kroku 240 Hz i musi liczyć to samo co oryginał |

## Jak to jest zbudowane

Zasady gry są w module `DriftCore`: zwykłym C++ bez zależności od silnika. Dzięki temu można go porównać z oryginałem bez uruchamiania UE. Dane aut, poziomów i tras nie są przepisywane ręcznie: skrypt czyta je z kodu gry i tworzy plik C++, więc zmiana w oryginale przenosi się jednym poleceniem.

| Oryginał | W UE5 |
|---|---|
| Własny path tracing, sondy, odbicia planarne | Lumen ze sprzętowym ray tracingiem, a przy jakości REALISTIC path tracing silnika z DLSS Ray Reconstruction |
| Ręczne poziomy szczegółowości i wycinanie obiektów | Nanite i Virtual Shadow Maps |
| Własne mostkowanie DLSS | Wtyczki NVIDIA: Super Resolution, Ray Reconstruction, Frame Generation |
| Materiały w GLSL | Te same materiały przetłumaczone skryptem na HLSL, z dopisanymi szczegółami |
| Drzewa, trawa, głazy, auta i budynki z kodu | Nowe modele z własnych skryptów (Blender), w tych samych miejscach co w oryginale |
| Wgniecenia i pęknięcia w shaderze | Odkształcenie siatki i maski uszkodzeń sterowane stanem z `DriftCore` |
| Dym, iskry, liście, deszcz | Własne cząstki: ruch w `DriftCore`, rysowanie w silniku |
| Dźwięk Web Audio | Ten sam kod dźwięku przeniesiony do C++ |
| Interfejs HTML | Menu to te same ekrany HTML w oknie gry, HUD rysuje silnik |

Fizyka Chaos nie bierze udziału w grze.

## Poprawki z 1.1.1, które muszą przejść do nowej wersji

Oba błędy polegały na tym, że stan był dobry, a ekran pokazywał coś innego. W UE5 sprawdzany był więc obraz, nie tylko dane.

**Uszkodzone części aut w menu**
- Nowe auto ma całe lampy, szyby i wszystkie części w menu, garażu, sklepie i na starcie, także przy wyłączonych uszkodzeniach. To samo dotyczy aut rywali i aut zaparkowanych.
- Po naprawie auto znów jest całe.
- Błoto i kurz z ostatniego przejazdu nie zostają na aucie w garażu.
- Przyczyną była ukryta wartość domyślna parametru w shaderze. W UE5 każdy parametr materiału uszkodzeń ma jawnie wpisane zero.

**Przywracanie auta po wypadnięciu z trasy**
- Auto stoi równolegle do toru, z pochyleniem i przechyłem drogi już w pierwszej klatce.
- Kierownica jest na wprost, auto stoi, części są podreperowane.
- Miejsce powrotu to 4 m przed punktem wypadnięcia, z ominięciem rywali.
- W czasie powrotu (2 s) nie przybywa punktów, a trwający drift przepada.
- To samo dotyczy restartu z pobocza.

## Porównanie fizyki z oryginałem

Porównanie dotyczy modelu przeniesionego jeden do jednego. Gra używa rozszerzonej wersji, opisanej w następnej części.

Oryginał i C++ dostały te same wejścia co 1/240 s: 192 przejazdy, 8 aut, 3 poziomy, 4 nawierzchnie. Biegi zgadzają się w każdym kroku.

| KAZE S13X, seryjny, poziom ŚREDNI | Oryginał | C++ |
|---|---|---|
| 0–100 km/h | 4,708 s | 4,708 s |
| Droga hamowania 100–0 km/h | 43,25 m | 43,25 m |
| Promień skrętu przy 50 km/h | 17,83 m | 17,83 m |
| Promień skrętu przy 80 km/h | 45,85 m | 45,85 m |
| Utrzymanie driftu na suchym | 5,80 s | 5,80 s |
| Średni kąt driftu | 36,2° | 36,2° |

- Największa różnica położenia auta: 0,000000000003 m.
- Przebieg wszystkich 8 tras jest zgodny. Bariery sprawdziłem na 6 trasach, bez NEON DISTRICT i ENDLESS DRIFT, i też są zgodne.
- 86 wypadnięć i powrotów na drogę oraz 480 uderzeń: zgodne.
- Cała Akiyama z botem: 2 z 4 przejazdów identyczne do końca. W 2 pozostałych czas różni się o 0,05 s i 5,7 s. Bot wzmacnia błędy zaokrągleń na ostatnich miejscach po przecinku. Oryginał z takim samym szumem rozjeżdża się sam ze sobą w 8 z 8 prób, a czasy C++ mieszczą się w jego rozrzucie.

To samo porównanie działa osobno i wewnątrz UE 5.8.4. Oba wyniki są takie same.

Powrót na drogę sprawdziłem też na narysowanym aucie, nie tylko na danych. 9 prób w różnych miejscach i na wszystkich poziomach: przed powrotem auto stało na poboczu, obrócone o 69°, po powrocie odchyłka od kierunku i pochylenia drogi wynosi 0,000° już od pierwszej klatki.

## Nowa fizyka w wersji UE5

Od 2026-12-24 jazda i zderzenia w wersji UE5 celowo różnią się od oryginału. Model z oryginału został w kodzie i nadal przechodzi porównanie, ale gra używa pełnej bryły auta: sześć stopni swobody, zawieszenie na każdym kole, strefa zgniotu, dachowanie. Tej samej bryły używają rywale.

Wartości ustawione są według testów zderzeniowych. Próby: `Intermediate/Zderzenia/zderzenia.exe Content/Drift testy`.

| Próba | W rzeczywistości | W grze |
| --- | --- | --- |
| Stalowa banda, 97 km/h pod 26° ([TTI 420020-5](https://rosap.ntl.bts.gov/view/dot/20255/dot_20255_DS1.pdf)) | równolegle po 0,33 s przy 60 km/h, wyjazd 47 km/h pod 15°, obrót 49°, ugięcie 0,73 m, przechył 16° | po 0,31 s przy 63–66 km/h, wyjazd 58–62 km/h pod 1–2°, obrót 49–54°, ugięcie 0,72 m, przechył 5° |
| Betonowa zapora, 98 km/h pod 26° ([MwRSF 2214NJ-1](https://mwrsf.unl.edu/researchhub/files/Report146/TRP-03-177-06.pdf)) | po 0,15 s 79 km/h, wyjazd 79 km/h pod 7°, przechył 7–11° | po 0,13 s 83 km/h, wyjazd 78 km/h, przechył 9° |
| Drzewo, trafienie z boku przodu, ok. 71 km/h ([AAFS 2007 C11](https://www.aafs.org/sites/default/files/media/documents/AAFS-2007-C11.pdf)) | obrót wokół drzewa i dachowanie, 15 m | obrót 72°, bez dachowania, 2,6 m |
| Bokiem w krawężnik | dachowanie możliwe od ok. 25–35 km/h | 35 km/h przechył 28°, przy 60 km/h dachuje |

Odbicie od przeszkody maleje z prędkością według [SAE 931842](https://saemobilus.sae.org/papers/vehicle-restitution-response-low-velocity-collisions-931842). Słabiej od rzeczywistości wypadają jeszcze: kąt odbicia i przechył przy stalowej bandzie oraz dachowanie po trafieniu w drzewo.

### Prowadzenie i zderzenia po próbie z 25 grudnia

- Auto samo zwalniało w zakrętach, bo ukryta pomoc przymykała gaz przy skręconych kołach. Pomocy już nie ma: gaz działa tak, jak go naciska gracz. Na suchym w 2. i 3. biegu tył trzyma, na mokrym w 2. biegu zrywa się po ok. 1,3 s pełnego gazu. Widoczna kontrola trakcji na poziomie ŁATWY została.
- Zderzenie liczyło się czasem w punkcie odległym o setki metrów od auta. Działo się tak, gdy przechylone auto prawie nie dotykało przedmiotu na jego wysokości, a skutkiem był nagły skok prędkości i pozycji. `BiteOf` odrzuca teraz takie zetknięcia.
- Wypychanie auta z bandy, muru i betonowego klocka jest rozłożone na klatki. W ok. 17 tys. najechań bokiem na siedmiu trasach (`Tools/bokiem.sh`) przeskoki spadły z 10–50% prób do 5–8%, zwykle po kilka centymetrów. Przy betonowych klockach zostały w 35% prób, do 16 cm. Głębiej niż 30 cm w barierze auto było 51 razy, prawie zawsze przy 100–150 km/h.
- Płotki, pachołki, opony i inne przedmioty reagują przy każdej prędkości; wcześniej dopiero od ok. 4 km/h. `Tools/wolno.sh` wjeżdża w każdy rodzaj przedmiotu z prędkością od 1,5 do 50 km/h. Zostają pojedyncze przypadki w stosach drewna i w zaułkach Neon District, 11–24 m od drogi.
- Obrót o ponad 100° albo jazda tyłem przerywa drift i kasuje jego punkty. Głęboki drift do ok. 70° liczy się jak dotąd.
- Kierownica i kierowca są po lewej stronie we wszystkich ośmiu autach (`Tools/lewa.mjs` zmienia dane przy eksporcie, źródła oryginału zostają bez zmian).

### Rywale

- Mają te same bandy, drzewa, pobocze, wiatr i kałuże co gracz. Po wypadnięciu z drogi, dachowaniu albo zaklinowaniu wracają na trasę po chwili.
- Trafionego rywala da się obrócić i wyrzucić z drogi (`zderzenia.exe Content/Drift taran <trasa>`). Uderzenie w bok za środkiem przy 100 km/h pod 30° obraca go w 95–100% prób, a z drogi wypada wtedy w 21–71% zależnie od trasy. Otarcie bokiem obraca go w 2–10%.
- Usterki ważą u nich tyle samo co u gracza (w oryginale 40%). To samo czołowe uderzenie daje tę samą stratę mocy, ten sam opór i tę samą przyczepność (`zderzenia.exe Content/Drift kary`).
- Bez zderzeń z graczem kończą wyścig na wszystkich siedmiu trasach w czasach takich jak przy twardych krawędziach z oryginału. Na mokrych i śliskich trasach zdarza się jeden powrót na drogę.
- Zderzenia aut liczą się w tym samym stałym kroku co jazda, 240 razy na sekundę. Wcześniej działo się to raz na klatkę, więc wynik zależał od FPS.
- Za staranowanie rywala nie ma premii punktowych.

## Wydajność

Spakowana gra, RTX 5070 Laptop, 1920×1200, jakość REALISTIC, DLSS JAKOŚĆ, bez generowania klatek. Każda liczba to średnia z przejazdu, a w nawiasie jest udział klatek poniżej 60 FPS.

| Trasa | Path tracing | Bez path tracingu | Path tracing, kabina | Path tracing, wyścig z 5 rywalami |
|---|---|---|---|---|
| Akiyama Pass | 71 (1%) | 90 | 69 | 67 (5%) |
| Neon District | 71 (1%) | 81 | 71 | 70 (0%) |
| Alpine Reverse | 72 (1%) | 87 | 70 | 67 (1%) |
| Red Canyon | 96 (0%) | 110 | 84 | 91 (0%) |
| Tsuyu Road | 69 (9%) | 82 | 73 | 67 (3%) |
| Frostbite Pass | 78 (1%) | 86 | 71 | 69 (1%) |
| Mud Valley | 78 (0%) | 83 | 76 | 74 (1%) |
| Endless Drift | 66 (7%) | 86 | nie mierzono | nie mierzono |

Pierwsza kolumna jest z 26 grudnia, z wersji 0.5.1 z nowymi nawierzchniami, oprócz Endless Drift. Wyścigi i Endless Drift są z 25 grudnia, a pozostałe dwie kolumny z wcześniejszego pomiaru. Po zmianie nawierzchni wyścig w Tsuyu Road dał 69 FPS (3%), a w Neon District 78 FPS (0%).

- Przy path tracingu gra liczy mniej pikseli niż zwykle na tym samym poziomie DLSS: JAKOŚĆ 60% wysokości i szerokości zamiast 67%, ZRÓWNOWAŻONY 55% zamiast 58%. W kabinie i w widoku z góry w Neon District jest to 54%, a w wyścigu z więcej niż 2 rywalami na mokrej trasie 57%.
- Bez DLSS (100%) i bez path tracingu REALISTIC daje 57 FPS w Akiyamie i 52 w Neon District. Do 60 FPS DLSS jest więc potrzebny.
- Generowanie klatek podwaja liczbę obrazów, ale samo kosztuje. W Neon District, w wyścigu z 3 rywalami i z path tracingiem, na ekranie 165 Hz: x2 liczy 53 klatki i pokazuje 108, x3 liczy 49 i pokazuje 148, AUTO liczy 41 i pokazuje 150–159. Odstępy między obrazami są równe w 50% przy x2, 89% przy x3 i 90–97% przy AUTO. Opóźnienie sterowania nie jest zmierzone.
- Gra zajmuje najwyżej 6,1 GB z 8 GB pamięci karty.

## Czego nauczyła ta praca

- UE domyślnie kompiluje obliczenia w trybie szybkim, który zmienia wyniki. `DriftCore` ma włączony tryb dokładny.
- Serwer pamięci podręcznej silnika (Zen) nie zakłada folderów przez skrót katalogu. Gdy pamięć leży na innym dysku i prowadzi do niej skrót, pakowanie kończy się błędem 500. Skrypty podają mu prawdziwą ścieżkę (`UE-ZenDataPath` w `Tools/engine.cmd` i `Tools/sciezki.sh`).
- Mosty i tunele zależą od sortowania z losowością, dlatego ich położenie jest zapisane jako dane z oryginału.
- Gdy siatka nie ma drugiej pary współrzędnych tekstury, UE podstawia pierwszą, a nie zera. Malowane belki i ramy dostawały przez to co metr inne tworzywo. Uzupełnia to import.
- Nanite zaokrągla normalne do 8 bitów i odbicia w gładkich karoseriach układają się w warstwice. Siatki aut i domów mają dokładność 13 bitów.
- Nanite rysuje dalekie rośliny z wokseli, które nie znają przesunięć z materiału. Wiatr rusza więc całymi drzewami przez ich położenie, a gałązkami tylko blisko kamery.
- Materiał z wyciętym tłem jest drogi przy każdym promieniu, nawet gdy prawie nic nie wycina. Plakaty na budynkach i granica dalekiego terenu włączały to dla całych ścian i gór. Osobny materiał na plakaty, teren docięty w siatce, uproszczone dalsze odbicia i wygaszanie dalekich lamp skróciły klatkę w Neonie z 16,4 do 12,1 ms, a najwolniejsze miejsce trasy śnieżnej przyspieszyły z 56 do 66 FPS.
- W path tracingu promienie widzą uproszczone kształty z Nanite, nie pełne. Pełne kształty (`r.RayTracing.Nanite.Mode 2`) zawieszają kartę.
- Najwięcej czasu w path tracingu zajmowało światło odbite, a w nim nie szukanie trafień (0,9 ms), tylko liczenie pełnych materiałów (5,6 ms). Teraz powierzchnia trafiona rozproszonym promieniem podaje swoją średnią barwę (`lite` w `Tools/shaders.mjs`, `DAX_SOFT` w `Shaders/Engine.ush`). Odbicia w szybach, lakierze i kałużach nadal widzą pełny materiał.
- `Tools/promienie.mjs` tworzy z shadera zainstalowanego silnika oszczędniejszy wariant: mniej promieni odbitych dalej od auta, prostszy połysk i pełne liście w świetle odbitym. Uruchamia się go raz przed budową gry. Wynik zawiera kod silnika, więc `Shaders/Gen` nie trafia do repozytorium.
- Przy path tracingu DLSS Ray Reconstruction nie dostawał barwy, połysku ani kierunku powierzchni. Silnik pomija wtedy krok, z którego czyta je wtyczka NVIDII, więc odszumianie zgadywało i rozmazywało pasy, liście i napisy. Najgorzej było to widać w trybie WYDAJNOŚĆ. `Shaders/Guides.usf` przepisuje te dane ze śledzenia promieni i 50% rozdzielczości wygląda teraz prawie tak jak 60%.
- Dopiero z tymi danymi wystarcza połowa promieni odbitych. Wcześniej ta sama oszczędność rozmazywała napisy na aucie.
- Przy path tracingu tryb JAKOŚĆ liczy 60% rozdzielczości, a nie 67%, a ZRÓWNOWAŻONY 55%, a nie 58%. Skraca to klatkę o 2,4 ms, a na zdjęciach różnicy nie widać.
- W kabinie i w Neonie z góry path tracing liczy 54% rozdzielczości. Z góry widać najwięcej lamp naraz, a w kabinie obok drogi rysują się lusterka.
- Lusterka w kabinie kosztowały połowę FPS, bo silnik trzyma jedną listę materiałów dla promieni i budował ją od nowa przy każdym przejściu między obrazem z path tracingiem a zwykłym. `FDriftDrawPass::PostCreateSceneRenderer` układa oba obrazy w jedną grupę. W Neonie kabina przyspieszyła z 49 do 73 FPS.
- Ustawienia widoku z dodatkowej kamery (`ShowFlags`) trzeba wpisywać po `RegisterComponent()`. Rejestracja przywraca domyślne i nie zgłasza tego.
- Krople na szybie kabiny miały zapisaną odległość szyby, ale nie to, że szyba jedzie z kamerą. Rozmycie ruchu rozciągało przez to cały świat za mokrą szybą już przy 50 km/h. `Shaders/Pane.usf` uzupełnia ten zapis.
- Dym dorysowany po skalowaniu zostawiał schodki na krawędzi auta. Teraz wchodzi do obrazu przed DLSS.
- Rozmycie ruchu silnika używa stałego wzoru kropek, który widać na krawędziach. Osobny krok (`Shaders/Calm.usf`) wygładza je za ok. 0,1 ms.
- Generowanie klatek psuło liczniki, bo materiał końcowy gry oddaje obraz bez informacji o kryciu. NVIDIA dostawała więc komunikat, że cały ekran jest licznikiem. `DriftFrames.cpp` podaje jej osobno świat i osobno krycie liczników, a krople na obiektywie rysuje w warstwie liczników. Szybkie liczby zmieniają się wtedy 15 razy na sekundę, bo w dodatkowej klatce zmieniająca się cyfra jest mieszanką starej i nowej.
- Siatka, która w wersji dla promieni ma bufor ponad 16 MB, wyłączała grę przy zwalnianiu trasy (`TrackedAllocationData`, tylko w wersji Development). Drzewa do widoku z góry miały do 1,8 mln trójkątów, bo bez wokseli ta sama dokładność daje ich kilka razy więcej. `-Only=siatki` wypisuje największe siatki i zgłasza za duże.
- Pierwsze użycie materiałów widoku z góry i kabiny zatrzymywało obraz na 40–160 ms. Teraz próbki materiałów i kilka klatek z kabiny rysują się jeszcze za ekranem ładowania (`ADriftGameMode::Ready`), a czas ładowania się nie zmienił.
- Test `Tools/powroty.sh` przejeżdża kolejno wszystkie trasy z powrotem do menu. Trzeba go puszczać na spakowanej grze, bo w edytorze błąd zwalniania pamięci się nie ujawniał.
- Tempo gry nie zależy od FPS. Ten sam zapis klawiszy daje ten sam przejazd przy 30, 60 i 120 FPS oraz z generowaniem klatek (`Tools/tempo.sh`).
- Wtyczki NVIDIA muszą być w projekcie zwykłe, nie opcjonalne. Opcjonalne działają w edytorze, ale spakowana gra uruchamia się bez DLSS i niczego nie zgłasza.
- Zmienna rozdzielczość (`r.DynamicRes`) nie pasuje do DLSS Ray Reconstruction: przy każdej zmianie rozmiaru sieć tworzy się od nowa i klatka trwa ponad 50 ms. Dlatego skala jest stała.
- Karta kompiluje shadery promieni dopiero wtedy, gdy materiał pojawi się w scenie, a do tego czasu rysuje czerń. Materiały widoku z góry wiszą więc od początku przejazdu jako małe próbki pod ziemią (`ADriftTrackActor::Rehearse`) i przygotowują się w tle.
- Znikanie przez wycinanie pikseli w siatkę DLSS bierze za szczegóły i zostawia kropki. Przed DLSS obraz przechodzi więc przez uśrednienie w oknie siatki (`DaxMelt` w `Shaders/Cut.ush`), co daje prawdziwą przezroczystość.
- Wysokość terenu w oryginale zależy tylko od najbliższego odcinka drogi. Tam, gdzie najbliższy robił się inny odcinek, powstawały pionowe ściany po 25–67 m, na każdej dziennej trasie po kilkadziesiąt. `slopes()` w `Tools/mesa.mjs` łączy bliski teren z kształtem dalekich gór między 62 a 100 m od drogi. `Tools/skok-kafla.mjs` wypisuje skoki wysokości, które zostały.
- Każda zmiana rozdzielczości wejściowej tworzy sieć DLSS od nowa i zatrzymuje obraz na ok. 100 ms. Przejście do kabiny zmienia skalę z 60% na 54%, więc przycinało za każdym razem. Teraz wyścig trzyma obie sieci w pamięci (`FDriftQuality::Keep`).
- Koleiny z miejsc, od których auto odjechało, są spakowane w pamięci i wracają, gdy gracz przejeżdża tamtędy drugi raz.
- Zapisane niebo pięciu tras (Alpine, Red Canyon, Tsuyu, Frostbite, Mud) miało jasny pierścień wysoko nad horyzontem. Wzór nieba z oryginału dzieli przez liczbę bliską zera na jednej wysokości; `SKYFIX` w `Tools/textures.cjs` to omija. `DAX_SKY=1` eksportuje samo niebo w kilka sekund.
- Garaż używa tego samego źródła dźwięku co trasa. Przy powrocie do menu milkł tylko silnik, a woda, wiatr i opony grały dalej. `sound.exe cisza` jedzie po każdej z ośmiu tras i sprawdza, czy po wyjściu jest cicho.
- Rywal, który uderzył w odłamek bez własnego modelu (np. strzęp siatki), wyłączał grę: kod sięgał po nazwę o numerze -1. Wyszło to dopiero w pomiarze wyścigu z 5 rywalami. `Tools/zderzenia-pamiec.cmd` buduje próby fizyki z kontrolą pamięci, a `RYWALE=5 Tools/powroty.sh` przejeżdża wyścigi na wszystkich trasach.
- Generowanie klatek w trybie AUTO nie potrafi ruszyć od zera, dlatego gra zaczyna od x2 i dopiero potem przełącza na AUTO.
- Sterownik zapamiętuje shadery osobno dla każdego pliku exe. Po podmianie gry pierwszy przejazd przycina, więc przed oddaniem nowej wersji trzeba raz przejechać wszystkie trasy bez okna.
- Pomiar FPS trzeba zaczynać po skompilowaniu shaderów. Wcześniej wynik jest zbyt dobry, bo część obiektów się nie rysuje.

## Porównanie z oryginałem, część po części

Stan z 2026-12-24. Wzorcem jest kod gry 1.1.1. **Jest** oznacza to samo co w oryginale, **zmienione** celowo działa inaczej.

### Jazda i zderzenia

| Co jest w oryginale | Nowa wersja |
|---|---|
| Fizyka auta, poślizg, skrzynia, 3 poziomy trudności | Zmienione: pełna bryła auta, opis w „Nowa fizyka w wersji UE5”. Model z oryginału został w kodzie do porównań |
| Podłoże: suche, mokre, śnieg, błoto | Zmienione: 17 nawierzchni, każda jeździ inaczej (tabela niżej), a na śniegu i błocie są miejsca z lodem i twardą drogą |
| Wypadnięcie z trasy, powrót klawiszem R | Jest |
| Bandy: odbicie, ugięcie, pęknięcie; ruchome betonowe zapory | Jest, siły według testów zderzeniowych |
| Drzewa, głazy, budynki, słupy | Jest. Drzewo po uderzeniu trzęsie się i gubi liście |
| Pachołki, znaki, kosze, stosy | Zmienione: stosy drewna, skrzyń i kartonów składają się z osobnych elementów i się rozsypują, pachołki pękają i się gną, plastikowe zapory mają w środku piasek |
| Ślady opon | Zmienione: opony przenoszą śnieg, błoto i wodę na następną nawierzchnię i tam je stopniowo gubią |
| Trawa i koleiny | Zmienione: rośliny kładą się pod autem, koleiny w śniegu, błocie i na poboczu mają postrzępione wały |
| Zderzenia aut, kałuże i aquaplaning | Jest. Rozbryzg zależy od prędkości i głębokości kałuży, w błocie woda jest brudna |

### Uszkodzenia

| Co jest w oryginale | Nowa wersja |
|---|---|
| Stan uszkodzeń i wpływ na jazdę | Jest, te same kary dotyczą też rywali |
| Wgnioty, zdarty lakier, rozbite lampy, pęknięta szyba | Jest |
| Odpadający spojler i lusterka, para z chłodnicy, dym z koła | Jest |
| Premia za jazdę bez wypadków | Nowe: +25% kredytów za czysty przejazd, +10% za ostrożny |

### Obraz i efekty

| Co jest w oryginale | Nowa wersja |
|---|---|
| Droga, teren, las, budynki na 8 trasach | Zmienione: nowe drzewa, rośliny, głazy, budynki, śnieg i błoto, skany nawierzchni do 8K |
| NEON DISTRICT | Zmienione: gęste centrum z wieżowcami i dwa tunele pod budynkami (opis niżej) |
| Dym, kurz, iskry, ślady opon, liście, ogień z wydechu | Jest |
| Cienie drzew, budynków i rzeczy przy drodze | Zmienione: liście, gałęzie, ściany i drobne przedmioty rzucają i przyjmują cienie na każdym poziomie jakości |
| Deszcz, śnieg, krople na szybie, wycieraczki, brud na aucie | Jest |
| Światła auta, lampy, noc | Jest |
| Kokpit i 7 kamer z lusterkiem | Jest, wnętrza wszystkich 8 aut są nowe. W widoku z góry to, co zasłania auto, łagodnie zanika |
| Path tracing | Jest, przy jakości REALISTIC, tak jak w oryginale |
| DLSS i generowanie klatek | Jest, przez wtyczki NVIDIA |
| Wiatr i zwierzęta | Nowe: wiatr rusza drzewami i lekko spycha auto, przy trasach są kruki, wróble, jastrzębie, motyle, sarny i lisy, a w mieście gołębie. Płoszą je przejeżdżające auta i zderzenia |

### Dźwięk

Silnik, turbo, opony, wiatr, deszcz, uderzenia, szkło, tunel, menu i muzyka działają na tym samym kodzie dźwięku, przeniesionym do C++.

### Gra i ekrany

| Co jest w oryginale | Nowa wersja |
|---|---|
| HUD, menu, pauza, wynik, garaż, tuning, rekordy, ustawienia | Jest. Menu to te same ekrany co w oryginale, HUD rysuje silnik |
| Kariera: 25 zawodów, medale, kredyty | Jest |
| Tryby: wyścig, na czas, na punkty, jazda dowolna | Jest |
| Tryb bez końca | Zmienione: przy każdym starcie losowy typ mapy i losowa droga (w oryginale zawsze ta sama jesienna droga) |
| Rywale, 3 poziomy | Zmienione: da się ich obrócić i wypchnąć z drogi, uszkodzenia zwalniają ich tak samo jak gracza |
| 8 aut i 8 tras | Jest |
| Pad z wibracjami, 13 języków, zapis gry | Jest |
| Instalator | **Brak.** Gra jest folderem z plikiem exe |

### Tryb bez końca

- Przy każdym starcie menu losuje jeden z 7 typów mapy, inny niż poprzednio, a silnik układa nową drogę. Ponowna próba z menu pauzy zostawia tę samą drogę.
- Każdy typ ma 24 odcinki po 240–640 m, wygenerowane tym samym kodem co trasy. Losowane jest 16 z nich w losowej kolejności, co daje 7–9 km drogi. Potem droga prowadzi od początku.
- Odcinki trzeba było przygotować wcześniej, bo teren ze śniegiem, błotem i koleinami używa siatek Nanite, a gotowa gra nie umie ich tworzyć w trakcie jazdy.
- Każdy odcinek zaczyna się i kończy krótką prostą w tym samym kierunku, a teren, pobocze i daleki plan przechodzą tam we wspólny kształt. Dzięki temu pasuje do każdego innego. W 40 losowaniach na typ droga nigdy nie zbliżyła się do siebie na mniej niż 36 m (`petla.exe droga <trasa> 40`).
- Powrót na początek pętli odbywa się bez ściemnienia. Pierwsze cztery odcinki są powtórzone na końcu, więc oba miejsca wyglądają tak samo. Auto, kamera, dym, ślady i koleiny przesuwają się razem (`ADriftCar::Glide`), a silnik dostaje poprzednie położenia już po przesunięciu, żeby DLSS i rozmycie nie zobaczyły skoku.
- `-DriftRoad=<liczba>` powtarza wybraną drogę do prób.

### Nawierzchnie

KAZE S13X, poziom ŚREDNI. Próby: `compare.exe -nawierzchnie s13x 1 bryla`. Przyczepność w zakręcie jest celowo większa niż w prawdziwym aucie, które na mokrym ma ok. 0,6–0,8 g. Dzięki temu auto skręca samą kierownicą, a w drift wchodzi dopiero na żądanie.

| Nawierzchnia | 0–60 km/h | 80–0 km/h | Najwyższe przeciążenie | Drift bez przerwy, kąt | Prędkość po 6 s |
|---|---|---|---|---|---|
| Suchy asfalt | 2,40 s | 27,3 m | 1,30 g | 11,6 s, 37° | 119 km/h |
| Mokry asfalt | 2,46 s | 29,9 m | 1,18 g | 11,6 s, 40° | 119 km/h |
| Kałuża | 2,63 s | 35,7 m | 1,10 g | 11,6 s, 35° | 107 km/h |
| Śnieg na drodze | 4,75 s | 38,2 m | 0,67 g | 11,6 s, 33° | 76 km/h |
| Błoto na drodze | 3,91 s | 32,5 m | 0,75 g | 10,8 s, 25° | 86 km/h |
| Suchy żwir | 3,82 s | 26,8 m | 0,86 g | 11,6 s, 29° | 81 km/h |
| Mokry żwir | 4,68 s | 26,9 m | 0,78 g | 11,6 s, 32° | 71 km/h |
| Sucha trawa | 5,70 s | 29,7 m | 0,72 g | 11,6 s, 37° | 62 km/h |
| Mokra trawa | nie osiąga | 38,6 m | 0,53 g | 1,4 s, 55° | 39 km/h |
| Piasek | nie osiąga | 23,2 m | 0,56 g | 2,6 s, 38° | 39 km/h |
| Zaspa | 10,9 s | 31,9 m | 0,54 g | 7,9 s, 40° | 45 km/h |
| Głęboki śnieg | nie osiąga | 26,7 m | 0,48 g | 2,3 s, 50° | 30 km/h |
| Lód na drodze | nie osiąga | 85,8 m | 0,40 g | 5,0 s, 35° | 26 km/h |
| Stary asfalt w błocie | 2,52 s | 27,4 m | 0,96 g | 11,6 s, 27° | 112 km/h |
| Ubity żwir w błocie | 3,12 s | 27,9 m | 0,89 g | 11,6 s, 25° | 97 km/h |
| Glina | 7,63 s | 27,0 m | 0,65 g | 11,6 s, 32° | 52 km/h |
| Głębokie błoto | nie osiąga | 24,1 m | 0,50 g | 2,3 s, 45° | 32 km/h |

**Lód i twarde miejsca.** Na trasie śnieżnej są odcinki z lodem (przyczepność 0,23), a na błotnej miejsca, gdzie trzyma lepiej: stary asfalt (0,84) i ubity żwir (0,72). Widać je z daleka i działają tak samo na rywali. Są też w trybie bez końca, za każdym razem gdzie indziej.

### Wygląd nawierzchni

Od 26 grudnia każda trasa ma własny asfalt, pobocze i dwie warstwy gruntu ze skanów. Zestawy są w tabeli `GRUNT` w `Tools/shaders.mjs`, a wspólny kod w `Shaders/Podloze.ush`.

| Trasa | Asfalt | Pobocze | Grunt |
|---|---|---|---|
| Akiyama Pass | `asphalt_02` | `brown_mud_rocks_01` | `leaves_forest_ground`, `forrest_ground_01` |
| Neon District | `asphalt_pit_lane` | `asphalt_02` (stary, jaśniejszy) | płyty chodnikowe |
| Alpine Reverse | `asphalt_04` | `rocky_trail` | `forrest_ground_01`, `forest_leaves_04` |
| Red Canyon | `asphalt_04` | `rocky_trail` | `dry_ground_rocks`, `gravelly_sand` |
| Tsuyu Road | `asphalt_pit_lane` | `brown_mud_rocks_01` | `forrest_ground_01`, `forest_leaves_02` |
| Frostbite Pass | śnieg i lód jak dotąd | `rocky_trail` | śnieg, a spod niego `forrest_ground_01`, `forest_leaves_04` |
| Mud Valley | błoto jak dotąd | trawa z błotem | `brown_mud_rocks_01`, `forrest_ground_01` |

- Doszło 12 zestawów z Poly Haven (CC0), 46 plików, ok. 1,1 GB: 7 w 8K i 5 w 4K. Leżą w `C:/UE5/Pobrane/PolyHaven`.
- Szczegółów nie brakowało przez rozdzielczość. Suchy grunt odbijał niebo tak mocno jak gładka powierzchnia i jednolita poświata zakrywała ziarno. Teraz połysk zależy od chropowatości i szczelin (`Sheen`, wyjście `Specular` materiału).
- Kafle skanu łączą się po kamykach i źdźbłach, a nie zwykłym przenikaniem, które rozmywało co trzeci metr. Ta sama funkcja wybiera kolor i rzeźbę; wcześniej wypukłości nie zgadzały się z obrazem.
- Jezdnię cieniuje dodatkowo zdjęcie prawdziwej drogi z powietrza (`aerial_asphalt_01`, 30 m): łaty, ślady opon, spękania. Import uśrednia je w kwadratach 8 na 8, bo podbity kontrast wydobywał ślady kompresji JPEG jako trzycentymetrową kratkę.
- Z kilku metrów drobne kruszywo zlewa się w szarość, dlatego z odległością wchodzi ten sam skan w większej skali.
- Droga śnieżna ma ślady pługa i gładkie połacie, a bryły śniegu leżą miejscami.
- Rozmycie w ruchu jest słabsze przy małej prędkości i rośnie do dawnego poziomu przy dużej.
- Na LOW tekstury mają połowę rozdzielczości (`r.Streaming.MipBias`).

### NEON DISTRICT

- Trasa ma ten sam przebieg, ale dwa razy zjeżdża 6,2 m pod ziemię: na 100–380 m i 1720–2000 m. Nad drogą stoją budynki. W trybie bez końca takich zjazdów jest 7. Wysokość drogi różni się tam od oryginału celowo.
- Pod stropem jezdnia jest sucha, deszcz nie pada i nie robi kręgów na wodzie, a koła nie pryskają.
- Przy drodze stoi ok. 345 budynków, a za nimi drugi rząd ok. 170 wież. Układa je `Tools/miasto.mjs`: siedem rodzajów zwykłej zabudowy i siedem budynków-symboli, na przykład teatr kabuki, skręcony wieżowiec i wieża z kapsuł, oraz przeszklone kładki nad ulicą.
- Szyby odbijają drugą stronę ulicy: okna, szyldy, sklepy i mokrą jezdnię. To obraz liczony w materiale okna, a nie promieniami, dlatego prawie nic nie kosztuje.
- Lokale przy ulicy mają prawdziwe wnętrza za szybą: półki, bary, pralnie, automaty do gier. Po szybach spływa woda. Zaparkowane auta też mają przezroczyste szyby i wnętrza.
- Ściany mają ubytki: odpadnięty tynk, odsłoniętą cegłę, pęknięcia i rdzę. Część zaparkowanych aut ma wgniecenia i ślady korozji.
- Na 28 budynkach wiszą wielkie ekrany, na 34 gęste ściany szyldów. Reguła w `Tools/miasto.mjs` sprawdza widok z drogi co kilka metrów: duże reklamy nie mogą się stykać ani zasłaniać, a sąsiednie ekrany pokazują różne reklamy. `Tools/ekrany.mjs` liczy to potem z gotowych siatek i wypisuje każdą parę bliżej niż 3 m oraz każdą powtórkę w promieniu 60 m. Wszystkie marki są wymyślone.
- Automaty z napojami stoją pojedynczo przy opuszczonych roletach, co najmniej 45 m od siebie. Oryginał stawiał je rzędami przy krawężniku; w tych miejscach są teraz kosze, donice i rowery.
- Obraz ma krople deszczu na obiektywie (schną w tunelu, a w kabinie ich nie ma, bo tam pada na szybę), poziome smugi od mocnych świateł i kurz na szkle widoczny pod światło. Z 28 studzienek unosi się para, którą podświetlają reflektory i szyldy, a przejeżdżające auto porywa ją za sobą. Krople i smugi wyłącza przełącznik w ustawieniach grafiki.
- Na chodnikach jest szesnaście różnych osób z biblioteki Microsoft Rocketbox, każda z własną twarzą i ubraniem. Spacerują, rozmawiają, piszą na telefonie, dzwonią, robią zdjęcia i patrzą za autami. Ruch pochodzi z nagrań prawdziwych ludzi.
- Przechodnie reagują na jazdę. Przed autem pędzącym tuż obok odskakują, po zderzeniu kucają, uciekają albo się odwracają i patrzą, co się stało, a przed autem na chodniku biegną w bok. Opis modeli i ruchu jest w „Ludzie i zwierzęta” w [praca.md](praca.md).
- Po sześciu wiaduktach nad trasą jeżdżą auta.
- Klimatyzatory, butle, worki, skrzynki, kosze, donice i włazy to skany z Poly Haven (CC0): 26 modeli, 161 plików, 242 MB. Przerabia je `Tools/skany.py`.

## Co zostało

- Przy path tracingu część klatek spada poniżej 60 FPS, najwięcej w Tsuyu Road (9%) i Endless Drift (7%). W Neon District w dwóch z trzech przejazdów trafiła się pojedyncza klatka ok. 75 ms.
- Path tracing rozmazuje liście bliżej niż 2 m od kamery i pokazuje cienkie szpary między kafelkami terenu w trawie.
- Rozbity przód kosztuje dziś tylko 0,1–0,3% czasu okrążenia, a uszkodzone zawieszenie 1–5%. Do ustalenia, czy kary mają być mocniejsze.
- Kabina Vento ma małą szparę przy słupku, a dłonie kierowcy mają uproszczone ruchy.
- Do ręcznego sprawdzenia zostają: ekonomia kariery w dłuższej grze, pad innej firmy niż Xbox i dźwięk na słuchawkach.
- Nie ma instalatora. Gra to folder o rozmiarze ok. 13 GB; uruchamia ją `DriftApex.exe`.
- Ze zdjęć wzorcowych celowo pominięte są porozrzucane ubrania i postacie-zjawy, bo należą do historii z tamtych obrazów, oraz pikselowe zakłócenie całego ekranu. Zakłócenie widać tylko na ekranach reklamowych.
