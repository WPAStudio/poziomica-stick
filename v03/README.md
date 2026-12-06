# Anti-cant + mówiący timer — M5Stack StickS3 (K150)

## Wgranie gotowego pliku

1. Podłącz StickS3 kablem USB-C.
2. Tryb wgrywania: **przytrzymaj przycisk zasilania, aż zamiga zielona dioda**, puść.
3. W Terminalu (w tym folderze):
```bash
ls /dev/cu.usbmodem*
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0x0 firmware/sticktimer-factory.bin
```
(zamień `XXXX` na numer z `ls`). Po wgraniu kliknij raz przycisk zasilania.

## Obsługa

| Przycisk | Akcja |
|---|---|
| **KEY1** (przód), krótko | start odliczania; w trakcie: stop i reset |
| **KEY1** przytrzymaj | głośność: następny poziom 1→5, po 5 cisza (pasek na ekranie) |
| **KEY2** (bok), krótko | zmiana czasu 120 → 90 → 60 → 30 s (mówi wybrany czas) |
| **KEY2** trzymaj 3 s | ZERO poziomicy (pole mignie na biało, dwa piknięcia) |
| **KEY1 + KEY2** razem 1,5 s | menu ustawień (KEY2 = dalej, KEY1 = zmień) |
| Zasilanie: 1× / 2× | włącz (reset) / wyłącz |

**Autowyłączenie:** po 10 min bez naciśnięcia przycisku, gdy timer nie odlicza i urządzenie się nie rusza (dwa niskie piknięcia). Włączasz ponownie przyciskiem zasilania.

**Głośność:** poziom 5 jest bardzo głośny — przy zasilaniu z baterii, jeśli urządzenie się zrestartuje przy komunikacie, zejdź na 4.

**Poziomica:** zielony = poziom (domyślnie ±2°), czerwony = odchylenie w lewo, niebieski = w prawo.

**Głos:** na starcie mówi czas, potem co 30 s (90, 60, 30 sekund), od 10 s co sekundę aż do „zero”.

## Ustawienia (menu)
Oś lufy (Z = ekran do strzelca, Y = dłuższy bok wzdłuż lufy, X = krótszy bok), Kierunek (zamienia czerwony z niebieskim), Tolerancja (0.25/0.5/1/2°), Głośność (0–5), Ekran (obrót 180°), Usuń ZERO.

**Pierwsze użycie:** wypoziomuj broń → ZERO → przechyl w lewo: ma być czerwony. Jeśli niebieski, w menu zmień Kierunek.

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
