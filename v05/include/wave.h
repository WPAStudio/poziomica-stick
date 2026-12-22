// Zapis przebiegu wstrzasu dla kazdego strzalu. Bez zaleznosci od Arduino - testowane w test/host.
// Ostatnie probki kraza w buforze; gdy minie okno po strzale, gotowy fragment trafia do pamieci strzalu.
#pragma once
#include "shot.h"

struct WaveSample { int16_t x, y, z; };              // 2048 = 1 g

class WaveRecorder {
 public:
  static const int PRE = 64, POST = 256, LEN = PRE + POST;   // 40 ms przed progiem + 160 ms od progu
  static const int LSB_PER_G = 2048;
  enum Status { READY, PENDING, NONE };

  void begin(WaveSample *memory, int slotCount) { mem = memory; slots = slotCount; reset(); }
  int  slotCount() const { return slots; }
  void reset() { last = done = 0; }                  // nowa seria: numeracja od 1

  void push(V3 a) {
    ring[total % RING] = {conv(a.x), conv(a.y), conv(a.z)};
    total++;
    while (done < last && total - start[(done + 1) % QUEUE] >= LEN) finish(true);
  }
  // Wolane zaraz po push() probki, na ktorej detektor zglosil strzal (koniec jego okna).
  void shot(uint16_t no) {
    if (!slots) return;
    last = no;
    start[no % QUEUE] = total - ShotDetector::WIN - PRE;
  }
  // Czujnik zgubil probki: niedokonczone zapisy sa bezwartosciowe.
  void gap() { while (done < last) finish(false); }

  Status status(uint16_t no) const {
    if (!slots || no == 0 || no > last || last - no >= slots) return NONE;
    if (no > done) return PENDING;
    return valid[no % slots] ? READY : NONE;
  }
  const WaveSample *data(uint16_t no) const { return mem + (no % slots) * LEN; }

 private:
  static const int RING = 1024, QUEUE = 8;           // 640 ms; martwy czas >= 80 ms -> najwyzej 3 zapisy naraz
  static const int MAX_SLOTS = 64;
  WaveSample ring[RING] = {}, *mem = nullptr;
  int slots = 0;
  int64_t total = 0, start[QUEUE] = {};
  uint16_t last = 0, done = 0;                       // ostatni strzal / ostatni zamkniety zapis
  bool valid[MAX_SLOTS] = {};

  static int16_t conv(float g) { return (int16_t)lroundf(fmaxf(-32768, fminf(32767, g * LSB_PER_G))); }
  void finish(bool ok) {
    done++;
    valid[done % slots] = ok;
    if (!ok) return;
    WaveSample *d = mem + (done % slots) * LEN;
    int64_t s = start[done % QUEUE];
    for (int i = 0; i < LEN; i++) d[i] = s + i >= 0 ? ring[(s + i) % RING] : WaveSample{0, 0, 0};
  }
};
