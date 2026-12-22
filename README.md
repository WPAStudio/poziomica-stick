# Poziomica anti-cant + mówiący timer — M5Stack StickS3

**Polski** | [English](README.en.md)

[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20me%20a%20coffee-FFDD00?style=for-the-badge&logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/WPAStudio)

Elektroniczna poziomica (anti-cant) montowana na broni, z opcjonalnym mówiącym timerem.
Urządzenie: **M5Stack StickS3 (K150)**, montaż na szynie Picatinny (modele 3D w `model/`).

Kolor ekranu: **zielony** = broń w poziomie, **czerwony** = przechył w lewo, **niebieski** = przechył w prawo.

![Tryby pracy](docs/img/ekrany-tryby.png)

![Menu, kalibracja i ZERO](docs/img/ekrany-menu.png)

<sub>Podgląd ekranów wygenerowany według kodu firmware (`docs/render/`), w rzeczywistej rozdzielczości 135×240.</sub>

## Pobieranie i wgrywanie

**Mac:** w zakładce **[Releases](../../releases)** pobierz **`Wgrywarka-Poziomicy-mac.zip`**, rozpakuj i uruchom.
Nie trzeba niczego instalować, a firmware jest wbudowany w program.

**Windows:** nie ma jeszcze gotowego programu `.exe`. Zainstaluj Pythona 3, pobierz repozytorium (**Code → Download ZIP**), rozpakuj je i uruchom `v04\tools\wgrywarka-python-windows.bat`. [Instrukcja krok po kroku](v04/README.md#wgranie-firmware--program-wgrywarka-poziomicy).

W programie:

1. Wybierz firmware: **aktualizacja** zachowuje ustawienia i ZERO, **pełna instalacja** je kasuje.
2. Podłącz StickS3 kablem USB-C. Program sam je wykryje.
3. Kliknij **Wgraj**.

Szczegóły, obsługa przycisków, menu i kalibracja są w [v04/README.md](v04/README.md).

## Wersje

| Folder | Co nowego |
|---|---|
| [`v05/`](v05/) | **działa z eTarget** przez Bluetooth: przechył, pochylenie i wykrywanie strzałów; przed testem na strzelnicy ([protokół](v05/BLE.md)) |
| [`v04/`](v04/) | **aktualna** – tryb „sama poziomica” z paskiem pól, jasność, kalibracja z menu, wgrywarka .app |
| [`v03/`](v03/) | menu ustawień, tolerancja, autowyłączenie |
| [`v02/`](v02/) | głos ElevenLabs |
| [`v01/`](v01/) | pierwsza wersja: poziomica + mówiący timer |
| [`model/`](model/) | uchwyt na szynę Picatinny (OpenSCAD + STL) |

## Budowanie

- Firmware: [PlatformIO](https://platformio.org), w folderze wersji uruchom `pio run`.
- Wgrywarka dla Maca: `bash v04/tools/build_app_mac.sh`. Na Windows: `v04\tools\build_exe_windows.bat`.
- Podgląd ekranów do README: `bash docs/render/render.sh`.

## Wysyłanie na GitHub

Skrypt [`github_upload.sh`](github_upload.sh) loguje do GitHuba, wysyła kod, publikuje Release z wgrywarką i wylogowuje.
Instrukcja krok po kroku ze zrzutami: [docs/GITHUB.md](docs/GITHUB.md).

## Wsparcie

Jeśli projekt Ci się przydał, [postaw mi kawę](https://buymeacoffee.com/WPAStudio) ☕

## Licencja

[MIT](LICENSE)
