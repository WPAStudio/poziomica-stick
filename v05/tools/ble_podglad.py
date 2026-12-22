#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["bleak>=0.22"]
# ///
"""Podglad danych z poziomicy przez BLE (test bez eTarget, wzor dla integracji). Protokol: BLE.md

Uzycie:  uv run tools/ble_podglad.py [zero | seria | prog 0..7 | martwy MS]
"""
import asyncio
import struct
import sys

U = "7b1e%04x-5c3a-4f0e-9a52-6d1f8c2e4b70"
SERVICE, STATE, SHOT, CMD, INFO = (U % i for i in range(1, 6))
STATE_FMT, SHOT_FMT, INFO_FMT = "<BBHIhhHBB", "<BBHIHhhHBB", "<BBBBHHBB"
TIMER = U % 7
TIMER_FMT = "<BBIIH"
timer_txt = ""
STATUS = {0: "OK", 1: "zle dane", 2: "zajety", 3: "nie udalo sie", 4: "w toku"}


def on_state(_, d):
    _ver, fl, _ses, _t, cant, pitch, shots, bat, _ = struct.unpack(STATE_FMT, d[:16])
    ang = f"przechyl {cant / 100:+7.2f}  pochylenie {pitch / 100:+7.2f}" if fl & 1 else "brak kata (lufa za pionowo)"
    print(f"\r{ang}  strzaly {shots:3d}  bateria {bat if bat != 255 else '?'}% {'POZIOM' if fl & 8 else '      '}{timer_txt}", end="", flush=True)


def on_shot(_, d):
    _ver, fl, ses, t, no, cant, pitch, peak, dur, ax = struct.unpack(SHOT_FMT, d[:18])
    print(f"\n*** STRZAL {no} (seria {ses:04x}, t={t} ms): przechyl {cant / 100:+.2f}, pochylenie {pitch / 100:+.2f}"
          f"{' (niepewne)' if fl & 4 else ''}, szczyt {peak / 100:.1f}{'+' if fl & 2 else ''} g, {dur} ms, wzdluz lufy {ax}%")


def on_timer(_, d):
    global timer_txt
    _ver, st, _t, left, total = struct.unpack(TIMER_FMT, d[:12])
    s = (left + 999) // 1000                          # zaokraglenie w gore, jak na ekranie poziomicy
    timer_txt = "" if st == 0 else f"  timer {s // 60}:{s % 60:02d}/{total}s {['', 'gotowy', 'odlicza', 'KONIEC'][st]}   "


def on_reply(_, d):
    print(f"\nodpowiedz na 0x{d[0]:02x}: {STATUS.get(d[1], d[1])}")


def command(args):
    if not args:
        return None
    match args:
        case ["zero"]: return b"\x01"
        case ["seria"]: return b"\x06"
        case ["prog", n]: return struct.pack("<BB", 3, int(n))
        case ["martwy", ms]: return struct.pack("<BH", 4, int(ms))
    sys.exit(__doc__)


async def main():
    from bleak import BleakClient, BleakScanner
    cmd = command(sys.argv[1:])
    print("Szukam poziomicy...")
    dev = await BleakScanner.find_device_by_filter(lambda _d, a: SERVICE in a.service_uuids, timeout=15)
    if not dev:
        sys.exit("Nie znaleziono. Czy Bluetooth w menu poziomicy jest wlaczony i nic innego nie jest z nia polaczone?")
    async with BleakClient(dev) as c:
        ver, fw, sens, hz, thr, dead, _buf, _ = struct.unpack(INFO_FMT, (await c.read_gatt_char(INFO))[:10])
        print(f"{dev.name}: protokol {ver}, firmware v{fw:02d}, prog {thr / 100:g} g ({sens}), martwy czas {dead} ms, {hz} Hz")
        await c.start_notify(CMD, on_reply)
        await c.start_notify(SHOT, on_shot)
        if c.services.get_characteristic(TIMER):
            await c.start_notify(TIMER, on_timer)
        await c.start_notify(STATE, on_state)
        if cmd:
            await c.write_gatt_char(CMD, cmd, response=True)
        while c.is_connected:
            await asyncio.sleep(0.5)
        print("\nRozlaczono.")


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
