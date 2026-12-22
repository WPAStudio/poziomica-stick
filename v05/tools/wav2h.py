#!/usr/bin/env python3
"""Zamienia pliki voice/*.wav na include/voice.h (wbudowane w firmware)."""
import sys, os
src = sys.argv[1] if len(sys.argv) > 1 else "voice"
dst = sys.argv[2] if len(sys.argv) > 2 else "include/voice.h"
names = ["s120", "s90", "s60", "s30"] + [f"n{i}" for i in range(10, -1, -1)]
out = ["// Wygenerowane przez tools/wav2h.py - nie edytuj recznie", "#pragma once", "#include <stdint.h>", "#include <stddef.h>", ""]
for n in names:
    p = os.path.join(src, n + ".wav")
    if not os.path.exists(p):
        sys.exit(f"Brak pliku {p}")
    b = open(p, "rb").read()
    out.append(f"static const uint8_t v_{n}[{len(b)}] = {{")
    for i in range(0, len(b), 24):
        out.append("  " + ",".join(str(x) for x in b[i:i+24]) + ",")
    out.append("};")
out.append("")
out.append("struct VoiceClip { int seconds; const uint8_t *data; size_t len; };")
out.append("static const VoiceClip VOICE_CLIPS[] = {")
for n in names:
    out.append(f"  {{{int(n[1:])}, v_{n}, sizeof(v_{n})}},")
out.append("};")
open(dst, "w").write("\n".join(out) + "\n")
print(f"OK -> {dst}")
