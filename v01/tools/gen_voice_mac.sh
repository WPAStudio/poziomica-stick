#!/bin/bash
# Generuje komunikaty glosem macOS (domyslnie "Zosia") i wbudowuje je w program.
# Uzycie (w folderze projektu):  bash tools/gen_voice_mac.sh   [nazwa_glosu]
set -e
VOICE="${1:-Zosia}"
cd "$(dirname "$0")/.."
mkdir -p voice
say_to() {  # $1 nazwa pliku, $2 tekst
  say -v "$VOICE" -r 190 -o /tmp/_clip.aiff "$2"
  afconvert -f WAVE -d LEI16@16000 -c 1 /tmp/_clip.aiff "voice/$1.wav"
  echo "  $1: $2"
}
echo "Glos: $VOICE"
say_to s120 "sto dwadzieścia sekund"
say_to s90  "dziewięćdziesiąt sekund"
say_to s60  "sześćdziesiąt sekund"
say_to s30  "trzydzieści sekund"
say_to n10 "dziesięć"; say_to n9 "dziewięć"; say_to n8 "osiem"; say_to n7 "siedem"
say_to n6 "sześć";     say_to n5 "pięć";     say_to n4 "cztery"; say_to n3 "trzy"
say_to n2 "dwa";       say_to n1 "jeden";    say_to n0 "zero"
python3 tools/wav2h.py voice include/voice.h
echo "Gotowe. Teraz: pio run -t upload"
