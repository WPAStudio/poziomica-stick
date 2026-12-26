## Poziomica v06 – M5Stack StickS3

![Pięć trybów ekranu](https://raw.githubusercontent.com/WPAStudio/poziomica-stick/main/docs/img/ekrany-v06.png)

**Nowości: pięć trybów ekranu**
1. **Poziomica**: cały ekran w jednym kolorze
2. **Poziomica + klocki** (domyślny)
3. **Timer**: same duże cyfry
4. **Poziomica + timer**
5. **Klocki + timer**

Tryb zmienisz w menu, w pozycji **Tryb**. Aktualizacja z v05 zachowuje ustawienia, ZERO i dotychczasowy tryb. Połączenie z eTarget działa jak w v05.

> **Wykrywania strzałów nie sprawdzono jeszcze na strzelnicy**, a progi czułości są szacunkowe.

**Pliki**
| Plik | Do czego |
|---|---|
| `Wgrywarka-Poziomicy-windows.exe` | program do wgrywania dla Windows 10/11 (64-bit), firmware w środku |
| `Wgrywarka-Poziomicy-mac.zip` | program do wgrywania dla Maca (Intel i Apple Silicon), firmware w środku |
| `sticktimer-app.bin` | aktualizacja, zachowuje ustawienia i ZERO (adres 0x10000) |
| `sticktimer-factory.bin` | pełna instalacja, **kasuje** ustawienia i ZERO (adres 0x0) |

**Po aktualizacji z v04 lub starszej wyzeruj poziomicę ponownie**, bo czujnik pracuje w innym trybie.

Programy nie są podpisane cyfrowo, więc system pokaże ostrzeżenie. Windows: **Więcej informacji → Uruchom mimo to**. Mac: **Ustawienia systemowe → Prywatność i ochrona → Otwórz mimo to**.

Instrukcja: [v06/README.md](https://github.com/WPAStudio/poziomica-stick/blob/main/v06/README.md)

---

**English:** v06 adds five screen modes: level, level + segments (default), timer only, level + timer, segments + timer. Updating from v05 keeps settings, ZERO and the current mode; set ZERO again after updating from v04 or older. Shot detection has not been verified at the range yet. The flashers are unsigned, so your system will show a warning. [Manual](https://github.com/WPAStudio/poziomica-stick/blob/main/v06/README.en.md)
