// Polozenie broni do 3 s przed strzalem, 50 probek/s. Bez zaleznosci od Arduino.
#pragma once
#include <stdint.h>
#include <string.h>

struct AimSample { int16_t cant, pitch; };           // 0.01 st, AIM_INVALID = brak kata
static const int16_t AIM_INVALID = 0x7FFF;

class AimHistory {
 public:
  static const int RATE_HZ = 50, LEN = 150, MAX_SLOTS = 64;
  struct Info { uint16_t count; uint32_t first, last; };

  void begin(AimSample *memory, int slotCount) { mem = memory; slots = memory ? slotCount : 0; }
  int  slotCount() const { return slots; }
  void gap() { fill = 0; }                           // zgubione probki czujnika: tylko ciagly fragment ma sens
  void push(AimSample s, uint32_t t) {
    ring[head] = s; time[head] = t;
    head = (head + 1) % RING;
    if (fill < RING) fill++;
  }
  // Kopiuje probki sprzed chwili strzalu (zdarzenie przychodzi ok. 40 ms po niej).
  void shot(uint16_t no, uint32_t tShot) {
    if (!slots) return;
    int skip = 0;
    while (skip < fill && (uint32_t)(at(skip) - tShot) < 0x80000000u) skip++;
    int c = fill - skip;
    if (c > LEN) c = LEN;
    Info &i = info[no % slots];
    i = {(uint16_t)c, 0, 0};
    AimSample *d = mem + (no % slots) * LEN;
    for (int k = 0; k < c; k++) d[k] = ring[idx(skip + c - 1 - k)];
    if (c) { i.first = at(skip + c - 1); i.last = at(skip); }
  }
  bool has(uint16_t no, uint16_t count) const { return slots && no && no <= count && count - no < slots; }
  const Info &get(uint16_t no) const { return info[no % slots]; }
  const AimSample *data(uint16_t no) const { return mem + (no % slots) * LEN; }

 private:
  static const int RING = 160;                       // 3.2 s
  AimSample ring[RING] = {}, *mem = nullptr;
  uint32_t time[RING] = {};
  int head = 0, fill = 0, slots = 0;
  Info info[MAX_SLOTS] = {};
  int idx(int back) const { return (head - 1 - back + 2 * RING) % RING; }
  uint32_t at(int back) const { return time[idx(back)]; }
};
