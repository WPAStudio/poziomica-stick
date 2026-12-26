"""Sklada zrzuty PPM w arkusze PNG (powiekszenie 2x, ciemna obudowa). Bez dodatkowych bibliotek."""
import os
import struct
import sys
import zlib

src, dst = sys.argv[1], sys.argv[2]
Z, PAD, GAP = 2, 16, 24
SHELL, PAGE = bytes((44, 44, 42)), bytes((244, 244, 242))


def ppm(path):
    with open(path, "rb") as f:
        f.readline()
        w, h = map(int, f.readline().split())
        f.readline()
        return w, h, f.read()


def sheet(names, out):
    pics = [ppm(os.path.join(src, n + ".ppm")) for n in names]
    w, h = pics[0][0] * Z, pics[0][1] * Z
    cell, H = w + 2 * PAD, h + 2 * PAD
    rows = []
    for y in range(H + 2 * GAP):
        row = PAGE * GAP
        for pw, _, px in pics:
            yy = y - GAP - PAD
            if not GAP <= y < GAP + H:
                row += PAGE * cell
            elif not 0 <= yy < h:
                row += SHELL * cell
            else:
                line = px[yy // Z * pw * 3:(yy // Z + 1) * pw * 3]
                row += SHELL * PAD + b"".join(line[i:i + 3] * Z for i in range(0, len(line), 3)) + SHELL * PAD
            row += PAGE * GAP
        rows.append(b"\0" + row)
    W = len(rows[0]) // 3

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))

    with open(out, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, len(rows), 8, 2, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))


sheet([f"tryb{i}" for i in range(1, 6)], os.path.join(dst, "ekrany-v06.png"))
sheet([f"stan{i}" for i in range(1, 6)] + ["wybor"], os.path.join(src, "stany.png"))
sheet([f"koniec{i}" for i in range(1, 6)], os.path.join(src, "koniec.png"))
