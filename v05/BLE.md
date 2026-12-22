# Protokół BLE: poziomica ↔ eTarget (wersja 1)

**Polski** | [English](BLE.en.md)

Poziomica jest urządzeniem peryferyjnym (serwer GATT). Rozgłasza się jako `Poziomica-XXXX` i przyjmuje jedno połączenie naraz. Parowanie nie jest potrzebne. Liczby są **little-endian**, a pakiety mają najwyżej 20 bajtów, więc zmiana MTU nie jest konieczna.

Szukaj po UUID usługi, nie po nazwie.

Część pierwsza opisuje podstawowy protokół. Tolerancję, powiązanie strzałów z odliczaniem, trwałe identyfikatory i historię położenia opisuje część [Rozszerzenia](#rozszerzenia-wersja-1).

| Element | UUID | Operacje |
|---|---|---|
| Usługa | `7b1e0001-5c3a-4f0e-9a52-6d1f8c2e4b70` | |
| Stan | `7b1e0002-…` | read, notify (domyślnie 10 Hz) |
| Strzał | `7b1e0003-…` | read (ostatni wysłany), notify |
| Polecenie | `7b1e0004-…` | write, notify (odpowiedzi) |
| Info | `7b1e0005-…` | read |
| Timer | `7b1e0007-…` | read, notify |

## Znaki kątów

- **Przechył (lewo/prawo)**: `+` w prawo, `−` w lewo.
- **Pochylenie (przód/tył)**: `+` lufa w górę, `−` lufa w dół, względem poziomu.

Jedno ustawienie **Kierunek** w menu poprawia oba znaki. Jeśli przy przechyle w lewo ekran jest czerwony, pochylenie też ma dobry znak.

To są przechyły względem grawitacji. **Obrotu w poziomie (celowanie w lewo/prawo) ten czujnik nie mierzy.**

## Stan (16 bajtów)

| Bajt | Typ | Pole |
|---|---|---|
| 0 | u8 | wersja protokołu |
| 1 | u8 | flagi: 0x01 kąty ważne, 0x02 jest ZERO przechyłu, 0x04 trwa zerowanie, 0x08 w tolerancji, 0x10 wykrywanie strzału działa, 0x20 jest zero pochylenia |
| 2 | u16 | numer sesji (losowy) |
| 4 | u32 | zegar urządzenia [ms] |
| 8 | i16 | przechył [0,01°] |
| 10 | i16 | pochylenie [0,01°] |
| 12 | u16 | liczba strzałów w serii |
| 14 | u8 | bateria [%], 255 = nieznana |
| 15 | u8 | zarezerwowane |

## Strzał (18 bajtów)

| Bajt | Typ | Pole |
|---|---|---|
| 0 | u8 | wersja protokołu |
| 1 | u8 | flagi: 0x01 kąty ważne, 0x02 czujnik nasycony (szczyt był większy), 0x04 położenie niepewne, 0x08 jest ZERO przechyłu, 0x20 jest zero pochylenia |
| 2 | u16 | numer sesji |
| 4 | u32 | chwila strzału [ms], ten sam zegar co w Stanie |
| 8 | u16 | numer strzału w serii, od 1 |
| 10 | i16 | przechył [0,01°] |
| 12 | i16 | pochylenie [0,01°] |
| 14 | u16 | szczyt przyspieszenia [0,01 g] |
| 16 | u8 | czas trwania wstrząsu [ms], najwyżej 40 |
| 17 | u8 | udział wstrząsu wzdłuż lufy [%] |

Kąty to średnia z okna ok. 180–30 ms **przed** strzałem, czyli położenie przy celowaniu, a nie w trakcie odrzutu. „Położenie niepewne” oznacza strzał krócej niż 300 ms po poprzednim albo tuż po włączeniu.

Pakiet wychodzi nie wcześniej niż 40 ms po strzale, bo tyle trwa pomiar wstrząsu. Do czasu strzału używaj pola `chwila strzału`, nie momentu odbioru:

```
offset = min(czas_odbioru_stanu − stan.zegar)      // z ostatnich kilkudziesięciu pakietów
czas_strzału = strzał.chwila + offset
```

## Timer (12 bajtów)

| Bajt | Typ | Pole |
|---|---|---|
| 0 | u8 | wersja protokołu |
| 1 | u8 | stan: 0 = wyłączony (tryb sama poziomica), 1 = gotowy, 2 = odlicza, 3 = koniec |
| 2 | u32 | zegar urządzenia [ms], ten sam co w Stanie i Strzale |
| 6 | u32 | ile zostało [ms] w tej chwili |
| 10 | u16 | ustawiony czas [s]: 120 / 90 / 60 / 30 |

Pakiet przychodzi od razu po włączeniu notify, po każdej zmianie (start, stop, wybór czasu, koniec, zmiana trybu) i dodatkowo co 500 ms.

Na ekranie telefonu odliczaj płynnie samodzielnie, a każdy pakiet traktuj jako synchronizację. Sekundy zaokrąglaj **w górę**, wtedy telefon pokaże to samo co poziomica: `sekundy = (zostało_ms + 999) / 1000`. Przy stanie 0 ukryj timer. Po rozłączeniu nie zakładaj, że timer nadal odlicza.

Czas strzału od startu odliczania (oba pola z zegara urządzenia, dla strzału oddanego w trakcie odliczania):

```
koniec = timer.zegar + timer.zostało_ms            // z pakietu w stanie 2
od_startu = ustawiony_czas·1000 − (koniec − strzał.chwila)
```

Starszy firmware v05 nie ma tej charakterystyki. Jeśli jej brakuje, pomiń timer.

## Info (10 bajtów)

`u8` wersja protokołu, `u8` wersja firmware, `u8` indeks progu, `u8` częstotliwość stanu [Hz], `u16` próg [0,01 g], `u16` martwy czas [ms], `u8` rozmiar bufora strzałów, `u8` zarezerwowane.

## Polecenia

Pierwszy bajt to kod, dalej argumenty. Odpowiedź przychodzi jako notify: `u8 kod, u8 status`.
Status: 0 OK, 1 złe dane, 2 zajęty (menu, odliczanie), 3 nie udało się (np. ruch), 4 rozpoczęto.

| Kod | Argument | Działanie |
|---|---|---|
| 0x01 | – | ZERO przechyłu. Najpierw status 4, po ok. 2 s wynik 0 lub 3 |
| 0x02 | u8 | pochylenie: 1 = bieżące to 0°, 0 = usuń |
| 0x03 | u8 | próg strzału: 0 = 3 g, 1 = 5 g, 2 = 8 g, 3 = 12 g, 4 = 2 g, 5 = 4 g, 6 = 6 g, 7 = 10 g |
| 0x04 | u16 | martwy czas po strzale, 80–5000 ms (domyślnie 150) |
| 0x05 | u16 | wyślij ponownie strzały od podanego numeru (w pamięci są 64 ostatnie) |
| 0x06 | – | nowa seria: licznik od zera, nowy numer sesji. Od razu kasuje bufor strzałów, nie przerywa odliczania. Bezpieczniejsze jest 0x0A, patrz „Nowa seria” |
| 0x07 | u8 | częstotliwość stanu, 1–50 Hz (do wyłączenia urządzenia) |

Polecenia 0x02–0x04 są zapamiętywane po wyłączeniu.

## Zalecany przebieg w eTarget

1. Skanuj z filtrem na UUID usługi, połącz się i odczytaj Info (sprawdź wersję protokołu).
2. Włącz notify kolejno dla: Polecenie, Strzał, Timer, Stan. Na Androidzie operacje GATT wykonuj po jednej, czekając na callback.
3. Po ponownym połączeniu porównaj numer sesji. Jeśli jest ten sam, a `liczba strzałów` większa od ostatniego znanego numeru N, wyślij `0x05` z N+1. Jeśli inny, zacznij nową serię.
4. Strzały rozpoznawaj po parze (sesja, numer). Powtórzone pomijaj, a po luce w numeracji wyślij `0x05`.
5. Android 12+: uprawnienia `BLUETOOTH_SCAN` (z `neverForLocation`) i `BLUETOOTH_CONNECT`. Starsze: `ACCESS_FINE_LOCATION`.

## Fałszywe strzały

Akcelerometr nie odróżnia z pewnością strzału od mocnego uderzenia, np. zamka albo odłożenia broni. Dlatego pakiet zawiera szczyt, czas i udział wzdłuż lufy, a eTarget powinien pozwolić usunąć strzał z listy. Pomaga też:
- próg dobrany do broni (menu → **Czulosc**),
- dłuższy martwy czas przy czterotakcie, np. 1000 ms, który pomija przeładowanie zaraz po strzale.

Próg domyślny (5 g) jest wartością startową. Wymaga sprawdzenia na strzelnicy.

---

# Rozszerzenia (wersja 1)

Rozszerzenia są opcjonalne. Podstawowe pakiety, ich długości, UUID i polecenia 0x01–0x07 się nie zmieniły, więc starszy klient działa bez zmian. **Wykrywaj je po obecności charakterystyk**, nie po wersji firmware w Info (nadal 5). Wszystkie pakiety mają najwyżej 20 bajtów, liczby są little-endian.

| Element | UUID | Operacje |
|---|---|---|
| ExtInfo | `7b1e0008-5c3a-4f0e-9a52-6d1f8c2e4b70` | read, notify |
| ShotExt | `7b1e0009-…` | read (ostatni wysłany), notify |
| TimerExt | `7b1e000a-…` | read, notify |
| History | `7b1e000b-…` | notify |

Charakterystyka `7b1e0006-…` i polecenie 0x08 służą diagnostyce i nie są częścią tego protokołu. Nie używaj ich.

## ExtInfo (20 bajtów)

Odczytaj po połączeniu. Notify przychodzi po włączeniu i po każdej zmianie (tolerancja, nowa seria).

| Bajt | Typ | Pole |
|---|---|---|
| 0 | u8 | wersja rozszerzeń (1) |
| 1 | u8 | możliwości: 0x01 ShotExt, 0x02 TimerExt, 0x04 History |
| 2 | u16 | numer sesji, ten sam co w Stanie i Strzale |
| 4 | u32 | identyfikator instalacji: losowy, trwały, zmienia się tylko po pełnym skasowaniu pamięci; 0 = nieznany |
| 8 | u32 | numer uruchomienia: rośnie o 1 przy każdym starcie; 0 = nieznany |
| 12 | u16 | bieżąca tolerancja przechyłu [0,01°] |
| 14 | u16 | numer serii w tym uruchomieniu, od 1 |
| 16 | u16 | ile ms przed strzałem obejmuje History |
| 18 | u8 | próbek na sekundę w History |
| 19 | u8 | dla ilu ostatnich strzałów jest History; 0 = brak |

**Trwały klucz serii** to (instalacja, uruchomienie, numer serii). Sam numer sesji jest losowy i 16-bitowy, więc po restarcie może się powtórzyć.

**Restart a przepełnienie zegara.** Zegar u32 w ms przepełnia się po ok. 49,7 dnia. Zmiana numeru uruchomienia oznacza restart. Cofnięcie zegara przy tym samym numerze uruchomienia oznacza przepełnienie. Różnice czasu licz zawsze modulo 2³²: `(a − b) & 0xFFFFFFFF`.

## ShotExt (20 bajtów)

Wartości są zapisywane w chwili strzału i później się nie zmieniają, także po zmianie ustawień.

| Bajt | Typ | Pole |
|---|---|---|
| 0 | u8 | wersja rozszerzeń (1) |
| 1 | u8 | flagi: 0x01 ocena tolerancji ważna, 0x02 w tolerancji |
| 2 | u16 | numer sesji |
| 4 | u16 | numer strzału |
| 6 | u16 | tolerancja obowiązująca przy strzale [0,01°] |
| 8 | u16 | identyfikator odliczania; 0 = brak |
| 10 | u32 | czas od startu odliczania [ms]; 0xFFFFFFFF = brak |
| 14 | u16 | numer serii w uruchomieniu |
| 16 | u16 | młodsze 16 bitów numeru uruchomienia |
| 18 | u8 | stan: 0 = bez odliczania, 1 = w trakcie, 2 = po upływie czasu |
| 19 | u8 | nastawa odliczania [s]; 0 = brak |

- ShotExt łączy się z Shot przez **(sesja, numer strzału)**.
- Ocena „w tolerancji” używa tego samego kąta co Shot (180–30 ms przed strzałem), przed zaokrągleniem do 0,01°. Warunek: |przechył| ≤ tolerancja. Nie licz jej ponownie z zaokrąglonego kąta.
- Ocena jest nieważna (0x01 = 0), gdy kąt jest nieważny lub niepewny. Wtedy pomiń bit 0x02.

### Przypisanie do odliczania

Decyduje **chwila strzału**, a nie chwila odebrania pakietu. `t` to czas od startu:

| Sytuacja | Stan | Identyfikator |
|---|---|---|
| 0 ≤ t < nastawa | 1, w trakcie | tego odliczania |
| t ≥ nastawa, także dokładnie w chwili końca | 2, po czasie | tego odliczania |
| po ręcznym zatrzymaniu, także w tej samej ms | 0 | 0 |
| po upływie czasu i zmianie nastawy lub trybu | 0 | 0 |
| w tej samej ms co start nowego odliczania | 1, t = 0 | nowego |

Stan 2 trwa bez limitu, aż do nowego startu, zmiany nastawy albo trybu. Strzał oddany przed zatrzymaniem, ale przetworzony po nim, należy do zatrzymanego odliczania.

## TimerExt (20 bajtów)

Opisuje **ostatnie odliczanie**. Notify przychodzi po włączeniu, po każdej zmianie i co 1 s.

| Bajt | Typ | Pole |
|---|---|---|
| 0 | u8 | wersja rozszerzeń (1) |
| 1 | u8 | stan timera, jak w pakiecie Timer (0–3) |
| 2 | u8 | zakończenie: 0 = trwa albo nie było odliczania, 1 = upłynął czas, 2 = zatrzymane ręcznie, 3 = przerwane zmianą trybu |
| 3 | u8 | zarezerwowane |
| 4 | u16 | identyfikator odliczania; 0 = jeszcze nie było |
| 6 | u32 | start według zegara urządzenia [ms] |
| 10 | u32 | koniec [ms]: planowany, a po zatrzymaniu rzeczywisty |
| 14 | u16 | nastawa tego odliczania [s]; 0 = nie było |
| 16 | u16 | młodsze 16 bitów numeru uruchomienia |
| 18 | u16 | numer bieżącej serii |

- Identyfikator rośnie od 1 w ramach uruchomienia. **Nowa seria go nie zeruje.** Trwały klucz to (instalacja, uruchomienie, identyfikator). Po 65535 wraca do 1.
- Przy identyfikatorze 0 pola start, koniec i nastawa nie mają znaczenia.
- Po zatrzymaniu stan to 1 (gotowy), a zakończenie 2.
- Odliczania, które zaczęły się i skończyły podczas przerwy w połączeniu, nie są odtwarzane osobno. Ich identyfikator, nastawę i start (`strzał.chwila − czas_od_startu`) można odzyskać z ShotExt, jeśli padł w nich strzał.

## History: położenie przed strzałem

Na żądanie zwraca do 3 s próbek sprzed strzału, 50 na sekundę. To te same wygładzone kąty co w Stanie, więc nadaje się do uzupełnienia bufora po przerwie BLE.

Polecenie `0x09` + u16 numer strzału (z bieżącej sesji). Kolejność: odpowiedź 4 → nagłówek → próbki → odpowiedź 0.

Nagłówek (18 bajtów):

| Bajt | Typ | Pole |
|---|---|---|
| 0 | u16 | numer strzału |
| 2 | u16 | 0xFFFF = nagłówek |
| 4 | u16 | numer sesji |
| 6 | u16 | liczba próbek (0–150) |
| 8 | u32 | czas pierwszej próbki [ms] |
| 12 | u32 | czas ostatniej próbki [ms] |
| 16 | u8 | nominalna częstotliwość [Hz] |
| 17 | u8 | zarezerwowane |

Próbki: `u16 numer strzału, u16 numer pierwszej próbki, n × {i16 przechył, i16 pochylenie}` [0,01°], n = 1–4. `0x7FFF` = kąt nieważny. Czas próbki `i` wyznacz liniowo między pierwszą a ostatnią.

- Wszystkie próbki są sprzed chwili strzału, więc odrzut ich nie zaburza. Po szybkim poprzednim strzale historia zawiera jednak jego odrzut.
- Próbek jest mniej niż 150 tuż po włączeniu albo po zgubieniu danych z czujnika.
- Jeśli po odpowiedzi 0 brakuje próbek, wyślij 0x09 ponownie.
- Pobieranie trwa ok. 0,2 s lub dłużej, zależnie od telefonu. W tym czasie Stan, Timer i Strzały działają dalej.

## Nowe polecenia

| Kod | Argument | Działanie |
|---|---|---|
| 0x09 | u16 numer strzału | pobierz History. Status 2: trwa inne pobieranie, 3: brak danych albo notify History wyłączone |
| 0x0A | u16 sesja, u16 ostatni odebrany numer | **bezpieczna nowa seria**: jak 0x06, ale tylko gdy sesja i liczba strzałów się zgadzają. Inaczej status 3 i nic się nie zmienia |

Statusy są te same co dla poleceń podstawowych. Starszy firmware odpowiada na te kody statusem 1. Nieznane statusy traktuj jak błąd. Zapis dłuższy niż 8 bajtów jest ignorowany bez odpowiedzi.

## Nowa seria: 0x06 i 0x0A

- Licznik strzałów wraca do 0, sesja i numer serii się zmieniają.
- **Odliczanie trwa dalej** z tym samym identyfikatorem. Strzały nowej serii mogą do niego należeć.
- **Bufor poprzedniej serii znika natychmiast**, razem z ShotExt i History. Nie da się go odzyskać przez 0x05.
- 0x06 nie sprawdza, czy strzały odebrano. Jeśli stick nie zdążył ich wysłać, przepadają.

Bezpieczny przebieg: porównaj liczbę strzałów ze Stanu z zapisanymi, brakujące pobierz przez 0x05, potrzebne History przez 0x09, a potem wyślij 0x0A z bieżącą sesją i ostatnim numerem (0, gdy nie było strzałów). Status 3 oznacza, że doszedł strzał: pobierz go i powtórz. Strzał wykrywany właśnie w chwili polecenia (okno 40 ms) trafi do nowej serii.

## Kolejność subskrypcji

1. Odczytaj Info i, jeśli jest, ExtInfo.
2. Włącz notify kolejno: Polecenie, ExtInfo, ShotExt, Strzał, TimerExt, Timer, History, Stan. ShotExt **przed** Strzałem, żeby pierwszy strzał nie przyszedł bez rozszerzenia.
3. Porównaj klucz serii. Jeśli jest ten sam, wyślij 0x05 z numerem ostatni znany + 1.

## Kolejność, duplikaty i braki

- Dla każdego strzału przychodzi najpierw Shot, potem jego ShotExt, a dopiero po nich następny strzał. Dotyczy to też 0x05. Między nimi mogą pojawić się pakiety z innych charakterystyk.
- 0x05 odsyła Shot i ShotExt identyczne jak za pierwszym razem, bajt w bajt. Odpowiedź 0 przychodzi **przed** strzałami.
- Powtórzone pakiety pomijaj po (klucz serii, numer).
- W pamięci są 64 ostatnie strzały. Jeśli po 0x05 pierwszy numer jest większy od żądanego, wcześniejsze przepadły.
- Shot bez ShotExt przez ponad 2 s: pokaż strzał, oznacz rozszerzenie jako nieznane i wyślij 0x05 z jego numerem. Nie zakładaj wartości domyślnych.
- Bufory są w RAM: wyłączenie, restart i nowa seria je kasują.

## Częstotliwość Stanu i pamięć

- 0x07 ustawia częstotliwość **docelową**. Rysowanie ekranu może przesunąć pojedynczy pakiet o ok. 20 ms, a następny wyrównuje rytm, dlatego czas próbki bierz z pola zegara, nie z chwili odbioru.
- Telefon odbiera pakiety paczkami, co odstęp połączenia. Przy 50 Hz poproś w Androidzie o `CONNECTION_PRIORITY_HIGH`.
- Gdy bufory radia są pełne, pakiet Stanu przepada, a Shot, ShotExt, Timer, TimerExt i History są ponawiane. Odpowiedzi na polecenia nie są ponawiane: po 2 s bez odpowiedzi powtórz polecenie.
- Do analizy 3 s przed strzałem wystarczy 25 Hz. Przy luce większej niż 100 ms pobierz History.
- Pamięć: 64 strzały z ShotExt i History zajmują ok. 41 kB. Bez pamięci PSRAM History obejmuje 8 strzałów, a aktualną liczbę podaje ExtInfo.

## Przykładowe pakiety

| Pakiet | HEX | Oczekiwany wynik (wartości surowe) |
|---|---|---|
| Stan | `011b5c4a19440c00dcff9c0105005800` | wersja=1, flagi=0x1b, sesja=0x4a5c, zegar=803865, przechyl=-36, pochylenie=412, strzaly=5, bateria=88 |
| Strzał | `01095c4a19440c000500dcff9c019a06094c` | wersja=1, flagi=0x9, sesja=0x4a5c, zegar=803865, numer=5, przechyl=-36, pochylenie=412, szczyt=1690, czas=9, wzdluz=76 |
| Timer | `01023c440c00545001007800` | wersja=1, stan=2, zegar=803900, zostalo=86100, nastawa=120 |
| ExtInfo | `01075c4a07e2319c2a00000032000200b80b3240` | wersja=1, mozliwosci=0x7, sesja=0x4a5c, instalacja=0x9c31e207, uruchomienie=42, tolerancja=50, seria=2, historia_ms=3000, hz=50, strzalow=64 |
| ShotExt, w trakcie | `01035c4a0500320003004984000002002a000178` | wersja=1, flagi=0x3, sesja=0x4a5c, numer=5, tolerancja=50, odliczanie=3, od_startu=33865, seria=2, uruchomienie=42, stan=1, nastawa=120 |
| ShotExt, dokładnie na końcu | `01015c4a060019000300c0d4010002002a000278` | wersja=1, flagi=0x1, sesja=0x4a5c, numer=6, tolerancja=25, odliczanie=3, od_startu=120000, seria=2, uruchomienie=42, stan=2, nastawa=120 |
| ShotExt, bez odliczania, ocena nieważna | `01005c4a070032000000ffffffff02002a000000` | wersja=1, flagi=0x0, sesja=0x4a5c, numer=7, tolerancja=50, odliczanie=0, od_startu=4294967295, seria=2, uruchomienie=42, stan=0, nastawa=0 |
| TimerExt, odlicza | `010200000300d0bf0b0090940d0078002a000200` | wersja=1, stan=2, zakonczenie=0, odliczanie=3, start=770000, koniec=890000, nastawa=120, uruchomienie=42, seria=2 |
| TimerExt, zatrzymany ręcznie | `010102000400a0bb0d00d9eb0d003c002a000200` | wersja=1, stan=1, zakonczenie=2, odliczanie=4, start=900000, koniec=912345, nastawa=60, uruchomienie=42, seria=2 |
| TimerExt, przepełnienie zegara | `010200000900f0d8ffff204e00001e002a000200` | wersja=1, stan=2, zakonczenie=0, odliczanie=9, start=4294957296, koniec=20000, nastawa=30, uruchomienie=42, seria=2 |
| History, nagłówek | `0500ffff5c4a96005c380c0000440c003200` | numer=5, znacznik=0xffff, sesja=0x4a5c, probek=150, pierwsza=800860, ostatnia=803840, hz=50 |
| History, 2 ostatnie próbki | `05009400e1ff9201ff7fff7f` | numer=5, od=148, przechyl1=-31, pochylenie1=402, przechyl2=32767, pochylenie2=32767 |

W przykładzie z przepełnieniem koniec jest liczbowo mniejszy od startu, a różnica modulo 2³² daje 30000 ms, czyli `0x7530`.

## Co przetestowano

**Na sticku (StickS3), przez port USB:**
- start nowej wersji, zachowanie ZERO, czujnik w trybie szybkim, pamięć na 64 strzały z History,
- numer uruchomienia rośnie po każdym restarcie,
- rytm Stanu przy celu 50 Hz: 49,9–50,2 okresu/s, najdłuższy obieg pętli 21–22 ms, bez zgubionych próbek czujnika po starcie. Pomiar bez podłączonego telefonu, więc dotyczy firmware, a nie transmisji.

**Tylko programowo (`test/host`, prawdziwy kod modułów na komputerze):**
- przypisanie strzału: dwa odliczania, granica końca, ręczny reset, zmiana trybu,
- przepełnienie zegara u32 w odliczaniu, historii i wykrywaniu strzału,
- zerwanie połączenia, także między Shot a ShotExt, ponowne odtwarzanie, pełne bufory radia, ponad 64 strzały, klient bez rozszerzeń,
- wszystkie przykłady HEX z tego dokumentu.

**Na sticku przez Bluetooth (`tools/ble_test.py`, odbiornik: Mac):**

| Cel | Odebrano | Największa luka między pakietami (zegar sticka) |
|---|---|---|
| 10 Hz | 10,0 Hz | 119 ms |
| 25 Hz | 25,2 Hz | 60 ms |
| 50 Hz | 50,1 Hz | 36 ms |

Pomiar po ok. 10 s, równolegle z pakietami Timer i TimerExt, poleceniami 0x05 i odtwarzaniem strzałów. Potwierdzono też: kolejność Shot → ShotExt, komplet rozszerzeń, przypisanie do odliczania, History (150 próbek), odmowę 0x0A, status 1 dla nieznanego polecenia odtworzenie strzałów po przerwie (stare bez zmian, nowe dosłane) oraz brak przypisania strzałów po ręcznym zatrzymaniu timera. Wynik końcowy: 18/18.

**Jeszcze niesprawdzone na sprzęcie:** udane 0x0A, przepełnienie zegara, telefon z Androidem i prawdziwe strzały.
