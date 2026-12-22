# Protokół BLE: poziomica ↔ eTarget (wersja 1)

**Polski** | [English](BLE.en.md)

Poziomica jest urządzeniem peryferyjnym (serwer GATT). Rozgłasza się jako `Poziomica-XXXX` i przyjmuje jedno połączenie naraz. Parowanie nie jest potrzebne. Liczby są **little-endian**, a pakiety mają najwyżej 20 bajtów, więc zmiana MTU nie jest konieczna.

Szukaj po UUID usługi, nie po nazwie.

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
| 0x06 | – | nowa seria: licznik od zera, nowy numer sesji |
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
