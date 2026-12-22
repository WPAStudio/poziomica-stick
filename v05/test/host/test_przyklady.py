#!/usr/bin/env python3
"""Dekoduje przyklady HEX z BLE.md wedlug offsetow z dokumentacji i porownuje z opisanym wynikiem."""
import pathlib
import re
import struct
import sys

MD = pathlib.Path(__file__).resolve().parents[2] / "BLE.md"
F = {  # pakiet: (format, nazwy pol)
    "Stan": ("<BBHIhhHBB", "wersja flagi sesja zegar przechyl pochylenie strzaly bateria _"),
    "Strzał": ("<BBHIHhhHBB", "wersja flagi sesja zegar numer przechyl pochylenie szczyt czas wzdluz"),
    "Timer": ("<BBIIH", "wersja stan zegar zostalo nastawa"),
    "ExtInfo": ("<BBHIIHHHBB", "wersja mozliwosci sesja instalacja uruchomienie tolerancja seria historia_ms hz strzalow"),
    "ShotExt": ("<BBHHHHIHHBB", "wersja flagi sesja numer tolerancja odliczanie od_startu seria uruchomienie stan nastawa"),
    "TimerExt": ("<BBBBHIIHHH", "wersja stan zakonczenie _ odliczanie start koniec nastawa uruchomienie seria"),
    "History, nagłówek": ("<HHHHIIBB", "numer znacznik sesja probek pierwsza ostatnia hz _"),
    "History, 2 ostatnie próbki": ("<HHhhhh", "numer od przechyl1 pochylenie1 przechyl2 pochylenie2"),
}


def decode(name, raw):
    key = name if name in F else name.split(",")[0]
    fmt, names = F[key]
    assert struct.calcsize(fmt) == len(raw) <= 20, name
    return {n: v for n, v in zip(names.split(), struct.unpack(fmt, raw)) if n != "_"}


def text(d):
    return ", ".join(f"{k}={v:#x}" if k in ("flagi", "sesja", "instalacja", "mozliwosci", "znacznik") else f"{k}={v}" for k, v in d.items())


if __name__ == "__main__":
    if "--tabela" in sys.argv:
        print("| Pakiet | HEX | Oczekiwany wynik (wartości surowe) |\n|---|---|---|")
        for line in sys.stdin:
            n, h = line.strip().split("|")
            print(f"| {n} | `{h}` | {text(decode(n, bytes.fromhex(h)))} |")
        sys.exit()
    rows = re.findall(r"^\| ([^|]+) \| `([0-9a-f]+)` \| ([^|]+) \|$", MD.read_text(), re.M)
    assert len(rows) == 12, len(rows)
    for n, h, exp in rows:
        assert text(decode(n, bytes.fromhex(h))) == exp, n
    print("OK przyklady:", len(rows))
