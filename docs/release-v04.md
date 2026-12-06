## Poziomica v04 – M5Stack StickS3

**Nowości**
- Dwa tryby: **Poziomica** (cały ekran w kolorze + pasek 5 lub 3 pól) oraz **Poziomica + timer**. Wybór przy pierwszym uruchomieniu, zapamiętany, zmiana w menu.
- **Regulacja jasności** (20–100 %), w trybie Poziomica także krótkim KEY1.
- **Kalibracja** z menu z podglądem przechyłu; ZERO mierzone dopiero po puszczeniu przycisku (1 s spokoju + 1 s uśredniania), z wykrywaniem ruchu.
- Poprawki utraty kalibracji: menu startuje na „Wyjdź”, stan ZERO „inna oś”, ZERO zablokowane w trakcie odliczania.

**Pliki**
| Plik | Do czego |
|---|---|
| `Wgrywarka-Poziomicy-mac.zip` | program do wgrywania dla Maca (Intel i Apple M1–M4), firmware w środku |
| `sticktimer-app.bin` | aktualizacja – zachowuje ustawienia i ZERO (adres 0x10000) |
| `sticktimer-factory.bin` | pełna instalacja – **kasuje** ustawienia i ZERO (adres 0x0) |

Instrukcja: `v04/README.md`.
