// Bufor strzalow z rozszerzeniami i kolejnosc wysylania: Shot, ShotExt, nastepny strzal. Bez zaleznosci od Arduino.
#pragma once
#include "protocol.h"

class ShotLog {
 public:
  static const int SIZE = 64;
  uint16_t count() const { return n; }
  void clear() { n = sent = 0; extNext = false; }
  void add(const ShotPkt &s, const ShotExtPkt &e) { n++; shots[n % SIZE] = s; exts[n % SIZE] = e; }
  void skipAll() { sent = n; extNext = false; }                  // nikt nie slucha: zalegle tylko przez CMD_RESEND
  void resend(uint16_t from) { if (from && from <= n) { sent = from - 1; extNext = false; } }
  bool has(uint16_t no) const { return no && no <= n && n - no < SIZE; }

  // Jeden pakiet na wywolanie. sendX zwraca false = sprobuj ponownie pozniej.
  template <typename FS, typename FE> void pump(bool extWanted, FS sendShot, FE sendExt) {
    if (sent >= n) return;
    if (n - sent > SIZE) { sent = n - SIZE; extNext = false; }
    uint16_t no = sent + 1;
    if (!extNext) {
      if (!sendShot(shots[no % SIZE])) return;
      if (extWanted) { extNext = true; return; }
    } else if (extWanted && !sendExt(exts[no % SIZE])) return;
    extNext = false; sent = no;
  }

 private:
  ShotPkt    shots[SIZE];
  ShotExtPkt exts[SIZE];
  uint16_t n = 0, sent = 0;
  bool extNext = false;        // Shot nr sent+1 juz poszedl, teraz jego ShotExt
};
