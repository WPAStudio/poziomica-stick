// Historia odliczan: przypisuje strzal do odliczania na podstawie CHWILI strzalu. Bez zaleznosci od Arduino.
// Czasy to u32 ms; roznice liczymy modulo 2^32, wiec przepelnienie zegara niczego nie psuje.
#pragma once
#include <stdint.h>

enum : uint8_t { TE_NONE = 0, TE_ELAPSED = 1, TE_STOPPED = 2, TE_MODE = 3 };      // zakonczenie odliczania
enum : uint8_t { SR_NONE = 0, SR_DURING = 1, SR_AFTER = 2 };                      // stan przy strzale

struct TimerRun {
  uint16_t id = 0, totalS = 0;
  uint32_t start = 0, closedAt = 0;
  bool     open = false;       // strzaly nadal sie do niego przypisuja (takze po uplywie czasu)
  bool     expired = false;    // zamkniete dawno temu: nie bierz pod uwage
  uint8_t  reason = TE_NONE;
  uint32_t totalMs() const { return totalS * 1000UL; }
  uint32_t end() const { return reason == TE_STOPPED || reason == TE_MODE ? closedAt : start + (uint32_t)totalMs(); }
};
struct RunMatch { uint16_t id; uint8_t state; uint32_t elapsed; uint16_t totalS; };

class TimerLog {
 public:
  void start(uint32_t now, uint16_t totalS) {
    reset(now, TE_STOPPED);
    uint16_t id = runs[0].id + 1;
    if (id == 0) id = 1;
    for (int i = N - 1; i > 0; i--) runs[i] = runs[i - 1];
    runs[0] = TimerRun();
    runs[0].id = id; runs[0].totalS = totalS; runs[0].start = now; runs[0].open = true;
  }
  void finish() { if (runs[0].open && runs[0].reason == TE_NONE) runs[0].reason = TE_ELAPSED; }
  // reczne zatrzymanie, zmiana nastawy albo trybu; jesli czas juz uplynal, zostaje TE_ELAPSED
  void reset(uint32_t now, uint8_t why) {
    TimerRun &r = runs[0];
    if (!r.open) return;
    if (r.reason == TE_NONE) r.reason = (uint32_t)(now - r.start) >= r.totalMs() ? (uint8_t)TE_ELAPSED : why;
    r.closedAt = now; r.open = false;
  }
  void prune(uint32_t now) {   // zeby po 24 dniach stare odliczanie nie wygladalo na przyszle
    for (auto &r : runs) if (r.id && !r.open && (uint32_t)(now - r.closedAt) > 10000) r.expired = true;
  }
  const TimerRun &last() const { return runs[0]; }

  RunMatch match(uint32_t t) const {
    for (auto &r : runs) {
      if (!r.id || r.expired) break;
      uint32_t d = t - r.start;
      if (d >= HALF) continue;                                   // zaczelo sie po strzale
      if (!r.open && (uint32_t)(t - r.closedAt) < HALF) break;   // zamkniete przed strzalem
      return {r.id, d < r.totalMs() ? SR_DURING : SR_AFTER, d, r.totalS};
    }
    return {0, SR_NONE, 0xFFFFFFFFu, 0};
  }

 private:
  static const uint32_t HALF = 0x80000000u;
  static const int N = 4;
  TimerRun runs[N];
};
