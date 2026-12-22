# Anti-cant level + talking timer v05 — M5Stack StickS3 (K150)

[Polski](README.md) | **English**

**New in v05:** BLE connection to the eTarget app. The device sends left/right cant, up/down pitch and detected shots. Developer documentation: [BLE.en.md](BLE.en.md).

> v05 works on the device and connects to eTarget (Bluetooth, position, reaction to taps), but **it has not been verified at the range yet**. The proven version is [v04](../v04/).

- Bluetooth is on by default. When connected, the screen shows **BT** and the shot count.
- Updating from v04 keeps settings and ZERO, but the sensor runs in a different mode, so **set ZERO again after updating**.
- In **level + timer** mode the timer state and remaining time are sent to the phone too.
- Auto power-off is disabled while a phone is connected.

## Flashing

Easiest way: download the Mac or Windows flasher from [Releases](../../../releases); v05 is built in.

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

| Button | Level | Level + timer |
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
| Tryb | mode: level only / level + timer |
| Kalibracja | calibration screen |
| Jasnosc | brightness, 20–100 % |
| Pasek | segment bar: 5 or 3 fields |
| Os lufy | barrel axis: Z = screen facing the shooter, Y = long side along the barrel, X = short side |
| Kierunek | direction: swaps red and blue |
| Tolerancja | tolerance: 0.25 / 0.5 / 1 / 2° |
| Glosnosc | volume, 0–5 |
| Ekran | rotate screen by 180° |
| Usun ZERO | delete ZERO |
| Bluetooth | on (zal) / off (wyl) |
| Czulosc | shot sensitivity, threshold 2 / 3 / 4 / 5 / 6 / 8 / 10 / 12 g; lower = more sensitive. Starting points to verify at the range: rimfire 3 g, centerfire 8 g |
| Wyjdz | exit |
