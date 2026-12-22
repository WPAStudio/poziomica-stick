# Wysyłanie projektu na GitHub: logowanie, wgranie, wylogowanie

Wszystko robi jeden skrypt, **`github_upload.sh`**, w głównym folderze projektu:

1. loguje do GitHuba przez przeglądarkę (hasło wpisujesz tylko na github.com),
2. wysyła kod do repozytorium `poziomica-stick` (jeśli go nie ma, tworzy **prywatne**),
3. publikuje **Release v05** z wgrywarkami dla Maca i Windows oraz plikami firmware do pobrania,
4. **wylogowuje** i unieważnia token. Robi to także wtedy, gdy po drodze wystąpi błąd.

Po zakończeniu na komputerze nie zostaje żaden aktywny dostęp do twojego konta.

> Obrazki pokazują przykładowy przebieg. W miejscu `twoj-login` zobaczysz nazwę swojego konta, a kod logowania będzie inny.

---

## Przed pierwszym razem

Potrzebne są **konto na github.com** i program **GitHub CLI**. Na tym Macu jest już zainstalowany. Na innym komputerze:

```bash
brew install gh
```

## Krok 1. Uruchom skrypt

Otwórz **Terminal** (Finder → Programy → Narzędzia → Terminal) i wpisz:

```bash
cd ~/Work/Poziomica-Stick
```

```bash
./github_upload.sh
```

![Uruchomienie skryptu](img/github-start.png)

Repozytorium może mieć inną nazwę: `./github_upload.sh moja-nazwa`.

## Krok 2. Logowanie

![Logowanie](img/github-login.png)

1. Na pytanie **„Authenticate Git with your GitHub credentials?”** naciśnij **Enter** (Yes).
2. Skrypt pokaże **jednorazowy kod**, np. `1A2B-3C4D`, i od razu skopiuje go do schowka.
3. Naciśnij **Enter**. Otworzy się przeglądarka ze stroną **github.com/login/device**.
4. W przeglądarce:
   - zaloguj się na swoje konto GitHub, jeśli trzeba,
   - wklej kod (**Cmd+V**) i kliknij **Continue**,
   - kliknij zielony przycisk **Authorize github**,
   - jeśli GitHub poprosi o potwierdzenie (kod z aplikacji, SMS lub hasło), potwierdź.
5. Wróć do Terminala. Pojawi się **„✓ Logged in as …”**.

> Strona do wpisania kodu musi mieć adres **https://github.com/login/device**. Nie wpisuj kodu nigdzie indziej.

## Krok 3. Wysłanie kodu (automatycznie)

![Wysłanie kodu](img/github-push.png)

Skrypt wysyła wszystkie wersje (v01–v05), modele 3D i dokumentację. Pomija pliki robocze (`.pio`, `build`, `dist`) i źródłowe nagranie głosu (`audio/`).
Jeśli repozytorium już istnieje, wysyła tylko zmiany i nie zmienia jego widoczności.

## Krok 4. Release z wgrywarką (automatycznie)

![Release](img/github-release.png)

Na stronie **Releases** repozytorium pojawi się wersja **v05** z plikami:
- `Wgrywarka-Poziomicy-mac.zip`: program do wgrywania (Mac Intel i Apple),
- `Wgrywarka-Poziomicy-windows.exe`: program do wgrywania (Windows 10/11),
- `sticktimer-app.bin`, `sticktimer-factory.bin`: firmware.

Ten link wysyłasz osobom, które mają wgrać firmware. Repozytorium jest **publiczne**, więc pobrać może każdy. Dotyczy to też wszystkiego, co wysyłasz: nie zapisuj w nim haseł ani prywatnych danych.

## Krok 5. Wylogowanie (automatycznie)

![Wylogowanie](img/github-logout.png)

Skrypt wylogowuje i unieważnia token. `gh auth status` potwierdza: „You are not logged into any GitHub hosts”.

---

## Kolejne wysyłki (po zmianach)

Skrypt wysyła tylko zapisane zmiany. Jeśli coś zmieniłeś, najpierw je zapisz (commit), a potem uruchom skrypt jeszcze raz:

```bash
git add -A && git commit -m "Opis zmian"
```

```bash
./github_upload.sh
```

![Zapisanie zmian i ponowna wysyłka](img/github-dirty.png)

Przy kolejnej wysyłce Release v05 dostaje aktualne pliki: stare zostają zastąpione.

Po zmianie firmware zbuduj ponownie obie wgrywarki. Skrypt zatrzyma się, jeśli są nieaktualne:
- **Mac:** `bash v05/tools/build_app_mac.sh`
- **Windows:** na GitHubie **Actions → Wgrywarka Windows → Run workflow**, pobierz wynik i zapisz jako `v05/dist/Wgrywarka-Poziomicy-windows.exe`

## Gdy coś pójdzie nie tak

| Komunikat | Co zrobić |
|---|---|
| `Brak GitHub CLI` | `brew install gh` |
| `Są niezapisane zmiany` | zapisz je: `git add -A && git commit -m "Opis"` |
| `permission denied: ./github_upload.sh` | `chmod +x github_upload.sh` |
| przeglądarka się nie otworzyła | wejdź ręcznie na https://github.com/login/device i wklej kod |
| przerwałeś skrypt (Ctrl+C) | wyloguj ręcznie: `gh auth logout` |

## Odtworzenie obrazków

Obrazki z tej instrukcji i podglądy ekranów w README powstają z plików w `docs/render/`:

```bash
bash docs/render/render.sh
```
