#!/bin/bash
# Buduje "Wgrywarka Poziomicy.app" universal2 (Intel + Apple Silicon, nie wymaga Pythona u odbiorcy).
# Wymaga Pythona z python.org (universal2).
# Wynik: dist/Wgrywarka Poziomicy.app oraz dist/Wgrywarka-Poziomicy-mac.zip
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$(pwd)"
NAME="Wgrywarka Poziomicy"
for f in firmware/sticktimer-app.bin firmware/sticktimer-factory.bin; do
  [ -f "$f" ] || { echo "Brak $f - najpierw zbuduj firmware."; exit 1; }
done
PY="${PYTHON:-python3}"
"$PY" -m venv build/venv-app
build/venv-app/bin/pip install -q --upgrade pip
build/venv-app/bin/pip install -q "esptool>=4.7,<6" "pyinstaller>=6"
# moduly skompilowane -> uniwersalne (Intel + Apple Silicon)
build/venv-app/bin/python tools/make_universal.py
build/venv-app/bin/pyinstaller --noconfirm --clean --windowed \
  --target-arch universal2 \
  --name "$NAME" \
  --osx-bundle-identifier pl.poziomica.wgrywarka \
  --collect-all esptool \
  --add-data "$ROOT/firmware:firmware" \
  --distpath "$ROOT/dist" --workpath "$ROOT/build/pyi" --specpath "$ROOT/build" \
  "$ROOT/tools/wgrywarka.py"
rm -rf "dist/Wgrywarka-Poziomicy-mac.zip" "dist/$NAME"
ditto -c -k --keepParent "dist/$NAME.app" "dist/Wgrywarka-Poziomicy-mac.zip"
echo "Gotowe: dist/$NAME.app  i  dist/Wgrywarka-Poziomicy-mac.zip"
