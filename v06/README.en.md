# Anti-cant level + talking timer v06 — M5Stack StickS3 (K150)

[Polski](README.md) | **English**

**New in v06:** five screen modes to choose from.

![Five screen modes](../docs/img/ekrany-v06.png)

> v06 compiles and passes its tests on a computer, but **it has not been run on the device yet**. The latest released version is [v05](../v05/).

- Updating from v05 keeps settings, ZERO and the current mode. Going back to v05 keeps them too: modes 1 and 2 become "level", modes 3–5 become "level + timer".
- The timer is sent to eTarget in modes 3, 4 and 5. Position and shots are sent in every mode. The BLE protocol is unchanged: [BLE.en.md](BLE.en.md).
- Bluetooth is on by default. When connected, the screen shows **BT** and the shot count, and auto power-off is disabled.
- Set ZERO again after updating from v04 or older.

| No. | Mode | Screen |
|---|---|---|
| 1 | Level | whole screen in one colour |
| 2 | Level + segments (default) | bar of 5 or 3 fields on top, the rest in colour |
| 3 | Timer | large digits only: minutes above seconds |
| 4 | Level + timer | colour on top, timer below |
| 5 | Segments + timer | segment bar, colour and timer |

Timer digits are white, yellow for the last 10 s and red when the time is up. The battery level appears only below 20 %.

## Flashing

The flashers in [Releases](../../../releases) contain v05. To flash v06, choose **Inny plik…** (other file) in the program and select `v06/firmware/sticktimer-app.bin` from the downloaded repository.

From the terminal:

Connect the StickS3 over USB-C. To enter flashing mode, **hold the power button until the green LED blinks**, then release it.

Update, keeps settings and ZERO:
```bash
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0x10000 firmware/sticktimer-app.bin
```

First install, full image (**erases all settings including ZERO**):
```bash
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0x0 firmware/sticktimer-factory.bin
```

Then press the power button once.

## Checking without eTarget

Live data on a Mac (requires [uv](https://docs.astral.sh/uv/)):
```bash
uv run tools/ble_podglad.py
```

## Controls

On first start the device asks for a mode: KEY2 changes, KEY1 confirms.

| Button | Modes 1 and 2 | Modes 3, 4 and 5 (with timer) |
|---|---|---|
| **KEY1** (front), short | screen brightness | start; while running: stop and reset |
| **KEY1**, hold | volume 1→5, then mute | volume 1→5, then mute |
| **KEY2** (side), short | — | time 120 → 90 → 60 → 30 s |
| **KEY2**, hold 3 s | ZERO | ZERO (not while the timer runs) |
| **KEY1 + KEY2**, 1.5 s | settings menu | settings menu |
| Power: 1× / 2× | on (reset) / off | on (reset) / off |

The device turns off after 10 minutes without button presses or movement, unless the timer is running or a phone is connected.

## Calibration (ZERO)

Level the rifle, then use **menu → Kalibracja** and press KEY1, or hold KEY2 for 3 s on the main screen. Measurement starts after you release the button: 1 s to settle, 1 s of averaging. If the device moves, it shows **RUCH!** and you need to repeat.

First use: after ZERO, cant the rifle left. The screen should turn red. If it is blue, change **Kierunek** in the menu.

## Settings menu

KEY2 moves to the next item, KEY1 changes the value.

| Item | Meaning |
|---|---|
| Tryb | screen mode: 1 Poz / 2 P+K / 3 Tim / 4 P+T / 5 K+T |
| Kalibracja | calibration screen |
| Jasnosc | brightness, 20–100 % |
| Pasek | segment bar (modes 2 and 5): 5 or 3 fields |
| Os lufy | barrel axis: Z = screen facing the shooter, Y = long side along the barrel, X = short side |
| Kierunek | direction: swaps red and blue |
| Tolerancja | tolerance: 0.25 / 0.5 / 1 / 2° |
| Glosnosc | volume, 0–5 |
| Ekran | rotate screen by 180° |
| Usun ZERO | delete ZERO |
| Bluetooth | on (zal) / off (wyl) |
| Czulosc | shot sensitivity, threshold 2 / 3 / 4 / 5 / 6 / 8 / 10 / 12 g; lower = more sensitive. Starting points to verify at the range: rimfire 3 g, centerfire 8 g |
| Wyjdz | exit |
