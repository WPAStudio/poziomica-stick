// Tryby ekranu. Numery 0 i 1 sa takie same jak w v04/v05, nowe dopisane na koncu.
#pragma once
#include <stdint.h>

enum : uint8_t {
  MODE_LEVEL = 0,         // 2. poziomica + klocki (domyslny)
  MODE_TIMER = 1,         // 4. poziomica + timer
  MODE_SOLID = 2,         // 1. poziomica, caly ekran w jednym kolorze
  MODE_CLOCK = 3,         // 3. sam timer
  MODE_BARS_TIMER = 4,    // 5. klocki + poziomica + timer
  MODE_COUNT = 5,
  MODE_UNSET = 0xFF
};

// kolejnosc na liscie i w menu (1..5)
static const uint8_t MODE_ORDER[MODE_COUNT] = {MODE_SOLID, MODE_LEVEL, MODE_CLOCK, MODE_TIMER, MODE_BARS_TIMER};

static inline bool hasTimer(uint8_t m) { return m == MODE_TIMER || m == MODE_CLOCK || m == MODE_BARS_TIMER; }

static inline uint8_t modeNumber(uint8_t m) {
  for (uint8_t i = 0; i < MODE_COUNT; i++) if (MODE_ORDER[i] == m) return i + 1;
  return 0;
}
static inline uint8_t nextMode(uint8_t m) { return MODE_ORDER[modeNumber(m) % MODE_COUNT]; }

// v04/v05 odrzucaja ustawienia (razem z ZERO), gdy nie znaja trybu. Dlatego we wspolnym kluczu zapisujemy
// najblizszy stary tryb, a dokladny osobno. Osobny liczy sie tylko, gdy zgadza sie ze wspolnym.
static inline uint8_t compatMode(uint8_t m) { return m == MODE_UNSET ? MODE_UNSET : hasTimer(m) ? MODE_TIMER : MODE_LEVEL; }
static inline uint8_t restoreMode(uint8_t common, uint8_t exact) {
  return exact < MODE_COUNT && compatMode(exact) == common ? exact : common;
}
