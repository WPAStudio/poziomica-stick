#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["bleak>=0.22"]
# ///
"""Test rozszerzen BLE na prawdziwym urzadzeniu (ok. 90 s). Uruchom w systemowym Terminalu:

    uv run tools/ble_test.py

W menu poziomicy ustaw Tryb = P+T. Program powie, kiedy stuknac i kiedy uruchomic timer.
Nie zmienia ustawien i nie kasuje strzalow.
"""
import asyncio
import struct
import time

U = "7b1e%04x-5c3a-4f0e-9a52-6d1f8c2e4b70"
SERVICE, STATE, SHOT, CMD, INFO, _, TIMER, EXTINFO, SHOTEXT, TIMEREXT, HISTORY = (U % i for i in range(1, 12))
ORDER = [CMD, EXTINFO, SHOTEXT, SHOT, TIMEREXT, TIMER, HISTORY, STATE]
results = []


def check(ok, what):
    results.append(ok)
    print(("  OK    " if ok else "  BLAD  ") + what)


class Link:
    def __init__(self, dev):
        from bleak import BleakClient
        self.c = BleakClient(dev)
        self.log = []                      # (chwila odbioru, uuid, dane)

    async def __aenter__(self):
        await self.c.connect()
        for u in ORDER:
            await self.c.start_notify(u, lambda _, d, u=u: self.log.append((time.monotonic(), u, bytes(d))))
        return self

    async def __aexit__(self, *_):
        await self.c.disconnect()

    def of(self, u, start=0):
        return [d for _, x, d in self.log[start:] if x == u]

    async def cmd(self, data, final=lambda s: s != 4, timeout=15):
        n = len(self.log)
        await self.c.write_gatt_char(CMD, data, response=True)
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            for r in self.of(CMD, n):
                if r[0] == data[0] and final(r[1]):
                    return r[1]
            await asyncio.sleep(0.01)
        return None


def shots(link, start=0):
    """kolejnosc Shot -> ShotExt i slownik numer -> (shot, ext)"""
    out, order, prev = {}, True, None
    for _, u, d in link.log[start:]:
        if u == SHOT:
            order &= prev is None
            prev = struct.unpack_from("<H", d, 8)[0]
            out[prev] = [d, None]
        elif u == SHOTEXT:
            no = struct.unpack_from("<H", d, 4)[0]
            order &= no == prev
            if no in out:
                out[no][1] = d
            prev = None
    return out, order and prev is None


async def main():
    from bleak import BleakScanner
    find = lambda: BleakScanner.find_device_by_filter(lambda _d, a: SERVICE in a.service_uuids, timeout=15)
    print("Szukam poziomicy...")
    dev = await find()
    if not dev:
        raise SystemExit("Nie znaleziono poziomicy (zamknij podglad i eTarget).")
    async with Link(dev) as a:
        x = struct.unpack("<BBHIIHHHBB", await a.c.read_gatt_char(EXTINFO))
        hz0 = (await a.c.read_gatt_char(INFO))[3]
        print(f"uruchomienie {x[4]}, seria {x[6]}, tolerancja {x[5] / 100} st, historia {x[7]} ms x {x[9]} strzalow")
        check(x[0] == 1 and x[1] == 7 and x[3] and x[4], "ExtInfo")
        print("\n>>> Uruchom timer (KEY1) i przez 30 s stukaj w obudowe co kilka sekund <<<")
        for hz in (10, 25, 50):
            check(await a.cmd(bytes([7, hz])) == 0, f"ustawienie {hz} Hz")
            n = len(a.log)
            for _ in range(20):                                   # ruch na lacz: polecenia i powtorki strzalow
                await a.cmd(struct.pack("<BH", 5, 1))
                await asyncio.sleep(0.45)
            t = [struct.unpack_from("<I", d, 4)[0] for d in a.of(STATE, n)]
            gaps = [(q - p) & 0xFFFFFFFF for p, q in zip(t, t[1:])]
            real = len(gaps) * 1000 / sum(gaps)
            timers = len(a.of(TIMER, n))
            print(f"        Stan {real:.1f} Hz (cel {hz}), najwieksza luka {max(gaps)} ms, Timer {timers} pakietow")
            check(real > hz * 0.9 and max(gaps) <= 200, f"stabilnosc przy {hz} Hz")
        await a.cmd(bytes([7, hz0]))
        n = len(a.log)
        await a.cmd(struct.pack("<BH", 5, 1)); await asyncio.sleep(3)
        first, order = shots(a, n)
        check(len(first) > 0 and order, f"odtworzono {len(first)} strzalow, kolejnosc Shot -> ShotExt")
        check(all(e for _, e in first.values()), "kazdy Shot ma ShotExt")
        runs = {struct.unpack_from("<H", e, 8)[0] for _, e in first.values() if e} - {0}
        check(bool(runs), f"strzaly przypisane do odliczan: {sorted(runs)}")
        if first:
            n, no = len(a.log), max(first)
            st = await a.cmd(struct.pack("<BH", 9, no))
            h = a.of(HISTORY, n)
            total = struct.unpack_from("<H", h[0], 6)[0] if h else 0
            check(st == 0 and total > 0 and sum((len(d) - 4) // 4 for d in h[1:]) == total, f"History strzalu {no}: {total} probek")
            shot_t = struct.unpack_from("<I", first[no][0], 4)[0]
            check(bool(h) and 0 < (shot_t - struct.unpack_from("<I", h[0], 12)[0]) & 0xFFFFFFFF <= 60, "History konczy sie tuz przed strzalem")
        ses = struct.unpack_from("<H", a.of(STATE)[-1], 2)[0]
        check(await a.cmd(struct.pack("<BHH", 10, ses, 65535)) == 3, "0x0A odmawia, gdy numer sie nie zgadza")
        check(await a.cmd(b"\x63") == 1, "nieznane polecenie = status 1")
    print("\n>>> Rozlaczone. Zatrzymaj timer (KEY1), potem stuknij 2 razy. Masz 12 s <<<")
    await asyncio.sleep(12)
    dev = await find()
    check(dev is not None, "poziomica znowu sie rozglasza")
    if dev:
        async with Link(dev) as b:
            n = len(b.log)
            await b.cmd(struct.pack("<BH", 5, 1)); await asyncio.sleep(3)
            again, order = shots(b, n)
            same = [k for k in first if k in again]
            check(order and all(again[k] == first[k] for k in same) and bool(same), f"{len(same)} starych strzalow identycznych po przerwie")
            new = [k for k in again if first and k > max(first)]
            check(bool(new), f"strzaly z przerwy: {new}")
            check(bool(new) and again[new[-1]][1][18] == 0, "ostatni strzal po recznym resecie: bez odliczania")
    print(f"\n{'WSZYSTKO OK' if all(results) else 'SA BLEDY'}: {sum(results)}/{len(results)}")


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
