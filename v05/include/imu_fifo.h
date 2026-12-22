// BMI270 przez FIFO: akcelerometr 1600 Hz, +-16 g. Bufor czujnika miesci ok. 210 ms, wiec rysowanie
// ekranu nie gubi probek. M5Unified inicjuje czujnik (M5.begin), tu tylko zmieniamy tryb pracy.
#pragma once
#include <M5Unified.h>
#include "attitude.h"

class ImuFifo {
 public:
  uint32_t drops = 0;

  bool begin() {
    for (uint8_t a : {0x68, 0x69}) {
      if (M5.In_I2C.readRegister8(a, 0x00, FREQ) == 0x24) { addr = a; break; }
    }
    if (!addr) return false;
    wr(0x7C, 0x00);              // PWR_CONF: bez oszczedzania (wymagane dla FIFO)
    wr(0x41, 0x03);              // ACC_RANGE: +-16 g
    wr(0x40, 0xAC);              // ACC_CONF: 1600 Hz, filtr normalny, tryb dokladny
    wr(0x45, 0x88);              // FIFO_DOWNS: dane filtrowane, bez decymacji
    wr(0x48, 0x00);              // FIFO_CONFIG_0: nadpisuj najstarsze, bez znacznika czasu
    wr(0x49, 0x40);              // FIFO_CONFIG_1: tylko akcelerometr, bez naglowkow
    delay(5);
    flush();
    ok = rd(0x41) == 0x03 && rd(0x40) == 0xAC && rd(0x49) == 0x40;
    return ok;
  }

  // Wola fn(V3 a[g], uint32_t tMs) dla kazdej probki, od najstarszej.
  template <typename F> void read(F fn) {
    uint8_t l[2];
    if (!ok || !M5.In_I2C.readRegister(addr, 0x24, l, 2, FREQ)) return;
    int64_t now = esp_timer_get_time();
    int len = l[0] | ((l[1] & 0x3F) << 8);
    if (len > 2000) { drops++; flush(); return; }    // przepelnienie: zaczynamy od czystego bufora
    int n = len / 6, left = n;
    while (left > 0) {
      int k = left < CHUNK ? left : CHUNK;
      if (!M5.In_I2C.readRegister(addr, 0x26, buf, k * 6, FREQ)) { drops++; flush(); return; }
      for (int i = 0; i < k; i++) {
        const uint8_t *p = buf + i * 6;
        auto v = [p](int j) { return (int16_t)(p[j] | (p[j + 1] << 8)) * (16.0f / 32768.0f); };
        // orientacja StickS3 jak w M5Unified: X = +Y, Y = -X, Z = +Z czujnika (zapisane ZERO pasuje)
        fn(V3{v(2), -v(0), v(4)}, (uint32_t)((now - (int64_t)(left - 1 - i) * 625) / 1000));
      }
      left -= k;
    }
  }

 private:
  static const uint32_t FREQ = 400000;
  static const int CHUNK = 40;
  uint8_t addr = 0, buf[CHUNK * 6];
  bool ok = false;
  void wr(uint8_t r, uint8_t v) { M5.In_I2C.writeRegister8(addr, r, v, FREQ); delay(1); }
  uint8_t rd(uint8_t r) { return M5.In_I2C.readRegister8(addr, r, FREQ); }
  void flush() { M5.In_I2C.writeRegister8(addr, 0x7E, 0xB0, FREQ); }
};
