#!/bin/bash
# Wgrywarka firmware poziomicy StickS3 - macOS. Kliknij dwukrotnie w Finderze.
cd "$(dirname "$0")/.." || exit 1
VENV="tools/.venv"

PY=""
for c in python3.13 python3.12 python3.11 python3.10 python3; do
  if command -v "$c" >/dev/null 2>&1 && "$c" -c "import tkinter" >/dev/null 2>&1; then PY="$c"; break; fi
done
if [ -z "$PY" ]; then
  echo "Nie znaleziono Pythona 3 z obsluga okienek (tkinter)."
  echo "Zainstaluj Pythona ze strony https://www.python.org/downloads/ i uruchom ponownie."
  read -n 1 -s -r -p "Nacisnij dowolny klawisz..."; exit 1
fi

if [ ! -x "$VENV/bin/python" ]; then
  echo "Pierwsze uruchomienie: instaluje esptool (wymaga internetu)..."
  "$PY" -m venv "$VENV" || { read -n 1 -s -r -p "Blad. Nacisnij dowolny klawisz..."; exit 1; }
fi
"$VENV/bin/python" -c "import esptool" >/dev/null 2>&1 || \
  "$VENV/bin/python" -m pip install -q "esptool>=4.7,<6" || { read -n 1 -s -r -p "Blad instalacji. Nacisnij dowolny klawisz..."; exit 1; }

"$VENV/bin/python" tools/wgrywarka.py
