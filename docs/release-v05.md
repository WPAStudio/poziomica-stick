## Poziomica v05 – M5Stack StickS3

**Nowości**
- **Bluetooth**: przechył lewo/prawo, pochylenie przód/tył, wykryte strzały i czas timera na żywo w telefonie. Opis dla programistów: [BLE.md](https://github.com/WPAStudio/poziomica-stick/blob/main/v05/BLE.md).
- **Wykrywanie strzału** z regulacją czułości w menu (**Czulosc**, 2–12 g). Na początek: 3 g dla bocznego zapłonu, 8 g dla centralnego.
- **Wgrywarka także dla Windows**, bez instalowania Pythona.

> Bluetooth sprawdzono na urządzeniu z Makiem jako odbiornikiem. **Wykrywania strzałów nie sprawdzono jeszcze na strzelnicy**, a podane progi są szacunkowe.

**Pliki**
| Plik | Do czego |
|---|---|
| `Wgrywarka-Poziomicy-windows.exe` | program do wgrywania dla Windows 10/11 (64-bit), firmware w środku |
| `Wgrywarka-Poziomicy-mac.zip` | program do wgrywania dla Maca (Intel i Apple Silicon), firmware w środku |
| `sticktimer-app.bin` | aktualizacja, zachowuje ustawienia i ZERO (adres 0x10000) |
| `sticktimer-factory.bin` | pełna instalacja, **kasuje** ustawienia i ZERO (adres 0x0) |

**Po aktualizacji z v04 wyzeruj poziomicę ponownie**, bo czujnik pracuje w innym trybie.

Programy nie są podpisane cyfrowo, więc system pokaże ostrzeżenie. Windows: **Więcej informacji → Uruchom mimo to**. Mac: **Ustawienia systemowe → Prywatność i ochrona → Otwórz mimo to**.

Instrukcja: [v05/README.md](https://github.com/WPAStudio/poziomica-stick/blob/main/v05/README.md)

---

**English:** v05 adds Bluetooth (cant, pitch, detected shots, timer), adjustable shot sensitivity and a Windows flasher. Shot detection has not been verified at the range yet. Set ZERO again after updating from v04. The flashers are unsigned, so your system will show a warning. [Manual](https://github.com/WPAStudio/poziomica-stick/blob/main/v05/README.en.md)
