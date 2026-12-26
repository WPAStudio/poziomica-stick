# Anti-cant level + talking timer — M5Stack StickS3

[Polski](README.md) | **English**

[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20me%20a%20coffee-FFDD00?style=for-the-badge&logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/WPAStudio)

An electronic anti-cant level mounted on a rifle, with an optional talking timer.
Device: **M5Stack StickS3 (K150)**, mounted on a Picatinny rail (3D models in `model/`).

Screen colour: **green** = level, **red** = canted left, **blue** = canted right.

![Operating modes](docs/img/ekrany-tryby.png)

![Menu, calibration and ZERO](docs/img/ekrany-menu.png)

<sub>Screen previews rendered from the firmware code (`docs/render/`) at the real 135×240 resolution. The on-screen menu and the voice are in Polish.</sub>

## Download and flashing

**Mac:** open **[Releases](../../releases)**, download **`Wgrywarka-Poziomicy-mac.zip`** (the Mac flasher), unzip and run it.
Nothing else needs installing; the firmware is built into the program (v05).

**Windows 10/11:** download **`Wgrywarka-Poziomicy-windows.exe`** and run it. If Windows shows “Windows protected your PC”, choose **More info** → **Run anyway**.

In the program:

1. Choose the firmware: **aktualizacja** (update) keeps settings and ZERO, **pełna instalacja** (full install) erases them.
2. Connect the StickS3 with a USB-C cable. The program detects it automatically.
3. Click **Wgraj** (flash).

For buttons, menu, calibration and flashing from the terminal, see [v05/README.en.md](v05/README.en.md).

## Versions

| Folder | What's new |
|---|---|
| [`v06/`](v06/) | **new, not yet tested on the device** – five screen modes: level, segments, timer only and combinations ([preview](v06/README.en.md)) |
| [`v05/`](v05/) | **current** – works with the eTarget app over Bluetooth: cant, pitch and shot detection; not yet verified at the range ([protocol](v05/BLE.en.md)) |
| [`v04/`](v04/) | level-only mode with a segment bar, brightness, calibration from the menu, Mac flasher app |
| [`v03/`](v03/) | settings menu, tolerance, auto power-off |
| [`v02/`](v02/) | ElevenLabs voice |
| [`v01/`](v01/) | first version: level + talking timer |
| [`model/`](model/) | Picatinny rail mount (OpenSCAD + STL) |

## Building

- Firmware: [PlatformIO](https://platformio.org), run `pio run` in a version folder.
- Mac flasher: `bash v05/tools/build_app_mac.sh`. On Windows: `v05\tools\build_exe_windows.bat`.
- README screen previews: `bash docs/render/render.sh`, for v06: `bash docs/render/render_v06.sh`.

## Support

If you found this project useful, [buy me a coffee](https://buymeacoffee.com/WPAStudio) ☕

## License

[MIT](LICENSE)
