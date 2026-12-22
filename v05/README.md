# Anti-cant + mówiący timer v05 — M5Stack StickS3 (K150)

**Polski** | [English](README.en.md)

> v05 działa na urządzeniu i łączy się z eTarget (Bluetooth, położenie, reakcja na stuknięcia), ale **nie była jeszcze sprawdzona na strzelnicy**. Sprawdzona wersja to [v04](../v04/).

**Nowe w v05:** połączenie BLE z programem eTarget. Urządzenie wysyła przechył lewo/prawo, pochylenie przód/tył i wykryte strzały. Opis dla programisty: [BLE.md](BLE.md).

- Bluetooth jest domyślnie włączony. Po połączeniu na ekranie widać **BT** i liczbę strzałów. Napis po strzale na chwilę zmienia kolor.
- Aktualizacja z v04 zachowuje ustawienia i ZERO. Czujnik pracuje jednak w innym trybie, więc **po aktualizacji wyzeruj poziomicę ponownie**.
- W trybie **Poziomica + timer** do telefonu trafia też stan i pozostały czas timera.
- Dopóki eTarget jest połączony, autowyłączenie nie działa.

### Sprawdzenie bez eTarget
Program na Maca pokazuje dane na żywo (wymaga [uv](https://docs.astral.sh/uv/)):
```bash
uv run tools/ble_podglad.py
```
Na telefonie można użyć aplikacji nRF Connect.

## Wgranie firmware — program „Wgrywarka Poziomicy”

Na Macu nie trzeba instalować Pythona ani niczego innego. Program dostępny w [Releases](../../../releases) ma wbudowany firmware **v04**. Aby wgrać v05, wybierz w nim **Inny plik…** i wskaż `v05/firmware/sticktimer-app.bin` z pobranego repozytorium.

- **Mac** (Intel i Apple M1–M4, jedna wersja dla obu): `Wgrywarka Poziomicy.app` (rozpakuj `Wgrywarka-Poziomicy-mac.zip`). Program nie jest podpisany przez Apple, więc przy pierwszym uruchomieniu:
  - macOS 15 (Sequoia) i nowsze: kliknij dwukrotnie → **Gotowe**, potem **Ustawienia systemowe → Prywatność i ochrona**, na dole **Otwórz mimo to** i potwierdź,
  - starsze macOS: prawy przycisk na programie → **Otwórz** → **Otwórz**.
- **Windows:** gotowego pliku `.exe` nie ma w Releases. Ten sam program uruchomisz przez Pythona:
  1. Zainstaluj [Pythona 3](https://www.python.org/downloads/) i zaznacz przy tym **Add python.exe to PATH**.
  2. Na stronie repozytorium wybierz **Code → Download ZIP** i rozpakuj całe archiwum.
  3. Kliknij dwukrotnie `v05\tools\wgrywarka-python-windows.bat`. Pierwsze uruchomienie wymaga internetu, bo pobiera esptool. Jeśli pojawi się „System Windows ochronił ten komputer”: **Więcej informacji** → **Uruchom mimo to**.

Obsługa:
1. **Firmware**: wybierz z listy (domyślnie „aktualizacja”) albo „Inny plik…”. Pod listą widać, czy plik zachowa ustawienia i ZERO, czy je skasuje.
2. **Urządzenie**: podłącz StickS3 kablem USB-C. Program sam je wykryje i pokaże „● Podłączone”.
3. Kliknij **Wgraj**. Po „Gotowe!” urządzenie uruchomi się samo.

Jeśli wgrywanie się nie uda: przytrzymaj przycisk zasilania, aż zamiga zielona dioda, puść go i kliknij **Wgraj** jeszcze raz.

Nowszy plik `.bin` możesz też położyć w folderze `firmware` obok programu. Pojawi się wtedy na liście bez przebudowy programu.

### Budowanie programu (dla autora)
- Mac: `bash tools/build_app_mac.sh` → `dist/Wgrywarka Poziomicy.app` (universal2: Intel + Apple Silicon) i `dist/Wgrywarka-Poziomicy-mac.zip`. Wymaga Pythona z python.org (universal2).
- Windows (na komputerze z Windows i Pythonem 3): dwuklik `tools\build_exe_windows.bat` → `dist\Wgrywarka Poziomicy.exe`
- Bez budowania, z Pythonem: `tools/wgrywarka-python-mac.command` / `tools\wgrywarka-python-windows.bat`

## Wgranie gotowego pliku z Terminala

1. Podłącz StickS3 kablem USB-C.
2. Tryb wgrywania: **przytrzymaj przycisk zasilania, aż zamiga zielona dioda**, puść.
3. W Terminalu (w tym folderze) sprawdź port:
```bash
ls /dev/cu.usbmodem*
```
4. Wgraj **jedną** z dwóch wersji (zamień `XXXX` na numer z `ls`):

**Aktualizacja, zachowuje ustawienia i ZERO** (zalecane, gdy na urządzeniu jest już ten program):
```bash
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0x10000 firmware/sticktimer-app.bin
```

**Pierwsza instalacja, pełny obraz:**
```bash
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0x0 firmware/sticktimer-factory.bin
```
> Pełny obraz **kasuje wszystkie ustawienia, w tym ZERO poziomicy**. Po jego wgraniu urządzenie zapyta o tryb, a poziomicę trzeba wyzerować od nowa.

Po wgraniu kliknij raz przycisk zasilania.

## Tryby

Przy pierwszym uruchomieniu urządzenie pyta o tryb (KEY2 zmienia, KEY1 zatwierdza). Wybór zostaje zapamiętany. Zmienisz go później w menu, w pozycji **Tryb**.

- **Poziomica**: cały ekran w kolorze, a u góry (1/5 ekranu) pasek 5 lub 3 pól. Środkowe pole świeci na zielono, gdy broń jest w poziomie. Przy przechyle zapalają się pola w stronę przechyłu: pierwsze po przekroczeniu tolerancji, drugie po przekroczeniu 2× tolerancji (przy 5 polach).
- **Poziomica + timer**: ekran jak dotychczas, czyli poziomica u góry i mówiący timer na dole.

## Obsługa

| Przycisk | Poziomica | Poziomica + timer |
|---|---|---|
| **KEY1** (przód), krótko | jasność ekranu (następny poziom) | start odliczania; w trakcie: stop i reset |
| **KEY1** przytrzymaj | głośność pisków 1→5, po 5 cisza | głośność 1→5, po 5 cisza |
| **KEY2** (bok), krótko | — | zmiana czasu 120 → 90 → 60 → 30 s |
| **KEY2** trzymaj 3 s | ZERO poziomicy | ZERO poziomicy (nie działa w trakcie odliczania) |
| **KEY1 + KEY2** razem 1,5 s | menu ustawień | menu ustawień |
| Zasilanie: 1× / 2× | włącz (reset) / wyłącz | włącz (reset) / wyłącz |

**Autowyłączenie:** po 10 min bez naciśnięcia przycisku, gdy timer nie odlicza, urządzenie się nie rusza i eTarget nie jest połączony (dwa niskie piknięcia). Włączasz ponownie przyciskiem zasilania.

**Głośność:** poziom 5 jest bardzo głośny. Jeśli przy zasilaniu z baterii urządzenie restartuje się przy komunikacie, zejdź na 4.

**Głos** (tylko tryb z timerem): na starcie mówi czas, potem co 30 s (90, 60, 30 sekund), a od 10 s co sekundę aż do „zero”.

## Kalibracja (ZERO)

Są dwa sposoby:
- **Menu → Kalibracja**: ekran pokazuje aktualny przechył w stopniach. Ustaw broń poziomo i naciśnij KEY1. Po zapisaniu odczyt powinien pokazywać około 0,00, co pozwala od razu sprawdzić wynik. KEY2 zamyka ekran.
- **KEY2 trzymany 3 s** z ekranu głównego.

W obu przypadkach pomiar zaczyna się **po puszczeniu przycisku**: najpierw 1 s spokoju, potem 1 s uśredniania (na ekranie widać „NIE RUSZAJ”). Dzięki temu nacisk palca nie przekrzywia odczytu. Jeśli urządzenie się poruszy, pojawi się „RUCH!” i trzeba powtórzyć.

Wskazówki:
- Zeruj w docelowym uchwycie i przy kącie lufy zbliżonym do strzeleckiego.
- Przy tolerancji 0,25–0,5° wyzeruj ponownie po dużej zmianie temperatury (np. po wyniesieniu z domu na zimno).
- ZERO jest powiązane z ustawioną osią lufy. Po zmianie **Osi lufy** w menu przy „Usuń ZERO” zobaczysz „inna os”, co oznacza, że ZERO nie jest używane. Wróć do poprzedniej osi albo wyzeruj ponownie.

**Pierwsze użycie:** wypoziomuj broń → ZERO → przechyl w lewo: ma być czerwony. Jeśli jest niebieski, w menu zmień **Kierunek**.

## Ustawienia (menu)
Menu otwiera się na pozycji **Wyjdź**. KEY2 przechodzi dalej, KEY1 zmienia wartość. Menu przewija się, a w prawym górnym rogu widać numer pozycji.

| Pozycja | Wartości |
|---|---|
| Tryb | Poz (sama poziomica) / P+T (poziomica + timer) |
| Kalibracja | otwiera ekran kalibracji |
| Jasnosc | 20 / 40 / 60 / 80 / 100 % |
| Pasek | 5 lub 3 pola (tryb Poziomica) |
| Os lufy | Z = ekran do strzelca, Y = dłuższy bok wzdłuż lufy, X = krótszy bok |
| Kierunek | zamienia czerwony z niebieskim |
| Tolerancja | 0.25 / 0.5 / 1 / 2° |
| Glosnosc | 0–5 |
| Ekran | obrót 180° |
| Usun ZERO | stan: jest / brak / inna os; KEY1 usuwa |
| Bluetooth | zal / wyl |
| Czulosc | próg wykrycia strzału: 2 / 3 / 4 / 5 / 6 / 8 / 10 / 12 g. Mniej g = czulej. „brak” = czujnik nie działa w trybie szybkim |
| Wyjdz | zamyka menu |

### Dobór czułości do broni
Wartości startowe (do sprawdzenia na strzelnicy):
- **boczny zapłon**: 3 g,
- **centralny zapłon**: 8 g.

Jeśli strzały nie są liczone, wybierz mniej g. Jeśli licznik reaguje na zamek lub odkładanie broni, wybierz więcej. Ustawienie zostaje zapamiętane, więc zmień je przy przełożeniu poziomicy na inną broń. Zmiany w liczniku widać na ekranie tylko po połączeniu przez Bluetooth.

## Głos „Zosia” z Maca (lepsza jakość)
Wbudowane są komunikaty z ElevenLabs (folder `voice/`). Żeby podmienić je na polski głos macOS:
1. Ustawienia systemowe → Dostępność → Treść mówiona → Głos systemowy → Zarządzaj głosami → pobierz **Zosia** (polski).
2. W folderze projektu:
```bash
bash tools/gen_voice_mac.sh
pip3 install platformio      # jeśli jeszcze nie masz
pio run -t upload
```
Można też nagrać własne pliki WAV (16 kHz, mono) do folderu `voice/` i uruchomić `python3 tools/wav2h.py`.

`pio run -t upload` wgrywa tylko aplikację, więc ustawienia i ZERO zostają.
