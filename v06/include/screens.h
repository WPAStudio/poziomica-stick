// Piec ekranow glownych (135x240). Bez zaleznosci od urzadzenia: ten sam kod rysuje na sticku i w podgladzie
// na komputerze (test/host/render_screens.cpp).
#pragma once
#include <M5GFX.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "modes.h"

static const uint16_t C_BG    = 0x0000;
static const uint16_t C_PANEL = 0x18C3;
static const uint16_t C_DIM   = 0x6B4D;
static const uint16_t C_TXT   = 0xFFFF;
static const uint16_t C_OK    = 0x07E0;
static const uint16_t C_RED   = 0xF800;
static const uint16_t C_BLUE  = 0x033F;
static const uint16_t C_WARN  = 0xFE00;
static const uint16_t C_ACC   = 0x05FF;

struct ScreenView {
  uint8_t  mode = MODE_LEVEL;
  bool     cantValid = true;
  float    cant = 0, tol = 1;
  bool     bars5 = true;
  bool     zeroFlash = false;        // bialy blysk po zapisaniu ZERO
  int32_t  remainMs = 0, totalMs = 1;
  bool     running = false, done = false, alarm = false;   // alarm = faza migania po koncu czasu
  bool     link = false, hit = false;
  unsigned shots = 0;
  int      battery = -1;
};

struct Area { int x, y, w, h; };

static const int SCR_W = 135, SCR_H = 240, TIMER_Y = 162;

// obszar, na ktorym pokazujemy komunikaty (ZERO, jasnosc, glosnosc)
static inline Area messageArea(uint8_t mode) {
  switch (mode) {
    case MODE_LEVEL:      return {0, 50, SCR_W, SCR_H - 50};
    case MODE_CLOCK:      return {0, 0, SCR_W, 222};
    case MODE_TIMER:      return {0, 0, SCR_W, TIMER_Y};
    case MODE_BARS_TIMER: return {0, 42, SCR_W, TIMER_Y - 42};
    default:              return {0, 0, SCR_W, SCR_H};
  }
}

static inline uint16_t levelColor(const ScreenView &v) {
  if (v.zeroFlash)               return C_TXT;
  if (!v.cantValid)              return C_PANEL;
  if (fabsf(v.cant) <= v.tol)    return C_OK;
  return v.cant < 0 ? C_RED : C_BLUE;
}

static inline void drawBars(LovyanGFX &cv, const ScreenView &v, int h) {
  int n = v.bars5 ? 5 : 3, k = n / 2;
  bool level = v.cantValid && fabsf(v.cant) <= v.tol;
  float steps = v.cantValid ? fabsf(v.cant) / v.tol : 0;
  int lit = steps >= k ? k : (int)steps;
  for (int i = 0; i < n; i++) {
    int x0 = i * SCR_W / n + (i ? 1 : 0);
    int x1 = (i + 1) * SCR_W / n - (i < n - 1 ? 1 : 0);
    uint16_t c = C_PANEL;
    if (i == k)                                               c = level ? C_OK : C_PANEL;
    else if (i < k && !level && v.cant < 0 && k - i <= lit)   c = C_RED;   // cant ma juz uwzgledniony Kierunek
    else if (i > k && !level && v.cant > 0 && i - k <= lit)   c = C_BLUE;
    cv.fillRect(x0, 0, x1 - x0, h, c);
  }
}

// cyfra z siedmiu segmentow o grubosci t
static inline void drawDigit(LovyanGFX &cv, int d, int x, int y, int w, int h, int t, uint16_t c) {
  static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   // bity: a b c d e f g
  uint8_t s = SEG[d % 10];
  int m = h / 2, up = t * 6 / 10, len = m - t * 9 / 10, low = h - up - len, r = t / 4;
  if (s & 0x01) cv.fillRoundRect(x + t, y, w - 2 * t, t, r, c);
  if (s & 0x02) cv.fillRoundRect(x + w - t, y + up, t, len, r, c);
  if (s & 0x04) cv.fillRoundRect(x + w - t, y + low, t, len, r, c);
  if (s & 0x08) cv.fillRoundRect(x + t, y + h - t, w - 2 * t, t, r, c);
  if (s & 0x10) cv.fillRoundRect(x, y + low, t, len, r, c);
  if (s & 0x20) cv.fillRoundRect(x, y + up, t, len, r, c);
  if (s & 0x40) cv.fillRoundRect(x + t, y + m - t / 2, w - 2 * t, t, r, c);
}

static inline uint16_t timeColor(const ScreenView &v) {
  if (v.alarm)                            return C_TXT;
  if (v.done)                             return C_RED;
  if (v.running && v.remainMs <= 10000)   return C_WARN;
  return C_TXT;
}

static inline void drawProgress(LovyanGFX &cv, const ScreenView &v, int y, int h) {
  float f = v.totalMs > 0 ? (float)v.remainMs / v.totalMs : 0;
  f = f < 0 ? 0 : f > 1 ? 1 : f;
  cv.fillRect(6, y, SCR_W - 12, h, C_PANEL);
  cv.fillRect(6, y, (int)((SCR_W - 12) * f), h, timeColor(v));
}

static inline int shownSeconds(const ScreenView &v) { return v.remainMs > 0 ? (v.remainMs + 999) / 1000 : 0; }

// timer w dolnej czesci ekranu: m:ss
static inline void drawTimerRow(LovyanGFX &cv, const ScreenView &v) {
  if (v.alarm) cv.fillRect(0, TIMER_Y + 2, SCR_W, SCR_H - TIMER_Y - 2, C_RED);
  uint16_t c = timeColor(v);
  int s = shownSeconds(v), y = 172;
  drawDigit(cv, s / 60, 19, y, 26, 46, 6, c);
  cv.fillRect(50, y + 12, 5, 5, c);
  cv.fillRect(50, y + 29, 5, 5, c);
  drawDigit(cv, s % 60 / 10, 60, y, 26, 46, 6, c);
  drawDigit(cv, s % 10, 92, y, 26, 46, 6, c);
  drawProgress(cv, v, 228, 5);
}

// sam timer: minuty nad sekundami
static inline void drawClock(LovyanGFX &cv, const ScreenView &v) {
  if (v.alarm) cv.fillScreen(C_RED);
  uint16_t c = timeColor(v);
  int s = shownSeconds(v);
  drawDigit(cv, s / 60, 44, 10, 47, 82, 10, c);
  drawDigit(cv, s % 60 / 10, 7, 106, 56, 108, 13, c);
  drawDigit(cv, s % 60 % 10, 72, 106, 56, 108, 13, c);
  drawProgress(cv, v, 226, 7);
}

static inline void drawBadge(LovyanGFX &cv, const char *txt, int x, int y, bool right, uint16_t fg, uint16_t bg) {
  cv.setFont(&fonts::Font2);
  int w = cv.textWidth(txt) + 8;
  if (right) x -= w;
  cv.fillRoundRect(x, y, w, 18, 4, bg);
  cv.setTextDatum(middle_center);
  cv.setTextColor(fg);
  cv.drawString(txt, x + w / 2, y + 9);
}

// polaczenie z eTarget i liczba strzalow (po strzale na chwile zmienia kolor), bateria tylko ponizej 20 %
static inline void drawStatus(LovyanGFX &cv, const ScreenView &v) {
  Area a = messageArea(v.mode);
  bool clock = v.mode == MODE_CLOCK;
  int y = clock ? 4 : a.y + a.h - 22;
  char buf[16];
  if (v.link) {
    uint16_t fg = v.hit ? C_BG : C_ACC, bg = v.hit ? C_WARN : C_BG;
    if (clock) {                                    // obok cyfry minut jest wasko: licznik pod napisem BT
      drawBadge(cv, "BT", 2, y, false, fg, bg);
      snprintf(buf, sizeof(buf), "%u", v.shots);
      drawBadge(cv, buf, 2, y + 20, false, fg, bg);
    } else {
      snprintf(buf, sizeof(buf), "BT %u", v.shots);
      drawBadge(cv, buf, 4, y, false, fg, bg);
    }
  }
  if (v.battery >= 0 && v.battery < 20) {
    snprintf(buf, sizeof(buf), "%d%%", v.battery);
    drawBadge(cv, buf, SCR_W - 4, y, true, C_RED, C_BG);
  }
}

// ekran glowny bez komunikatow
static inline void drawScreen(LovyanGFX &cv, const ScreenView &v) {
  cv.fillScreen(C_BG);
  if (v.mode == MODE_CLOCK) { drawClock(cv, v); return; }
  if (v.mode == MODE_LEVEL)      drawBars(cv, v, 48);
  if (v.mode == MODE_BARS_TIMER) drawBars(cv, v, 40);
  Area a = messageArea(v.mode);
  cv.fillRect(a.x, a.y, a.w, a.h, levelColor(v));
  if (hasTimer(v.mode)) drawTimerRow(cv, v);
}

static inline void drawModeList(LovyanGFX &cv, uint8_t sel) {
  static const char *const NAMES[MODE_COUNT] = {"1 Poziomica", "2 Poz.+klocki", "3 Timer", "4 Poz.+timer", "5 Klocki+timer"};
  cv.fillScreen(C_BG);
  cv.setFont(&fonts::Font2);
  cv.setTextDatum(middle_left);
  cv.setTextColor(C_ACC);
  cv.drawString("WYBIERZ TRYB", 6, 12);
  for (int i = 0; i < MODE_COUNT; i++) {
    int y = 26 + i * 38;
    bool on = MODE_ORDER[i] == sel;
    cv.fillRoundRect(6, y, SCR_W - 12, 34, 7, on ? C_ACC : C_PANEL);
    cv.setTextColor(on ? C_BG : C_TXT);
    cv.drawString(NAMES[i], 14, y + 17);
  }
  cv.setFont(&fonts::Font0);
  cv.setTextDatum(bottom_center);
  cv.setTextColor(C_DIM);
  cv.drawString("KEY2: zmien  KEY1: OK", SCR_W / 2, SCR_H - 4);
}
