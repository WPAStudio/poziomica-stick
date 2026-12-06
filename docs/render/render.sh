#!/bin/bash
# Renderuje podglad ekranow poziomicy do docs/img/*.png (Chrome / Brave w trybie headless).
set -euo pipefail
cd "$(dirname "$0")"
B=""
for c in "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" "/Applications/Brave Browser.app/Contents/MacOS/Brave Browser" "/Applications/Chromium.app/Contents/MacOS/Chromium"; do
  [ -x "$c" ] && { B="$c"; break; }
done
[ -n "$B" ] || { echo "Brak Chrome/Brave/Chromium"; exit 1; }
for s in tryby menu; do
  "$B" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=2 \
    --window-size=920,440 --screenshot="$PWD/../img/ekrany-$s.png" "file://$PWD/ekrany.html?set=$s" 2>/dev/null
done
# obrazki Terminala do docs/GITHUB.md:  krok:wysokosc
for e in start:150 dirty:258 login:318 push:362 release:214 logout:214; do
  s="${e%%:*}"; h="${e##*:}"
  "$B" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=2 \
    --window-size=866,$h --screenshot="$PWD/../img/github-$s.png" "file://$PWD/terminal.html?s=$s" 2>/dev/null
done
ls -la ../img
