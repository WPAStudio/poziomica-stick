#!/bin/bash
# Rysuje ekrany v06 kodem firmware (M5GFX na komputerze) i sklada docs/img/ekrany-v06.png.
# Wymaga: brew install sdl2; wczesniej raz "pio run" w v06 (pobiera M5GFX).
set -euo pipefail
cd "$(dirname "$0")/../../v06"
G=.pio/libdeps/m5stack-sticks3/M5GFX/src
O=.pio/host; OUT="$O/ppm"; mkdir -p "$OUT"
[ -d "$G" ] || { echo "Brak M5GFX - uruchom najpierw: pio run"; exit 1; }
SDL="$(sdl2-config --cflags)"
build() {                                         # jeden plik biblioteki
  local o="$O/$(echo "${1#"$G"/}" | tr / _).o"
  [ "$o" -nt "$1" ] && return 0
  case "$1" in
    *.c) cc  -O1 -w -I"$G" $SDL -c "$1" -o "$o" ;;
    *)   c++ -std=c++17 -O1 -w -I"$G" $SDL -c "$1" -o "$o" ;;
  esac
}
export -f build; export G O SDL
find "$G" \( -name '*.c' -o -name '*.cpp' \) -not -path '*/esp32*' -not -path '*/framebuffer/*' -print0 |
  xargs -0 -n 1 -P 4 bash -c 'build "$1"' _
c++ -std=c++17 -O1 -w -I"$G" -Iinclude $SDL test/host/render_screens.cpp "$O"/*.o \
  $(sdl2-config --libs) -o "$O/render"
"$O/render" "$OUT"
python3 ../docs/render/arkusz.py "$OUT" ../docs/img
