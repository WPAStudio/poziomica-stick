// Testy na komputerze:  c++ -std=c++17 -Iinclude test/host/test_shot.cpp -o /tmp/t && /tmp/t
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
#include "wave.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("BLAD %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static const float D = 57.29578f;
static bool near(float a, float b, float e) { return fabsf(a - b) <= e; }

// Ekran do strzelca (os Z = w tyl), bron poziomo: gora = +Y. Fizycznie poprawny model obrotu:
// przechyl w prawo i lufa w gore -> kierunek "gora" w ukladzie urzadzenia.
static V3 gravity(float cantDeg, float pitchDeg) {
  float c = cantDeg / D, p = pitchDeg / D;
  // x = prawo, y = gora, -z = lufa. Lufa w gore: skladowa "gory" wzdluz lufy (-z) dodatnia.
  // Przechyl w prawo (zgodnie z zegarem dla strzelca): prawy bok opada -> x "gory" ujemne.
  return {-sinf(c) * cosf(p), cosf(c) * cosf(p), -sinf(p)};
}

struct Sim {
  ShotDetector d; std::mt19937 rng{1}; std::normal_distribution<float> noise{0, 0.01f};
  std::vector<ShotEvent> ev; double t = 1000;
  void step(V3 a) {
    auto cl = [&](float v) { return fmaxf(-16, fminf(15.9995f, v + noise(rng))); };
    ShotEvent e;
    if (d.push({cl(a.x), cl(a.y), cl(a.z)}, (uint32_t)t, 2, e)) ev.push_back(e);
    t += 0.625;
  }
  void still(V3 g, int ms) { for (int i = 0; i < ms * 1.6; i++) step(g); }
  // odrzut: impuls w tyl (+z), potem hamowanie barkiem i drgania poprzeczne
  void shot(V3 g, float peak, int impulse = 4) {
    for (int i = 0; i < 96; i++) {
      float ax = i < impulse ? peak * sinf(3.1416f * (i + 1) / (impulse + 1)) : -peak * 0.1f * expf(-i / 20.f);
      float side = peak * 0.15f * expf(-i / 12.f) * sinf(i * 1.3f);
      step(add(g, {side, side * 0.5f, ax}));
    }
  }
};

int main() {
  for (float c : {-10.f, -1.f, 0.f, 1.f, 10.f}) for (float p : {-20.f, 0.f, 20.f}) {      // znaki i wartosci katow
    V3 g = gravity(c, p);
    Attitude a = computeAttitude(g, 0, false, nullptr);
    CHECK(a.valid && near(a.cant, c, 0.01f) && near(a.pitch, p, 0.01f));
    Attitude i = computeAttitude({-g.x, g.y, -g.z}, 0, true, nullptr);                    // ekran od strzelca + "odwr"
    CHECK(i.valid && near(i.cant, c, 0.01f) && near(i.pitch, p, 0.01f));
  }
  CHECK(!computeAttitude(gravity(0, 80), 0, false, nullptr).valid);
  { V3 r = gravity(3, 0); float ref[3] = {r.x, r.y, r.z};                                 // ZERO przechylu
    CHECK(near(computeAttitude(gravity(5, 10), 0, false, ref).cant, 2, 0.01f)); }

  V3 g = gravity(2, 5);
  { Sim s; s.still(g, 1000); s.shot(g, 60); s.still(g, 500);                              // mocny strzal, nasycenie
    CHECK(s.ev.size() == 1);
    if (s.ev.size()) { auto &e = s.ev[0]; Attitude a = computeAttitude(e.pre, 0, false, nullptr);
      CHECK(e.clipped && e.preOk && e.axialPct > 60 && near(e.tMs, 2000, 2));
      CHECK(near(a.cant, 2, 0.1f) && near(a.pitch, 5, 0.1f)); } }
  { Sim s; s.still(g, 1000); s.shot(g, 9); s.still(g, 500);                               // slaby odrzut
    CHECK(s.ev.size() == 1 && !s.ev[0].clipped && near(s.ev[0].peak, 9, 1)); }
  { Sim s; s.still(g, 500); for (int i = 0; i < 5; i++) { s.shot(g, 40); s.still(g, 140); }   // szybka seria co 200 ms
    CHECK(s.ev.size() == 5 && s.ev[0].preOk && !s.ev[1].preOk); }
  { Sim s; s.still(g, 500); s.step(add(g, {0, 0, 12})); s.still(g, 300);                  // pojedyncza probka = zaklocenie
    CHECK(s.ev.empty()); }
  { Sim s; for (int i = 0; i < 16000; i++) s.step(mul(gravity(40 * sinf(i / 300.f), 30 * sinf(i / 500.f)), 1 + 0.8f * sinf(i / 90.f)));
    CHECK(s.ev.empty()); }                                                                // machanie bronia
  { Sim s; s.d.deadMs = 1000; s.still(g, 500); s.shot(g, 40); s.still(g, 400); s.shot(g, 40); s.still(g, 1200); s.shot(g, 40); s.still(g, 200);
    CHECK(s.ev.size() == 2); }                                                            // martwy czas dla czterotaktu
  { Sim s; s.still(g, 500); for (int i = 0; i < 60; i++) s.step(add(g, {8 * sinf(i * 1.5f), 0, 0})); s.still(g, 200);
    CHECK(s.ev.size() == 1 && s.ev[0].axialPct < 20); }                                   // uderzenie z boku: zgloszone, ale osiowosc niska
  for (float thr : {2.f, 3.f, 4.f, 5.f, 6.f, 8.f, 10.f, 12.f}) {                          // kazdy prog z menu
    Sim a, b; a.d.threshold = b.d.threshold = thr;
    a.still(g, 500); a.shot(g, thr * 1.3f); a.still(g, 500);
    b.still(g, 500); b.shot(g, thr * 0.8f); b.still(g, 500);
    CHECK(a.ev.size() == 1 && b.ev.empty());
  }
  { // zapis wstrzasu: seria co 120 ms (zapisy zachodza na siebie), potem luka i nowa seria
    std::vector<WaveSample> mem(4 * WaveRecorder::LEN);
    WaveRecorder w; w.begin(mem.data(), 4);
    int no = 0, i = 0;
    auto run = [&](int samples) { for (int k = 0; k < samples; k++, i++) w.push({(i % 30000) / 2048.f, 0, 1}); };
    auto shot = [&] { run(ShotDetector::WIN); w.shot(++no); return i - ShotDetector::WIN; };  // zwraca indeks progu
    int trig[7] = {};
    run(500);
    for (int k = 1; k <= 6; k++) { trig[k] = shot(); CHECK(w.status(k) == WaveRecorder::PENDING); run(128); }
    run(400);
    CHECK(w.status(1) == WaveRecorder::NONE && w.status(2) == WaveRecorder::NONE && w.status(7) == WaveRecorder::NONE);
    for (int k = 3; k <= 6; k++) {
      CHECK(w.status(k) == WaveRecorder::READY);
      for (int s = 0; s < WaveRecorder::LEN; s++)
        if (w.data(k)[s].x != trig[k] - WaveRecorder::PRE + s || w.data(k)[s].z != 2048) { CHECK(!"probki"); break; }
    }
    shot(); w.gap(); CHECK(w.status(7) == WaveRecorder::NONE); run(400); CHECK(w.status(7) == WaveRecorder::NONE);
    w.reset(); no = 0; CHECK(w.status(1) == WaveRecorder::NONE); shot(); run(400); CHECK(w.status(1) == WaveRecorder::READY);
  }
  { // detektor + zapis: chwila strzalu wypada dokladnie na probce PRE
    std::vector<WaveSample> mem(WaveRecorder::LEN); WaveRecorder w; w.begin(mem.data(), 1); ShotDetector d; ShotEvent e;
    for (int k = 0; k < 2000; k++) { V3 a = {0, 1, k >= 1000 && k < 1010 ? 9.f : 0.f}; w.push(a); if (d.push(a, k, 2, e)) w.shot(1); }
    CHECK(w.status(1) == WaveRecorder::READY && mem[63].z == 0 && mem[64].z == 9 * 2048); }
  printf(fails ? "NIEPOWODZENIA: %d\n" : "OK\n", fails);
  return fails != 0;
}
