// Testy rozszerzen BLE:  c++ -std=c++17 -Iinclude test/host/test_ext.cpp -o /tmp/x && /tmp/x BLE.md
// Z argumentem "--przyklady" wypisuje pakiety do dokumentacji.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "aim.h"
#include "shot.h"
#include "shotlog.h"
#include "timerlog.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("BLAD %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

template <typename T> static std::string hex(const T &t, size_t len = sizeof(T)) {
  std::string o; char b[3];
  for (size_t i = 0; i < len; i++) { snprintf(b, 3, "%02x", ((const uint8_t *)&t)[i]); o += b; }
  return o;
}

static void timerTests(uint32_t base) {   // base blisko 2^32 sprawdza przepelnienie zegara
  TimerLog t;
  CHECK(t.match(base).id == 0 && t.match(base).state == SR_NONE && t.match(base).elapsed == 0xFFFFFFFFu);
  t.start(base, 30);
  CHECK(t.match(base - 1).id == 0);
  RunMatch m = t.match(base);            CHECK(m.id == 1 && m.state == SR_DURING && m.elapsed == 0 && m.totalS == 30);
  m = t.match(base + 29999);             CHECK(m.state == SR_DURING && m.elapsed == 29999);
  m = t.match(base + 30000);             CHECK(m.id == 1 && m.state == SR_AFTER && m.elapsed == 30000);   // granica
  t.finish();
  CHECK(t.last().reason == TE_ELAPSED && t.last().end() == base + 30000);
  m = t.match(base + 45000);             CHECK(m.id == 1 && m.state == SR_AFTER && m.elapsed == 45000);
  t.start(base + 50000, 60);             // drugie odliczanie w tej samej serii
  m = t.match(base + 49999);             CHECK(m.id == 1 && m.state == SR_AFTER);     // strzal sprzed startu
  m = t.match(base + 50000);             CHECK(m.id == 2 && m.elapsed == 0);
  t.reset(base + 60000, TE_STOPPED);     // reczny reset
  CHECK(t.last().reason == TE_STOPPED && t.last().end() == base + 60000);
  m = t.match(base + 59990);             CHECK(m.id == 2 && m.state == SR_DURING);    // przetworzony po resecie
  m = t.match(base + 60000);             CHECK(m.id == 0 && m.state == SR_NONE);
  m = t.match(base + 61000);             CHECK(m.id == 0);
  t.start(base + 62000, 30);
  m = t.match(base + 61000);             CHECK(m.id == 0);                            // miedzy resetem a startem
  t.reset(base + 95000, TE_STOPPED);     // reset po uplywie czasu, zanim zauwazyl go timerUpdate
  CHECK(t.last().id == 3 && t.last().reason == TE_ELAPSED && t.last().end() == base + 92000);
  CHECK(t.match(base + 96000).id == 0);
  t.start(base + 100000, 30); t.reset(base + 101000, TE_MODE); CHECK(t.last().reason == TE_MODE);
  t.prune(base + 101000 + 20000);
  CHECK(t.match(base + 101000 + 0x80000005u).id == 0 && t.last().id == 4);            // po 25 dniach
}

struct Phone {   // odbiorca, ktory moze zgubic polaczenie albo miec pelne bufory
  std::vector<std::string> got; bool ext = true; int failEvery = 0, k = 0;
  bool take(const std::string &s) { if (failEvery && ++k % failEvery == 0) return false; got.push_back(s); return true; }
  void pump(ShotLog &l, int times = 400) {
    while (times--) l.pump(ext, [&](const ShotPkt &p) { return take("S" + hex(p)); }, [&](const ShotExtPkt &p) { return take("X" + hex(p)); });
  }
};
static ShotPkt shotPkt(uint16_t no) { ShotPkt p = {}; p.ver = 1; p.session = 7; p.no = no; p.tMs = no * 1000u; return p; }
static ShotExtPkt extPkt(uint16_t no) { ShotExtPkt p = {}; p.ver = 1; p.session = 7; p.no = no; p.tolerance = no % 2 ? 25 : 200; p.runId = 1 + no / 10; return p; }
static std::vector<std::string> want(int a, int b, bool ext = true) {
  std::vector<std::string> v;
  for (int i = a; i <= b; i++) { v.push_back("S" + hex(shotPkt(i))); if (ext) v.push_back("X" + hex(extPkt(i))); }
  return v;
}

static void logTests() {
  ShotLog l; int n = 0;
  auto add = [&](int c) { while (c--) { n++; l.add(shotPkt(n), extPkt(n)); } };
  { Phone p; add(3); p.pump(l); CHECK(p.got == want(1, 3)); }
  l.skipAll(); add(4); l.skipAll();                                      // rozlaczenie: 4 strzaly bez odbiorcy
  { Phone p; p.pump(l); CHECK(p.got.empty());
    l.resend(4); add(1); p.pump(l); CHECK(p.got == want(4, 8));          // zalegle + nowy, w kolejnosci
    p.got.clear(); l.resend(1); p.pump(l); CHECK(p.got == want(1, 8)); } // powtorka identyczna co do bajtu
  { Phone p; p.failEvery = 3; l.resend(1); p.pump(l); CHECK(p.got == want(1, 8)); }   // pelne bufory: nic nie ginie
  { Phone p; p.ext = false; l.resend(1); p.pump(l); CHECK(p.got == want(1, 8, false)); }   // stary klient v1
  { Phone p; l.resend(1); p.pump(l, 1); CHECK(p.got.size() == 1);        // zerwanie miedzy Shot a ShotExt
    l.skipAll(); Phone q; l.resend(1); q.pump(l); CHECK(q.got == want(1, 8)); }
  l.resend(0); l.resend(99); { Phone p; p.pump(l); CHECK(p.got.empty()); }
  add(92);                                                               // razem 100, bufor 64
  { Phone p; l.resend(1); p.pump(l); CHECK(p.got == want(37, 100)); }
  CHECK(l.has(37) && !l.has(36) && !l.has(101) && !l.has(0));
  l.clear(); { Phone p; l.resend(1); p.pump(l); CHECK(l.count() == 0 && p.got.empty()); }
}

static void aimTests(uint32_t base) {
  std::vector<AimSample> mem(3 * AimHistory::LEN); AimHistory h; h.begin(mem.data(), 3);
  auto feed = [&](int from, int to) { for (int i = from; i < to; i++) h.push({(int16_t)i, (int16_t)-i}, base + i * 20u); };
  feed(0, 10); h.shot(1, base + 180);                                    // tuz po starcie; probka z t = strzal odpada
  CHECK(h.get(1).count == 9 && h.data(1)[0].cant == 0 && h.data(1)[8].cant == 8 && h.get(1).last == base + 160);
  feed(10, 502); h.shot(2, base + 499 * 20 + 7);
  CHECK(h.get(2).count == 150 && h.data(2)[149].cant == 499 && h.data(2)[0].cant == 350 && h.data(2)[0].pitch == -350);
  CHECK(h.get(2).first == base + 350 * 20 && h.get(2).last == base + 499 * 20);
  h.gap(); feed(502, 510); h.shot(3, base + 600 * 20); CHECK(h.get(3).count == 8);
  CHECK(h.get(2).count == 150 && h.has(1, 3)); h.shot(4, base + 600 * 20); CHECK(!h.has(1, 4) && h.has(2, 4) && !h.has(5, 4));
}

static void detectorWrap() {                                             // strzal na przelomie zegara
  ShotDetector d; ShotEvent e; int n = 0; uint64_t us = ((uint64_t)1 << 32) * 1000 - 1000000;
  for (int k = 0; k < 4000; k++, us += 625) {
    bool hit = (k >= 1590 && k < 1600) || (k >= 2590 && k < 2600);
    if (d.push({0, 1, hit ? 9.f : 0.f}, (uint32_t)(us / 1000), 2, e)) n++;
  }
  CHECK(n == 2 && e.preOk && e.tMs < 1000);
}

struct Ex { const char *name; std::string h; };
static std::vector<Ex> examples() {
  HistoryChunk c = {5, 148, {-31, 402, 0x7FFF, 0x7FFF}};
  return {
    {"Stan", hex(StatePkt{1, 0x1B, 0x4A5C, 803865, -36, 412, 5, 88, 0})},
    {"Strzał", hex(ShotPkt{1, 0x09, 0x4A5C, 803865, 5, -36, 412, 1690, 9, 76})},
    {"Timer", hex(TimerPkt{1, TS_RUNNING, 803900, 86100, 120})},
    {"ExtInfo", hex(ExtInfoPkt{1, 7, 0x4A5C, 0x9C31E207, 42, 50, 2, 3000, 50, 64})},
    {"ShotExt, w trakcie", hex(ShotExtPkt{1, 3, 0x4A5C, 5, 50, 3, 33865, 2, 42, SR_DURING, 120})},
    {"ShotExt, dokładnie na końcu", hex(ShotExtPkt{1, 1, 0x4A5C, 6, 25, 3, 120000, 2, 42, SR_AFTER, 120})},
    {"ShotExt, bez odliczania, ocena nieważna", hex(ShotExtPkt{1, 0, 0x4A5C, 7, 50, 0, 0xFFFFFFFFu, 2, 42, SR_NONE, 0})},
    {"TimerExt, odlicza", hex(TimerExtPkt{1, TS_RUNNING, TE_NONE, 0, 3, 770000, 890000, 120, 42, 2})},
    {"TimerExt, zatrzymany ręcznie", hex(TimerExtPkt{1, TS_READY, TE_STOPPED, 0, 4, 900000, 912345, 60, 42, 2})},
    {"TimerExt, przepełnienie zegara", hex(TimerExtPkt{1, TS_RUNNING, TE_NONE, 0, 9, 4294957296u, 20000, 30, 42, 2})},
    {"History, nagłówek", hex(HistoryHeader{5, 0xFFFF, 0x4A5C, 150, 800860, 803840, 50, 0})},
    {"History, 2 ostatnie próbki", hex(c, 12)},
  };
}

int main(int argc, char **argv) {
  if (argc > 1 && !strcmp(argv[1], "--przyklady")) { for (auto &e : examples()) printf("%s|%s\n", e.name, e.h.c_str()); return 0; }
  for (uint32_t b : {1000u, 0xFFFFFFFFu - 29999u, 0xFFFFFFFFu - 40000u, 0xFFFFFFFFu - 60000u, 0xFFFFFFFFu}) timerTests(b);
  for (uint32_t b : {1000u, 0xFFFFFFFFu - 9500u}) aimTests(b);
  logTests(); detectorWrap();
  if (argc > 1) {                                                        // przyklady w dokumentacji = prawdziwe pakiety
    std::stringstream ss; ss << std::ifstream(argv[1]).rdbuf();
    for (auto &e : examples()) if (ss.str().find("`" + e.h + "`") == std::string::npos) { printf("BLAD brak przykladu: %s\n", e.name); fails++; }
  }
  printf(fails ? "NIEPOWODZENIA: %d\n" : "OK\n", fails);
  return fails != 0;
}
