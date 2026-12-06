// =====================================================================
//  ANTI-CANT + MOWIACY TIMER  -  M5Stack StickS3 (K150)
//
//  Dwa tryby (wybierane przy pierwszym uruchomieniu, potem w menu "Tryb"):
//    POZIOMICA          - caly ekran w kolorze + pasek 5 (lub 3) pol u gory
//    POZIOMICA + TIMER  - poziomica + mowiacy timer (jak w v03)
//
//  Wspolne:
//    KEY2 trzymaj 3 s        -> ZERO (po puszczeniu: 1 s uspokojenie + 1 s usredniania)
//    KEY1 + KEY2 razem 1.5 s -> menu ustawien (KEY2 = dalej, KEY1 = zmien / wykonaj)
//    KEY1 trzymaj            -> glosnosc: kolejny poziom (0..5, po 5 -> cisza)
//  Tryb POZIOMICA + TIMER:
//    KEY1 krotko -> start / w trakcie: stop + reset
//    KEY2 krotko -> zmiana czasu 120/90/60/30 s (mowi wybrany czas)
//  Tryb POZIOMICA:
//    KEY1 krotko -> jasnosc ekranu (kolejny poziom)
//
//  Poziomica: zielony = poziom, czerwony = odchylenie w lewo, niebieski = w prawo
//  Glos (tylko tryb z timerem): co 30 s aktualny czas, od 10 s co sekunde do zera.
// =====================================================================

#include <M5Unified.h>
#include <Preferences.h>
#include "voice.h"

// ------------------------- KONFIGURACJA ------------------------------
static const uint16_t PRESETS_S[]  = {120, 90, 60, 30};
static const float    TOLERANCES[] = {0.25f, 0.5f, 1.0f, 2.0f};
// Poziomy co ~6 dB. Glosnosc ~ VOL^2 * SPK_MAGNIFICATION (M5Unified). Domyslne StickS3 to magnification=1
// (bardzo cicho), dlatego podnosimy wzmocnienie cyfrowe.
static const uint8_t  SPK_MAGNIFICATION = 8;
static const uint8_t  VOLUMES[]    = {0, 45, 63, 89, 128, 182};    // 0 = cisza
static const uint8_t  BRIGHTS[]    = {40, 80, 130, 190, 255};       // jasnosc ekranu: 20/40/60/80/100 %
static const uint32_t AUTO_OFF_MS  = 10UL * 60UL * 1000UL;          // autowylaczenie po 10 min bezczynnosci
static const uint32_t CAL_SETTLE_MS = 1000;                         // kalibracja: czas na uspokojenie po nacisnieciu
static const uint32_t CAL_SAMPLE_MS = 1000;                         // kalibracja: czas usredniania
static const float    CAL_MAX_SPREAD = 0.05f;                       // [g] max rozrzut probek - wiecej = "ruch"
static const uint8_t  N_PRESETS = sizeof(PRESETS_S) / sizeof(PRESETS_S[0]);
static const uint8_t  N_TOL     = sizeof(TOLERANCES) / sizeof(TOLERANCES[0]);
static const uint8_t  N_VOL     = sizeof(VOLUMES) / sizeof(VOLUMES[0]);
static const uint8_t  N_BR      = sizeof(BRIGHTS) / sizeof(BRIGHTS[0]);

static const uint16_t C_BG    = 0x0000;
static const uint16_t C_PANEL = 0x18C3;
static const uint16_t C_DIM   = 0x6B4D;
static const uint16_t C_TXT   = 0xFFFF;
static const uint16_t C_OK    = 0x07E0;
static const uint16_t C_RED   = 0xF800;
static const uint16_t C_BLUE  = 0x033F;
static const uint16_t C_WARN  = 0xFE00;
static const uint16_t C_ACC   = 0x05FF;

// ------------------------- USTAWIENIA --------------------------------
enum : uint8_t { MODE_LEVEL = 0, MODE_TIMER = 1, MODE_UNSET = 0xFF };

struct Settings {
  uint8_t mode    = MODE_UNSET;  // MODE_UNSET -> pytamy przy starcie
  uint8_t axis    = 0;     // os lufy (uklad IMU): 0=Z (ekran do strzelca), 1=Y, 2=X
  bool    invert  = false;
  uint8_t tolIdx  = 3;     // 2.0 stopnia
  uint8_t volIdx  = 5;
  bool    flip    = false;
  uint8_t preset  = 0;     // 120 s
  bool    cal     = false;
  uint8_t calAxis = 0;
  uint8_t brIdx   = 3;     // 80 %
  bool    bars5   = true;  // pasek w trybie POZIOMICA: 5 pol (false = 3 pola)
  float   ref[3]  = {0, 0, 0};
} S;

// uklad ustawien z v03 (klucz "st1") - tylko do jednorazowej migracji
struct SettingsV1 {
  uint8_t axis; bool invert; uint8_t tolIdx, volIdx; bool flip; uint8_t preset; bool cal; uint8_t calAxis; float ref[3];
};

static Preferences prefs;
static void saveSettings() { prefs.begin("stick", false); prefs.putBytes("st2", &S, sizeof(S)); prefs.end(); }
static bool validSettings(const Settings &t) {
  return (t.mode == MODE_LEVEL || t.mode == MODE_TIMER || t.mode == MODE_UNSET) && t.axis < 3 &&
         t.tolIdx < N_TOL && t.volIdx < N_VOL && t.preset < N_PRESETS && t.brIdx < N_BR && t.calAxis < 3 &&
         isfinite(t.ref[0]) && isfinite(t.ref[1]) && isfinite(t.ref[2]);
}
static void loadSettings() {
  prefs.begin("stick", true);
  bool ok = false;
  if (prefs.getBytesLength("st2") == sizeof(Settings)) {
    Settings t; prefs.getBytes("st2", &t, sizeof(t));
    if (validSettings(t)) { S = t; ok = true; }
  }
  if (!ok && prefs.getBytesLength("st1") == sizeof(SettingsV1)) {   // migracja z v03 (zachowuje ZERO)
    SettingsV1 o; prefs.getBytes("st1", &o, sizeof(o));
    Settings t;
    t.axis = o.axis; t.invert = o.invert; t.tolIdx = o.tolIdx; t.volIdx = o.volIdx; t.flip = o.flip;
    t.preset = o.preset; t.cal = o.cal; t.calAxis = o.calAxis;
    t.ref[0] = o.ref[0]; t.ref[1] = o.ref[1]; t.ref[2] = o.ref[2];
    if (validSettings(t)) S = t;
  }
  prefs.end();
}

// ------------------------- WEKTORY -----------------------------------
struct V3 { float x, y, z; };
static inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3    sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline V3    add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline V3    mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
static inline V3    cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static inline float norm(V3 a) { return sqrtf(dot(a, a)); }
static inline float comp(V3 a, int i) { return i == 0 ? a.x : (i == 1 ? a.y : a.z); }
static inline int   axisComp(uint8_t ax) { return ax == 0 ? 2 : (ax == 1 ? 1 : 0); }
static V3 unitAxis(int c, float s) { V3 r = {0, 0, 0}; if (c == 0) r.x = s; else if (c == 1) r.y = s; else r.z = s; return r; }
static inline V3 vmin(V3 a, V3 b) { return {fminf(a.x, b.x), fminf(a.y, b.y), fminf(a.z, b.z)}; }
static inline V3 vmax(V3 a, V3 b) { return {fmaxf(a.x, b.x), fmaxf(a.y, b.y), fmaxf(a.z, b.z)}; }

// ------------------------- STAN --------------------------------------
static M5Canvas cv(&M5.Display);
static int W = 135, H = 240;

static V3    g = {0, 0, 1};
static bool  gInit = false;
static float cant = 0;
static bool  cantValid = false;
static uint32_t zeroFlashUntil = 0;
static uint32_t volOverlayUntil = 0;
static uint32_t brOverlayUntil = 0;
static uint32_t lastActivity = 0;
static V3       activityRef = {0, 0, 0};

enum TState { T_IDLE, T_RUN, T_DONE };
static TState   ts = T_IDLE;
static uint32_t tEnd = 0, tDoneAt = 0;
static int32_t  tRemain = 0;
static int      lastSec = -1;

// wybor trybu przy pierwszym uruchomieniu
static bool    modeSelect = false;
static uint8_t modeSel = MODE_LEVEL;

enum MenuItem : uint8_t { M_MODE, M_CAL, M_BRIGHT, M_BARS, M_AXIS, M_INV, M_TOL, M_VOL, M_FLIP, M_DELZERO, M_EXIT, MENU_N };
static const uint8_t MENU_VISIBLE = 8;
static bool    menuOpen = false;
static uint8_t menuSel = M_EXIT;

// kalibracja (ZERO)
enum CalState { CAL_OFF, CAL_WAIT_RELEASE, CAL_SETTLE, CAL_SAMPLE, CAL_OK, CAL_FAIL };
static CalState calSt = CAL_OFF;
static uint32_t calT0 = 0;
static V3       calSum, calMin, calMax;
static int      calN = 0;
static bool     calScreen = false;    // ekran kalibracji otwarty z menu

static bool     comboLatch = false;   // ignoruj klikniecia po kombinacji / dlugim trzymaniu
static uint32_t comboT0 = 0;
static bool     zeroFired = false;

static inline bool calBusy() { return calSt == CAL_WAIT_RELEASE || calSt == CAL_SETTLE || calSt == CAL_SAMPLE; }

// =====================================================================
//  Dzwiek / ekran
// =====================================================================
static void say(int seconds) {
  for (auto &c : VOICE_CLIPS) {
    if (c.seconds == seconds) { M5.Speaker.playWav(c.data, c.len, 1, 0, true); return; }
  }
}
static void beep(float f, uint32_t ms) { M5.Speaker.tone(f, ms, 1, true); }
static void applyBrightness() { M5.Display.setBrightness(BRIGHTS[S.brIdx]); }

// =====================================================================
//  Poziomica
// =====================================================================
static void imuUpdate() {
  if (!M5.Imu.update()) return;
  float ax, ay, az;
  M5.Imu.getAccel(&ax, &ay, &az);
  V3 a = {ax, ay, az};
  if (norm(a) < 0.2f) return;
  if (calSt == CAL_SAMPLE) {                 // surowe probki do kalibracji (bez filtra)
    if (calN == 0) { calMin = a; calMax = a; }
    calSum = add(calSum, a); calMin = vmin(calMin, a); calMax = vmax(calMax, a); calN++;
  }
  if (!gInit) { g = a; gInit = true; return; }
  const float k = 0.10f;
  g = {g.x + k * (a.x - g.x), g.y + k * (a.y - g.y), g.z + k * (a.z - g.z)};
}

static void computeCant() {
  int bc = axisComp(S.axis);
  V3 b = unitAxis(bc, 1);
  V3 p = sub(g, mul(b, dot(g, b)));
  float gn = norm(g), pn = norm(p);
  if (gn < 0.2f || pn < 0.5f * gn) { cantValid = false; return; }
  V3 r;
  if (S.cal && S.calAxis == S.axis) r = {S.ref[0], S.ref[1], S.ref[2]};
  else {
    int best = -1; float bv = 0;
    for (int i = 0; i < 3; i++) {
      if (i == bc) continue;
      float c = comp(p, i);
      if (fabsf(c) > fabsf(bv)) { bv = c; best = i; }
    }
    r = unitAxis(best, bv >= 0 ? 1 : -1);
  }
  float a = atan2f(dot(cross(r, p), b), dot(r, p)) * 57.29578f;
  cant = S.invert ? -a : a;
  cantValid = true;
}

// ZERO: czekamy na puszczenie przyciskow, 1 s uspokojenia, 1 s usredniania surowych probek
static void calStart() {
  bool pressed = M5.BtnA.isPressed() || M5.BtnB.isPressed();
  calSt = pressed ? CAL_WAIT_RELEASE : CAL_SETTLE;
  calT0 = millis();
  beep(1800, 40);
}

static void calFail() {
  calSt = CAL_FAIL; calT0 = millis();
  beep(500, 400);
}

static void calFinish() {
  float spread = 0;
  if (calN > 0) {
    V3 d = sub(calMax, calMin);
    spread = fmaxf(d.x, fmaxf(d.y, d.z));
  }
  Serial.printf("[CAL] n=%d spread=%.3f g\n", calN, spread);
  if (calN < 20 || spread > CAL_MAX_SPREAD) { calFail(); return; }
  V3 m = mul(calSum, 1.0f / calN);
  V3 b = unitAxis(axisComp(S.axis), 1);
  V3 p = sub(m, mul(b, dot(m, b)));
  float pn = norm(p);
  if (pn < 0.5f * norm(m)) { calFail(); return; }   // os lufy za bardzo pionowo
  p = mul(p, 1.0f / pn);
  S.ref[0] = p.x; S.ref[1] = p.y; S.ref[2] = p.z;
  S.cal = true; S.calAxis = S.axis;
  saveSettings();
  calSt = CAL_OK; calT0 = millis();
  zeroFlashUntil = millis() + 400;
  beep(2500, 80); delay(120); beep(2500, 80);
}

static void calUpdate() {
  uint32_t now = millis();
  switch (calSt) {
    case CAL_WAIT_RELEASE:
      if (!M5.BtnA.isPressed() && !M5.BtnB.isPressed()) { calSt = CAL_SETTLE; calT0 = now; }
      break;
    case CAL_SETTLE:
      if (now - calT0 >= CAL_SETTLE_MS) {
        calSt = CAL_SAMPLE; calT0 = now;
        calSum = {0, 0, 0}; calN = 0;
      }
      break;
    case CAL_SAMPLE:
      if (now - calT0 >= CAL_SAMPLE_MS) calFinish();
      break;
    case CAL_OK:
    case CAL_FAIL:
      if (!calScreen && now - calT0 > 1500) calSt = CAL_OFF;   // na ekranie kalibracji komunikat zostaje
      break;
    default: break;
  }
}

// 0..1 postep kalibracji (do paska)
static float calProgress() {
  uint32_t now = millis();
  if (calSt == CAL_SETTLE) return 0.5f * constrain((now - calT0) / (float)CAL_SETTLE_MS, 0.f, 1.f);
  if (calSt == CAL_SAMPLE) return 0.5f + 0.5f * constrain((now - calT0) / (float)CAL_SAMPLE_MS, 0.f, 1.f);
  return 0;
}

// =====================================================================
//  Timer
// =====================================================================
static uint32_t presetMs() { return (uint32_t)PRESETS_S[S.preset] * 1000UL; }

static void timerReset() { ts = T_IDLE; tRemain = presetMs(); lastSec = -1; }

static void timerStart() {
  tRemain = presetMs();
  tEnd = millis() + tRemain;
  ts = T_RUN;
  lastSec = PRESETS_S[S.preset];
  say(lastSec);                 // od razu mowi czas startowy
}

static void timerUpdate() {
  if (ts != T_RUN) return;
  int32_t r = (int32_t)(tEnd - millis());
  if (r <= 0) {
    ts = T_DONE; tRemain = 0; tDoneAt = millis();
    say(0);
    return;
  }
  tRemain = r;
  int sec = (r + 999) / 1000;   // zaokraglenie w gore = to, co widac na ekranie
  if (sec != lastSec) {
    lastSec = sec;
    if (sec <= 10 || sec % 30 == 0) say(sec);
  }
}

// =====================================================================
//  Przyciski
// =====================================================================
static void menuAction() {
  switch (menuSel) {
    case M_MODE:    S.mode = (S.mode == MODE_TIMER) ? MODE_LEVEL : MODE_TIMER; timerReset(); break;
    case M_CAL:     menuOpen = false; calScreen = true; calSt = CAL_OFF; return;
    case M_BRIGHT:  S.brIdx = (S.brIdx + 1) % N_BR; applyBrightness(); break;
    case M_BARS:    S.bars5 = !S.bars5; break;
    case M_AXIS:    S.axis = (S.axis + 1) % 3; break;
    case M_INV:     S.invert = !S.invert; break;
    case M_TOL:     S.tolIdx = (S.tolIdx + 1) % N_TOL; break;
    case M_VOL:     S.volIdx = (S.volIdx + 1) % N_VOL; M5.Speaker.setVolume(VOLUMES[S.volIdx]); say(10); break;  // podglad
    case M_FLIP:    S.flip = !S.flip; M5.Display.setRotation(S.flip ? 2 : 0); break;
    case M_DELZERO: S.cal = false; beep(1200, 120); break;
    case M_EXIT:    menuOpen = false; break;
  }
  saveSettings();
}

static void handleButtons() {
  auto &A = M5.BtnA;
  auto &B = M5.BtnB;
  uint32_t now = millis();
  if (A.isPressed() || B.isPressed()) lastActivity = now;

  // --- wybor trybu przy pierwszym uruchomieniu
  if (modeSelect) {
    if (B.wasClicked()) { modeSel = modeSel == MODE_LEVEL ? MODE_TIMER : MODE_LEVEL; beep(2200, 25); }
    if (A.wasClicked()) {
      S.mode = modeSel; saveSettings();
      modeSelect = false; timerReset();
      beep(1800, 60);
    }
    return;
  }

  // --- kombinacja obu przyciskow -> menu
  if (A.isPressed() && B.isPressed()) {
    if (!comboLatch) { comboLatch = true; comboT0 = now; zeroFired = true; }
    else if (comboT0 && now - comboT0 > 1500) {
      comboT0 = 0;
      menuOpen = !menuOpen; menuSel = M_EXIT;
      calScreen = false; calSt = CAL_OFF;
      beep(1800, 60);
    }
    return;
  }
  if (comboLatch) {                         // czekamy na puszczenie obu
    if (!A.isPressed() && !B.isPressed()) { comboLatch = false; zeroFired = false; }
    return;
  }

  // --- ekran kalibracji
  if (calScreen) {
    if (B.wasClicked()) { calScreen = false; calSt = CAL_OFF; beep(2200, 25); return; }
    if (A.wasClicked() && !calBusy()) calStart();
    return;
  }

  // --- menu
  if (menuOpen) {
    if (B.wasClicked()) { menuSel = (menuSel + 1) % MENU_N; beep(2200, 25); }
    if (A.wasClicked()) menuAction();
    return;
  }

  // --- KEY2 trzymany 3 s -> ZERO (zablokowane w trakcie odliczania)
  if (B.isPressed() && !zeroFired && B.pressedFor(3000)) {
    zeroFired = true;
    if (S.mode == MODE_TIMER && ts == T_RUN) beep(500, 300);
    else calStart();
  }
  if (B.wasReleased()) zeroFired = false;   // klik nie odpali sie po dlugim trzymaniu (M5Unified)
  if (calBusy()) return;                    // w trakcie zerowania nic innego nie reaguje

  // --- KEY1 przytrzymany -> nastepny poziom glosnosci (dziala tez w trakcie odliczania)
  if (A.wasHold()) {
    S.volIdx = (S.volIdx + 1) % N_VOL;
    M5.Speaker.setVolume(VOLUMES[S.volIdx]);
    saveSettings();
    volOverlayUntil = now + 1500; brOverlayUntil = 0;
    if (S.volIdx) beep(2000, 80);
  }

  if (S.mode == MODE_LEVEL) {
    if (A.wasClicked()) {                   // jasnosc
      S.brIdx = (S.brIdx + 1) % N_BR;
      applyBrightness();
      saveSettings();
      brOverlayUntil = now + 1500; volOverlayUntil = 0;
    }
    return;
  }

  if (A.wasClicked()) {
    if (ts == T_RUN) { timerReset(); beep(700, 150); }
    else timerStart();                        // IDLE lub DONE
  }
  if (B.wasClicked() && ts != T_RUN) {
    S.preset = (S.preset + 1) % N_PRESETS;
    saveSettings();
    timerReset();
    say(PRESETS_S[S.preset]);
  }
}

// =====================================================================
//  Ekran
// =====================================================================
static void fmtTime(char *buf, size_t n, int32_t ms) {
  int sec = (ms + 999) / 1000;
  snprintf(buf, n, "%d:%02d", sec / 60, sec % 60);
}

static uint16_t levelColor() {
  float tol = TOLERANCES[S.tolIdx];
  uint16_t col;
  if (!cantValid)              col = C_PANEL;
  else if (fabsf(cant) <= tol) col = C_OK;
  else if (cant < 0)           col = C_RED;
  else                         col = C_BLUE;
  if (millis() < zeroFlashUntil) col = C_TXT;
  return col;
}

// okienko z komunikatem na srodku obszaru (x, y, w, h)
static void drawBox(int x, int y, int w, int h, const char *l1, const char *l2, uint16_t c) {
  int bw = w - 12, bh = 52;
  int bx = x + 6, by = y + (h - bh) / 2;
  cv.fillRoundRect(bx, by, bw, bh, 8, C_BG);
  cv.drawRoundRect(bx, by, bw, bh, 8, c);
  cv.setFont(&fonts::Font2);
  cv.setTextDatum(middle_center);
  cv.setTextColor(c);
  cv.drawString(l1, x + w / 2, by + 16);
  if (l2) cv.drawString(l2, x + w / 2, by + 36);
}

// stan zerowania na obszarze poziomicy
static void drawCalOverlay(int x, int y, int w, int h) {
  if (calBusy()) {
    drawBox(x, y, w, h, "NIE RUSZAJ", nullptr, C_WARN);
    int by = y + (h - 52) / 2 + 34;
    cv.drawRect(x + 16, by, w - 32, 8, C_DIM);
    cv.fillRect(x + 17, by + 1, (int)((w - 34) * calProgress()), 6, C_WARN);
  } else if (calSt == CAL_FAIL) {
    drawBox(x, y, w, h, "RUCH!", "powtorz ZERO", C_RED);
  } else if (calSt == CAL_OK && millis() >= zeroFlashUntil) {
    drawBox(x, y, w, h, "ZERO OK", nullptr, C_OK);
  }
}

// pasek przytrzymania KEY2 (ZERO)
static void drawZeroHold(int x, int y, int w) {
  if (M5.BtnB.isPressed() && !zeroFired && !comboLatch && M5.BtnB.pressedFor(600)) {
    float f = constrain((millis() - M5.BtnB.lastChange()) / 3000.0f, 0.f, 1.f);
    cv.fillRect(x, y, w, 6, C_BG);
    cv.fillRect(x, y, (int)(w * f), 6, ts == T_RUN ? C_RED : C_TXT);
  }
}

static void drawMain() {
  uint32_t now = millis();
  cv.fillScreen(C_BG);
  bool landscape = W > H;
  int timerSize = landscape ? 100 : 82;
  // obszary: poziomica (lx,ly,lw,lh), timer (tx,ty,tw,th)
  int lx = 0, ly = 0, lw = landscape ? W - timerSize : W, lh = landscape ? H : H - timerSize;
  int tx = landscape ? lw : 0, ty = landscape ? 0 : lh, tw = landscape ? timerSize : W, th = landscape ? H : timerSize;

  // --- poziomica: tylko kolor
  cv.fillRoundRect(lx + 2, ly + 2, lw - 4, lh - 4, 10, levelColor());
  drawZeroHold(lx + 10, ly + lh - 14, lw - 20);
  drawCalOverlay(lx, ly, lw, lh);

  // --- timer
  bool flash = ts == T_DONE && now - tDoneAt < 5000 && (now / 250) % 2 == 0;
  if (flash) cv.fillRoundRect(tx + 2, ty + 2, tw - 4, th - 4, 8, C_RED);

  char buf[16];
  fmtTime(buf, sizeof(buf), ts == T_IDLE ? (int32_t)presetMs() : tRemain);
  uint16_t tcol = C_TXT;
  if (ts == T_RUN && tRemain <= 10000) tcol = C_WARN;
  if (ts == T_DONE) tcol = flash ? C_TXT : C_RED;
  cv.setFont(&fonts::Font7);
  cv.setTextDatum(middle_center);
  float sz = 1.0f;
  while (cv.textWidth(buf) * sz > tw - 8 && sz > 0.4f) sz -= 0.05f;
  cv.setTextSize(sz);
  cv.setTextColor(tcol);
  cv.drawString(buf, tx + tw / 2, ty + th / 2 - 8);
  cv.setTextSize(1);

  // pasek postepu odliczania
  float prog = ts == T_IDLE ? 1.0f : (float)tRemain / presetMs();
  int by = ty + th - 18;
  cv.drawRect(tx + 6, by, tw - 12, 5, C_DIM);
  cv.fillRect(tx + 7, by + 1, (int)((tw - 14) * constrain(prog, 0.f, 1.f)), 3, ts == T_DONE ? C_RED : tcol);

  // podglad glosnosci (po przytrzymaniu KEY1)
  if (now < volOverlayUntil) {
    cv.fillRoundRect(tx + 2, ty + 2, tw - 4, th - 4, 8, C_PANEL);
    int cx = tx + 18, cy = ty + th / 2;
    cv.fillRect(cx - 8, cy - 5, 6, 10, C_TXT);                     // glosnik
    cv.fillTriangle(cx - 3, cy, cx + 6, cy - 11, cx + 6, cy + 11, C_TXT);
    cv.fillRect(cx - 3, cy - 5, 9, 10, C_TXT);
    int bx = cx + 16, bw = (tx + tw - 10 - bx) / (N_VOL - 1);
    for (int i = 1; i < N_VOL; i++) {
      int bh = 6 + i * 6;
      int x = bx + (i - 1) * bw;
      if (i <= S.volIdx) cv.fillRect(x, cy + 15 - bh, bw - 3, bh, C_ACC);
      else               cv.drawRect(x, cy + 15 - bh, bw - 3, bh, C_DIM);
    }
    if (S.volIdx == 0) { cv.drawLine(bx, cy - 14, tx + tw - 12, cy + 14, C_RED); cv.drawLine(bx, cy + 14, tx + tw - 12, cy - 14, C_RED); }
    return;
  }

  // presety (male kropki) + bateria
  int dotsY = ty + th - 7;
  for (int i = 0; i < N_PRESETS; i++) {
    int x = tx + tw / 2 + (i - (N_PRESETS - 1) / 2.0f) * 10;
    if (i == S.preset) cv.fillCircle(x, dotsY, 3, C_ACC); else cv.drawCircle(x, dotsY, 3, C_DIM);
  }
  int bat = M5.Power.getBatteryLevel();
  if (bat >= 0) {
    cv.setFont(&fonts::Font0);
    cv.setTextDatum(middle_right);
    cv.setTextColor(bat < 20 ? C_RED : C_DIM);
    snprintf(buf, sizeof(buf), "%d%%", bat);
    cv.drawString(buf, tx + tw - 4, dotsY);
  }
}

// Tryb POZIOMICA: u gory pasek pol (1/5 ekranu, bez wolnych miejsc), reszta ekranu w kolorze
static void drawLevel() {
  uint32_t now = millis();
  cv.fillScreen(C_BG);
  int barH = H / 5;
  int n = S.bars5 ? 5 : 3, k = n / 2;
  float tol = TOLERANCES[S.tolIdx];
  int lit = 0;
  if (cantValid) lit = min(k, (int)(fabsf(cant) / tol));
  bool level = cantValid && fabsf(cant) <= tol;
  for (int i = 0; i < n; i++) {
    int x0 = i * W / n + (i ? 1 : 0);
    int x1 = (i + 1) * W / n - (i < n - 1 ? 1 : 0);
    uint16_t c = C_PANEL;
    if (i == k)                                  c = level ? C_OK : C_PANEL;
    else if (i < k && cantValid && cant < 0 && k - i <= lit) c = C_RED;   // cant ma juz uwzgledniony Kierunek
    else if (i > k && cantValid && cant > 0 && i - k <= lit) c = C_BLUE;
    cv.fillRect(x0, 0, x1 - x0, barH, c);
  }
  int y = barH + 2;
  cv.fillRect(0, y, W, H - y, levelColor());
  drawZeroHold(10, H - 14, W - 20);
  drawCalOverlay(0, y, W, H - y);

  char buf[16];
  if (now < brOverlayUntil) {
    snprintf(buf, sizeof(buf), "%d%%", (S.brIdx + 1) * 100 / N_BR);
    drawBox(0, y, W, H - y, "JASNOSC", buf, C_TXT);
  } else if (now < volOverlayUntil) {
    if (S.volIdx) snprintf(buf, sizeof(buf), "%d / %d", S.volIdx, N_VOL - 1); else snprintf(buf, sizeof(buf), "cisza");
    drawBox(0, y, W, H - y, "GLOSNOSC", buf, C_TXT);
  }

  int bat = M5.Power.getBatteryLevel();       // tylko przy slabej baterii
  if (bat >= 0 && bat < 20) {
    snprintf(buf, sizeof(buf), "%d%%", bat);
    cv.setFont(&fonts::Font2);
    cv.setTextDatum(bottom_right);
    cv.fillRoundRect(W - 40, H - 22, 36, 18, 4, C_BG);
    cv.setTextColor(C_RED);
    cv.drawString(buf, W - 7, H - 5);
  }
}

static void drawModeSelect() {
  cv.fillScreen(C_BG);
  cv.setFont(&fonts::Font2);
  cv.setTextDatum(middle_left);
  cv.setTextColor(C_ACC);
  cv.drawString("WYBIERZ TRYB", 6, 12);
  const char *l1[] = {"POZIOMICA", "POZIOMICA"};
  const char *l2[] = {nullptr, "+ TIMER"};
  for (int i = 0; i < 2; i++) {
    int y = 30 + i * 74;
    bool sel = modeSel == i;
    cv.fillRoundRect(6, y, W - 12, 64, 8, sel ? C_ACC : C_PANEL);
    cv.setTextDatum(middle_center);
    cv.setTextColor(sel ? C_BG : C_TXT);
    if (l2[i]) { cv.drawString(l1[i], W / 2, y + 22); cv.drawString(l2[i], W / 2, y + 42); }
    else cv.drawString(l1[i], W / 2, y + 32);
  }
  cv.setFont(&fonts::Font0);
  cv.setTextDatum(bottom_center);
  cv.setTextColor(C_DIM);
  cv.drawString("zmiana pozniej: menu", W / 2, H - 16);
  cv.drawString("KEY2: zmien  KEY1: OK", W / 2, H - 2);
}

static const char *zeroState() {
  if (!S.cal) return "brak";
  return S.calAxis == S.axis ? "jest" : "inna os";
}

static void drawCal() {
  cv.fillScreen(C_BG);
  cv.setFont(&fonts::Font2);
  cv.setTextDatum(middle_left);
  cv.setTextColor(C_ACC);
  cv.drawString("KALIBRACJA", 6, 12);
  cv.setTextDatum(middle_right);
  cv.setTextColor(C_DIM);
  cv.drawString(zeroState(), W - 6, 12);

  // aktualny przechyl
  char buf[16];
  if (cantValid) snprintf(buf, sizeof(buf), "%+.2f", cant); else snprintf(buf, sizeof(buf), "--");
  cv.setFont(&fonts::Font4);
  cv.setTextDatum(middle_center);
  cv.setTextColor(cantValid && fabsf(cant) <= TOLERANCES[S.tolIdx] ? C_OK : C_TXT);
  cv.drawString(buf, W / 2, 56);
  cv.setFont(&fonts::Font2);
  cv.setTextColor(C_DIM);
  cv.drawString("przechyl [st]", W / 2, 82);

  // instrukcja / stan
  const char *a = "Ustaw bron", *b = "poziomo, KEY1";
  uint16_t c = C_TXT;
  if (calBusy())             { a = "Nie ruszaj"; b = calSt == CAL_SAMPLE ? "pomiar..." : "czekam..."; c = C_WARN; }
  else if (calSt == CAL_OK)  { a = "ZERO zapisane"; b = "KEY2: wyjdz"; c = C_OK; }
  else if (calSt == CAL_FAIL){ a = "Ruch - powtorz"; b = "KEY1: jeszcze raz"; c = C_RED; }
  cv.setTextColor(c);
  cv.drawString(a, W / 2, 124);
  cv.drawString(b, W / 2, 144);

  int by = 166;
  cv.drawRect(10, by, W - 20, 8, C_DIM);
  float f = calBusy() ? calProgress() : (calSt == CAL_OK ? 1.f : 0.f);
  cv.fillRect(11, by + 1, (int)((W - 22) * f), 6, calSt == CAL_OK ? C_OK : C_WARN);

  cv.setFont(&fonts::Font0);
  cv.setTextDatum(bottom_center);
  cv.setTextColor(C_DIM);
  cv.drawString("1 s spokoju + 1 s pomiaru", W / 2, H - 16);
  cv.drawString("KEY1: zeruj  KEY2: wyjdz", W / 2, H - 2);
}

static void drawMenu() {
  cv.fillScreen(C_BG);
  cv.setFont(&fonts::Font2);
  cv.setTextDatum(middle_left);
  cv.setTextColor(C_ACC);
  cv.drawString("USTAWIENIA", 6, 10);
  char pos[8]; snprintf(pos, sizeof(pos), "%d/%d", menuSel + 1, MENU_N);
  cv.setTextDatum(middle_right);
  cv.setTextColor(C_DIM);
  cv.drawString(pos, W - 6, 10);

  char tol[8]; snprintf(tol, sizeof(tol), "%.2g", TOLERANCES[S.tolIdx]);
  char vol[4]; snprintf(vol, sizeof(vol), "%d", S.volIdx);
  char br[6];  snprintf(br, sizeof(br), "%d%%", (S.brIdx + 1) * 100 / N_BR);
  const char *axN[] = {"Z", "Y", "X"};
  const char *lab[MENU_N] = {"Tryb", "Kalibracja", "Jasnosc", "Pasek", "Os lufy", "Kierunek",
                             "Tolerancja", "Glosnosc", "Ekran", "Usun ZERO", "Wyjdz"};
  const char *val[MENU_N] = {S.mode == MODE_TIMER ? "P+T" : "Poz", ">", br, S.bars5 ? "5" : "3",
                             axN[S.axis], S.invert ? "odwr" : "norm", tol, vol, S.flip ? "180" : "0",
                             zeroState(), ""};
  int top = menuSel < MENU_VISIBLE ? 0 : menuSel - MENU_VISIBLE + 1;
  int rowH = (H - 36) / MENU_VISIBLE;
  for (int j = 0; j < MENU_VISIBLE && top + j < MENU_N; j++) {
    int i = top + j;
    int y = 20 + j * rowH;
    bool sel = i == menuSel;
    cv.fillRoundRect(3, y, W - 6, rowH - 3, 5, sel ? C_ACC : C_PANEL);
    cv.setTextDatum(middle_left);
    cv.setTextColor(sel ? C_BG : C_TXT);
    cv.drawString(lab[i], 8, y + (rowH - 3) / 2);
    cv.setTextDatum(middle_right);
    cv.drawString(val[i], W - 8, y + (rowH - 3) / 2);
  }
  cv.setFont(&fonts::Font0);
  cv.setTextDatum(bottom_center);
  cv.setTextColor(C_DIM);
  cv.drawString("KEY2: dalej  KEY1: zmien", W / 2, H - 2);
}

// =====================================================================
//  setup / loop
// =====================================================================
void setup() {
  auto cfg = M5.config();
  cfg.internal_spk = true;
  cfg.internal_mic = false;
  M5.begin(cfg);
  Serial.begin(115200);

  loadSettings();
  M5.Display.setRotation(S.flip ? 2 : 0);
  applyBrightness();
  W = M5.Display.width(); H = M5.Display.height();
  cv.setColorDepth(16);
  cv.createSprite(W, H);

  {
    auto sc = M5.Speaker.config();
    sc.magnification = SPK_MAGNIFICATION;
    M5.Speaker.end();
    M5.Speaker.config(sc);
    M5.Speaker.begin();
  }
  M5.Speaker.setVolume(VOLUMES[S.volIdx]);
  M5.BtnA.setHoldThresh(600);
  M5.BtnB.setHoldThresh(600);

  modeSelect = S.mode == MODE_UNSET;
  Serial.printf("[BOARD] %d  IMU=%d  %dx%d  mode=%d cal=%d\n", (int)M5.getBoard(), (int)M5.Imu.getType(), W, H,
                (int)S.mode, (int)S.cal);
  timerReset();
  lastActivity = millis();
}

// Autowylaczenie: brak przyciskow, timer nie chodzi i urzadzenie lezy nieruchomo przez 10 min
static void autoOff() {
  uint32_t now = millis();
  if (ts == T_RUN || menuOpen || calScreen || calBusy()) lastActivity = now;
  V3 d = sub(g, activityRef);
  if (norm(d) > 0.08f) { activityRef = g; lastActivity = now; }   // ruch = aktywnosc
  if (now - lastActivity > AUTO_OFF_MS) {
    Serial.println("[POWER] autowylaczenie");
    beep(900, 120); delay(180); beep(600, 250); delay(400);
    M5.Display.setBrightness(0);
    M5.Power.powerOff();
  }
}

void loop() {
  static uint32_t lastImu = 0, lastDraw = 0, lastLog = 0;
  M5.update();
  uint32_t now = millis();

  if (now - lastImu >= 10) { lastImu = now; imuUpdate(); computeCant(); }
  handleButtons();
  calUpdate();
  if (S.mode == MODE_TIMER) timerUpdate();
  autoOff();

  // obrot ekranu mogl sie zmienic w menu
  if (M5.Display.width() != W) {
    W = M5.Display.width(); H = M5.Display.height();
    cv.deleteSprite(); cv.createSprite(W, H);
  }

  if (now - lastDraw >= 33) {
    lastDraw = now;
    if (modeSelect)             drawModeSelect();
    else if (menuOpen)          drawMenu();
    else if (calScreen)         drawCal();
    else if (S.mode == MODE_LEVEL) drawLevel();
    else                        drawMain();
    cv.pushSprite(0, 0);
  }
  if (now - lastLog >= 500) {
    lastLog = now;
    Serial.printf("g=(%.2f %.2f %.2f) cant=%.2f%s\n", g.x, g.y, g.z, cant, cantValid ? "" : " (n/a)");
  }
}
