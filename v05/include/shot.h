// Wykrywanie strzalu z akcelerometru (1600 probek/s). Bez zaleznosci od Arduino - testowane w test/host.
//
// Strzal = nagle przyspieszenie (po odjeciu grawitacji) powyzej progu, w co najmniej 2 probkach.
// Polozenie broni liczymy z okna 180..30 ms PRZED strzalem, bo w trakcie odrzutu akcelerometr
// nie mierzy grawitacji.
#pragma once
#include "attitude.h"

struct ShotEvent {
  uint32_t tMs;        // chwila przekroczenia progu
  V3       pre;        // srednia grawitacja tuz przed strzalem
  bool     preOk;      // false = polozenie niepewne (za malo danych albo tuz po poprzednim strzale)
  float    peak;       // [g] najwieksze przyspieszenie
  bool     clipped;    // czujnik nasycony: prawdziwy szczyt byl wiekszy
  uint8_t  durMs;      // jak dlugo trwal wstrzas (w oknie 40 ms)
  uint8_t  axialPct;   // jaka czesc wstrzasu szla wzdluz lufy (0..100)
};

class ShotDetector {
 public:
  static const int RATE_HZ  = 1600;
  static const int BLOCK    = 16;                    // blok = 10 ms
  static const int WIN      = 64;                    // okno pomiaru wstrzasu = 40 ms
  float    threshold = 5.0f;                         // [g]
  uint16_t deadMs    = 150;                          // martwy czas po strzale

  // a w [g], boreAxis: skladowa osi lufy (0..2). true = w `out` jest nowy strzal.
  bool push(V3 a, uint32_t tMs, int boreAxis, ShotEvent &out) {
    if (!init) { base = a; init = true; }
    V3 d = sub(a, base);
    float m = norm(d);
    bool done = false;

    if (st == WINDOW) {
      done = accumulate(a, d, m, boreAxis, out);
    } else {
      if (st == IDLE && m >= threshold) {
        ev = ShotEvent();
        ev.tMs = tMs;
        ev.preOk = preAverage(ev.pre) && (!hasLast || tMs - lastMs >= 300);
        n = over = lastLoud = 0; sumAll = sumAx = 0;
        st = WINDOW;
        accumulate(a, d, m, boreAxis, out);
      } else {
        base = add(base, mul(d, 1.0f / 160.0f));     // wolny filtr grawitacji (~100 ms)
        if (st == DEAD) {                            // ponowne uzbrojenie: minal martwy czas i 20 ms ciszy
          quiet = m < threshold * 0.5f ? quiet + 1 : 0;
          if (tMs - lastMs >= deadMs && quiet >= 32) st = IDLE;
        }
      }
    }
    pushBlock(a);
    return done;
  }

 private:
  enum State { IDLE, WINDOW, DEAD } st = IDLE;
  static const int NB = 32;                          // historia 320 ms
  bool init = false, hasLast = false;
  V3 base = {0, 0, 0};
  uint32_t lastMs = 0;
  ShotEvent ev = {};
  int n = 0, over = 0, lastLoud = 0, quiet = 0;
  float sumAll = 0, sumAx = 0;
  V3 blk[NB] = {}, acc = {0, 0, 0};
  int blkHead = 0, blkCount = 0, accN = 0;

  bool accumulate(V3 a, V3 d, float m, int bore, ShotEvent &out) {
    n++;
    if (m > ev.peak) ev.peak = m;
    if (m >= threshold) over++;
    if (m >= threshold * 0.5f) lastLoud = n;
    if (fabsf(a.x) > 15.9f || fabsf(a.y) > 15.9f || fabsf(a.z) > 15.9f) ev.clipped = true;
    sumAll += m; sumAx += fabsf(comp(d, bore));
    if (n < WIN) return false;
    if (over < 2) { st = IDLE; return false; }       // pojedyncza probka = zaklocenie
    ev.durMs = (uint8_t)((lastLoud * 1000 + RATE_HZ - 1) / RATE_HZ);
    ev.axialPct = (uint8_t)(100.0f * sumAx / sumAll + 0.5f);
    lastMs = ev.tMs; hasLast = true;
    st = DEAD; quiet = 0;
    out = ev;
    return true;
  }

  void pushBlock(V3 a) {
    acc = add(acc, a);
    if (++accN < BLOCK) return;
    blk[blkHead] = mul(acc, 1.0f / BLOCK);
    blkHead = (blkHead + 1) % NB;
    if (blkCount < NB) blkCount++;
    acc = {0, 0, 0}; accN = 0;
  }

  // srednia z blokow 4..18 wstecz (ok. 180..30 ms przed strzalem)
  bool preAverage(V3 &o) {
    V3 s = {0, 0, 0}; int c = 0;
    for (int i = 4; i <= 18 && i <= blkCount; i++) { s = add(s, blk[(blkHead - i + NB) % NB]); c++; }
    o = c ? mul(s, 1.0f / c) : base;
    return c >= 10;
  }
};
