# Plan rozwoju DRIFT // APEX

## 0.6.0

### Punktacja driftu po kolizji

- [ ] Zweryfikować i przywrócić przerywanie aktywnego combo driftu po kolizji kwalifikującej się do przerwania serii zgodnie z zasadami oryginału.
- Zgłoszenie z 0.5.2 beta. Podczas gry przerwanie combo po uderzeniu jest niewidoczne albo działa nieprawidłowo. Do odtworzenia w grze.
- Kryterium odbioru. Aktywna seria po kwalifikującym się uderzeniu kończy się, a HUD wyraźnie komunikuje utratę combo. Sprawdzić uderzenie w bandę i rywala oraz lekkie otarcie względem zachowania oryginału. Dodać regresję punktacji i sprawdzić HUD w samodzielnej grze.

### DLSS i roślinność

- [ ] Ustawić model DLSS 4.5 Super Resolution dla trybu Jakość i potwierdzić aktywny preset w logu NGX.
- [ ] Zachować faktyczny profil Quality z path tracingiem. Log ma potwierdzić MaxQuality i aktywną rekonstrukcję promieni podczas jazdy, również po zmianie kamery.
- [ ] Odtworzyć i poprawić degradację drzew i roślinności z 0.5.2. Porównać DLAA, Quality i Balanced na tej samej trasie, w postoju i ruchu. Sprawdzić rozdzielczość wewnętrzną, poziomy szczegółowości, tekstury, materiały maskowane, wiatr i wektory ruchu. Zmierzyć koszt poprawki.

- [ ] Porównać Ray Reconstruction E i F przy tej samej skali Quality i wybrać model po ocenie roślinności oraz czasu GPU. Zmierzyć koszt skali 66,7% na Neon District z góry, z kabiny, na Tsuyu Road i z pięcioma rywalami.

- [x] **Przełącznik path tracingu w trakcie jazdy:** log z 0.5.2 potwierdza, że PT i Ray Reconstruction pozostają aktywne po zmianie ustawień, nawet po przejściu z REALISTIC na HIGH lub MEDIUM. Sprawdzić w jednej sesji Tsuyu Road z DLAA, kolejno PT wyłączony, włączony i znów wyłączony. Zweryfikować stan renderera, tryb odszumiania i powrót czasu GPU.

Wynik prób przełącznika z 1.01.2027. Jedna sesja na Tsuyu Road z DLAA: bez PT 55,9 FPS i 18,2 ms GPU, z PT 58,9 FPS i 17,5 ms (gra przechodzi wtedy na Quality 66,7%), po wyłączeniu 55,7 FPS i 17,1 ms, po ponownym włączeniu 59,3 FPS i 17,5 ms, a po przejściu na HIGH 91,3 FPS i 10,4 ms. Stan renderera i rekonstrukcja promieni zmieniają się razem z przełącznikiem. Jazda w REALISTIC z DLSS Quality, średni FPS z 4 s:

| Trasa | Bez PT | PT | PT, kabina | PT, widok z góry | Znów bez PT |
|---|---|---|---|---|---|
| Akiyama Pass | 93 | 60 | 55 | 63 | 73 |
| Alpine Reverse | 82 | 61 | 56 | 64 | 83 |
| Red Canyon | 105 | 80 | 62 | 78 | 106 |
| Frostbite Pass | 80 | 65 | 59 | 65 | 87 |
| Mud Valley | 79 | 71 | 60 | 66 | 81 |
| Neon District | 92 | 59 | 56 | 48 | 87 |
| Tsuyu Road | 82 | 58 | 56 | 63 | 80 |
| Endless Drift | 86 | 57 | 54 | 59 | 87 |

Każda liczba pochodzi z innego miejsca trasy. Na Akiyamie ostatni pomiar wypadł w krzakach za bandą, gdzie 0.5.2 zwalnia tak samo. Tuż po wyłączeniu było tam 90 FPS i 11,3 ms GPU.

W czasie zmiany menu i liczniki zostają na ekranie, a pod nimi stoi ostatni obraz trasy. Gra przełącza tryb, rysuje w ukryciu 22 klatki rozgrzewki (także kabinę i pogięte auto) i dopiero wtedy wraca do jazdy. Trwa to 0,5–2 s, a pierwszy raz na karcie bez gotowych shaderów ok. 5 s. Napis o shaderach pojawia się tylko przy pierwszym włączeniu i pierwszym wyłączeniu po zmianie gry lub sterownika albo gdy kompilacja trwa dłużej niż 1,5 s. Gdy nic nie postępuje przez 30 s, gra wraca do RT/Lumen i pokazuje komunikat. W ponad 100 zmianach żadna nie została przerwana ani nie zacięła jazdy. Po 24 zmianach pod rząd na Akiyamie było 101,6 FPS wobec 101,5 przed nimi, a pamięć karty nie rosła (ok. 5,2 GB). Bez PT gra nie jest wolniejsza niż 0.5.2 (Akiyama, REALISTIC i LOW). W prawdziwym oknie z generowaniem klatek zmiana też działa (Akiyama i Neon District, 1.01.2027). Przed wydaniem potrzebne jest pełne pakowanie, bo nowe ustawienia DLSS i odszumiania są w plikach `Config`.

Po drugim przeglądzie, 1.01.2027: kamera zmieniona w tej samej pauzie staje od razu przy aucie, krople zostają na obiektywie, a po wyłączeniu PT plansza czeka najwyżej 3 s na doczytanie kształtów drzew, bo na wolnym dysku ich cienie zostawały rzadkie. Celowo przerwane przełączanie w grze wraca do RT/Lumen z komunikatem i jazda trwa dalej. Poprawka kamery i kropel nie ma osobnej próby w grze. Model M w DLSS Quality kosztuje około 1 ms GPU względem K (start Akiyamy: 112 i 101 FPS).

Przed wydaniem 0.6.0: skala Quality z PT to teraz 66,7%, a nie 60%, więc trzeba poprawić README.md, README.pl.md i docs/port-ue5.md oraz zmierzyć na nowo kolumnę z PT.

- [ ] **Skala Quality:** 66,7% jako pomiar bazowy. Porównać również 75% i 80% przy aktywnym MaxQuality, tych samych kadrach i przejeździe. Wybrać najwyższą skalę, która daje zauważalnie lepszy detal i utrzymuje cel 40 FPS z PT. Bez schodzenia poniżej 66,7% dla Quality.

- [ ] **Warunek odbioru PT:** włączenie path tracingu ma poprawiać oświetlenie i odbicia przy zachowaniu detalu drzew. Porównać PT wyłączony i włączony na tych samych kadrach 1:1, z tą samą skalą wejściową, osobno DLAA i Quality. Sprawdzić gęstość koron, prześwity, cienkie gałązki i pikselizację w postoju i ruchu. Najpierw zbadać geometrię PT i zastępcze siatki drzew, potem rekonstrukcję oraz koszt GPU. Nie uznawać 40 FPS za spełnienie celu, jeśli uzyskano je przez widoczne pogorszenie drzew.

Wynik dla koron drzew z 1.01.2027. Promienie nie widzą wokseli Nanite, tylko siatki zastępcze, a te miały za mało trójkątów i traciły liście. Przy path tracingu każda kamera dostaje teraz osobny komplet drzew (`*_pt`): iglaste do 270 tys. trójkątów, liściaste do 150 tys., krzewy do 40 tys. Iglaste mają zdwojone gałęzie powyżej 45% wysokości, bo bez tego korona na tle nieba była prześwitująca. Pula pamięci na geometrię promieni rośnie z PT do 900 MB. Przy domyślnych 400 MB drzewa, które się nie zmieściły, zostawały gołymi pniami.

Porównanie kadrów startu z PT i bez PT w spakowanej grze (REALISTIC, DLSS Quality) na wszystkich siedmiu trasach i w Endless Drift: korony są pełne z bliska i w tle. Na Akiyamie sprawdzone też w DLAA. Największe zużycie pamięci karty w tych próbach to 7,6 GB z 8 GB, w Endless Drift podczas jazdy. Jazda z botem, średni FPS z 4 s:

| Trasa | Bez PT | PT | PT, kabina | PT, widok z góry | Znów bez PT |
|---|---|---|---|---|---|
| Akiyama Pass | 93 | 62 | 53 | 60 | 81 |
| Alpine Reverse | 82 | 60 | 56 | 60 | 88 |
| Red Canyon | 96 | 81 | 64 | 76 | 91 |
| Frostbite Pass | 82 | 62 | 59 | 62 | 84 |
| Mud Valley | 81 | 71 | 59 | 59 | 75 |
| Neon District | 81 | 59 | 56 | 43 | 79 |
| Tsuyu Road | 82 | 56 | 56 | 58 | 81 |
| Endless Drift | 77 | 57 | 52 | 57 | 82 |

Endless Drift ma kilka razy więcej drzew, więc pod planszą podmieniają się tylko te do 800 m, a dalsze już w czasie jazdy. Zmiana trybu trwa tam 1,1–2,3 s.

Prawdziwe okno na całym ekranie 165 Hz, generowanie klatek AUTO, 1.01.2027:

| Trasa | Bez PT | PT |
|---|---|---|
| Akiyama Pass | 55 klatek z gry, 165 na ekranie | 41 klatek z gry, 165 na ekranie |
| Neon District | 55 klatek z gry, 165 na ekranie | 42 klatki z gry, 165 na ekranie |

W tych pomiarach każda klatka trafiała na ekran w równych odstępach. Stałe x2 z PT daje 92–103 klatki na sekundę. Wynik z PT na Neon District pochodzi sprzed dodania ludzi i zwierząt.

- [ ] **Cel wydajnościowy PT:** co najmniej 40 FPS bez generowania klatek na RTX 5070 Laptop GPU przy 1920×1200 i DLSS Quality 66,7%. Zachować MaxQuality i skalę przy zmianach kamery. Dążyć do czasu klatki p95 nieprzekraczającego 25 ms podczas jazdy, z Tsuyu Road jako próbą priorytetową. Optymalizować koszt sceny i path tracingu. DLAA sprawdzać jako punkt odniesienia jakości.

- [ ] **Tsuyu Road:** zgłoszony spadek do ok. 30 FPS przy DLAA z path tracingiem. Odtworzyć w pełnym przejeździe, zapisać kilometraż, kamerę i czas GPU dla najwolniejszych odcinków. Na tym samym fragmencie porównać DLAA i Quality z PT oraz DLAA bez PT przy wyłączonym FG. Jeśli GPU ogranicza, zmierzyć osobno koszt deszczu, mokrej nawierzchni i roślinności.

**Priorytet zgłoszenia:** utrata drobnego detalu i widoczna pikselizacja koron, liści i gałązek po włączeniu dowolnego skalowania DLSS poniżej DLAA. Oceniać w naturalnej skali wyświetlacza i na wycinkach bez skalowania, po ustabilizowaniu obrazu na postoju oraz podczas jazdy. Smużenie przy PT jest osobną obserwacją.

Próba porównawcza roślinności na Akiyama Pass. Kamera pościgowa, 1920×1200, FG wyłączone, ten sam wiatr. Postój na 700 m, przejazd od 900 m. Najpierw porównać DLAA, Quality i Balanced bez path tracingu. Potem przy stałej skali testować po jednej zmiennej: uproszczenie Nanite dla korony, przesunięcie poziomu mipmap dla maskowanych roślin oraz rozmycie i wektory ruchu przy wietrze. Oddzielnie porównać path tracing z Ray Reconstruction. Rozpoznać przyczynę po powtarzalnej zmianie obrysu, pokrycia albo smużenia, z pomiarem czasu GPU.

Wynik prób z 27.12.2026. Quality M jest potwierdzony dla Super Resolution, a Quality z path tracingiem utrzymuje MaxQuality i 66,7%. M nie przywrócił szczegółów roślin na Akiyamie. Porównanie RR E i F dało mieszane wyniki, więc obecnie pozostaje E. Smużenie przy PT wystąpiło także w DLAA po wyłączeniu wiatru i WPO. Dwie próbki na piksel poprawiły tylko część obrazu i zwiększyły czas GPU o 57%, dlatego pozostaje jedna próbka. Do dalszego zbadania są ruch kamery, odrzucanie historii przy odsłanianiu tła oraz zgodność głębi i wektorów ruchu na granicy koron.

Próba detalu 1:1 na Akiyamie, DLSS M bez PT. Wejście 66,7%, 75% i 80% zachowało odpowiednio 64,2%, 67,4% i 68,2% cienkich detali w ruchu. Czas GPU wyniósł odpowiednio 10,91 ms, 12,59 ms i 13,52 ms. Na postoju wyższa skala częściej zamykała prześwity. Zachować domyślne 66,7% i pozostawić zgłoszenie otwarte.

### Ludzie i zwierzęta

- [x] **Realistyczne postacie z ruchem i reakcjami.** Na chodnikach jest szesnaście osób z biblioteki Microsoft Rocketbox, a przy trasach nowe kruki, wróble, gołębie, jastrzębie, sarny i lisy. Ludzie poruszają się według nagrań prawdziwych osób, a zwierzęta mają własne animacje chodu, biegu i lotu. Ruch widać także w path tracingu.

Reakcje sprawdzone 1.01.2027 w spakowanej grze. Cztery przejazdy tuż przy chodniku na Neon District, 110–150 km/h: 8 odskoków, 6 kucnięć, 16 ucieczek i 57 spłoszonych zwierząt. Im szybciej jedzie auto, tym z dalsza ludzie reagują: 6,5 m przy 65 km/h i 9 m przy 150 km/h. Na pozostałych trasach uciekają zwierzęta, a ludzi tam nie ma.

Koszt: na Neon District ok. 5 FPS bez PT (72 → 67, ok. 80 osób i 30 gołębi w pobliżu). Na Akiyamie i Frostbite Pass różnica jest mniejsza niż rozrzut pomiarów (84–87 FPS ze zwierzętami i 87 bez nich na Akiyamie). Ludzie są widoczni w promieniach także dalej niż 100 m, co kosztuje 0,1 ms karty.

Jazda z botem, REALISTIC, DLSS Quality, PT włączony, średni FPS z 4 s:

| Trasa | PT | PT, kabina | PT, widok z góry |
|---|---|---|---|
| Akiyama Pass | 62 | 56 | 59 |
| Alpine Reverse | 61 | 56 | 61 |
| Red Canyon | 79 | 53 | 76 |
| Frostbite Pass | 62 | 57 | 61 |
| Mud Valley | 69 | 60 | 59 |
| Neon District | 58 | 55 | 46 |
| Tsuyu Road | 58 | 57 | 58 |
| Endless Drift | 55 | 56 | 56 |

To tyle samo co przed dodaniem postaci. Bez PT na Neon District jest 83–92 FPS. Niższe wyniki z początku dnia (57–84 FPS) miały inną przyczynę, opisaną niżej.

Po wyłączeniu PT silnik zgłaszał czasem błąd kontrolny przy zwalnianiu pamięci karty (`D3D12PoolAllocator`). Nie psuje obrazu i występuje też bez postaci, ale jego raport zatrzymywał grę na 1–7 s. W spakowanej grze raport jest wyłączony, a przywraca go `-DriftEnsure`.

### Gra bez aktywnego okna

- [x] **Koniec przycięć na drugim monitorze i przy wczytywaniu po Alt+Tab.** Gdy na wierzchu jest okno innego programu, Windows 11 przenosi pozostałe programy na słabe rdzenie i gra dzieli je z całą resztą. Gra zgłasza teraz, że ma dostawać mocne rdzenie (`SetProcessInformation`, `ProcessPowerThrottling`).

Ta sama jazda na Neon District w tle, 1.01.2027, średni FPS i najgorszy 1%:

| Stan | Bez poprawki | Z poprawką |
|---|---|---|
| Bez PT | 50 (3) | 79 (26) |
| PT | 49 (7) | 58 (28) |
| Znów bez PT | 57 (38) | 86 (71) |
| Przycięcia | 63, najdłuższe 1,1 s | 25, najdłuższe 0,5 s |

Gdy Windows nie traktuje gry jak pracy w tle, obie wersje dają tyle samo (po pięć jazd na zmianę).

### Funkcje

- [ ] Duch najlepszego przejazdu.
- [ ] Powtórki przejazdów.
- [ ] Telemetria jazdy.
- [ ] Tryb fotograficzny.

## 0.7.0

- [ ] Rozbudowany tuning samochodów.
- [ ] Rozwój symulacji opon.
- [ ] Rozwój symulacji hamulców.
- [ ] Obsługa kierownic z Force Feedback.

## 0.8.0

- [ ] Dynamiczna pogoda.
- [ ] Rozbudowa efektów środowiskowych.
- [ ] Optymalizacja wydajności.

## 0.9.0

- [ ] Drift tandemowy.
- [ ] Mistrzostwa.
- [ ] Rozwój AI rywali i kariery.

## 1.0.0

- [ ] Pełne testy regresji.
- [ ] Stabilizacja gry.
- [ ] Instalator i mechanizm aktualizacji.
