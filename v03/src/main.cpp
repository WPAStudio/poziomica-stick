// =====================================================================
//  ANTI-CANT + MOWIACY TIMER  -  M5Stack StickS3 (K150)
//
//  KEY1 (przod, BtnA):  krotko  -> start / w trakcie: stop + reset
//                       trzymaj  -> glosnosc: kolejny poziom (0..5, po 5 -> cisza)
//  KEY2 (bok,   BtnB):  krotko  -> zmiana czasu 120/90/60/30 s (mowi wybrany czas)
//                       trzymaj 3 s -> ZERO poziomicy
//  KEY1 + KEY2 razem 1.5 s -> menu ustawien
//      w menu: KEY2 = nastepna pozycja, KEY1 = zmien / wykonaj
//
//  Poziomica: zielony = poziom, czerwony = odchylenie w lewo, niebieski = w prawo
//  Glos: co 30 s aktualny czas, od 10 s co sekunde do zera.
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
static const uint32_t AUTO_OFF_MS  = 10UL * 60UL * 1000UL;          // autowylaczenie po 10 min bezczynnosci
static const uint8_t  N_PRESETS = sizeof(PRESETS_S) / sizeof(PRESETS_S[0]);
static const uint8_t  N_TOL     = sizeof(TOLERANCES) / sizeof(TOLERANCES[0]);
static const uint8_t  N_VOL     = sizeof(VOLUMES) / sizeof(VOLUMES[0]);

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
struct Settings {
  uint8_t axis    = 0;     // os lufy (uklad IMU): 0=Z (ekran do strzelca), 1=Y, 2=X
  bool    invert  = false;
  uint8_t tolIdx  = 3;     // 2.0 stopnia
  uint8_t volIdx  = 5;
  bool    flip    = false;
  uint8_t preset  = 0;     // 120 s
  bool    cal     = false;
  uint8_t calAxis = 0;
  float   ref[3]  = {0, 0, 0};
} S;

static Preferences prefs;
static void saveSettings() { prefs.begin("stick", false); prefs.putBytes("st1", &S, sizeof(S)); prefs.end(); }
static void loadSettings() {
  prefs.begin("stick", true);
  if (prefs.getBytesLength("st1") == sizeof(Settings)) {
    Settings t; prefs.getBytes("st1", &t, sizeof(t));
    if (t.axis < 3 && t.tolIdx < N_TOL && t.volIdx < N_VOL && t.preset < N_PRESETS) S = t;
  }
  prefs.end();
}

// ------------------------- WEKTORY -----------------------------------
struct V3 { float x, y, z; };
static inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3    sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline V3    mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
static inline V3    cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static inline float norm(V3 a) { return sqrtf(dot(a, a)); }
static inline float comp(V3 a, int i) { return i == 0 ? a.x : (i == 1 ? a.y : a.z); }
static inline int   axisComp(uint8_t ax) { return ax == 0 ? 2 : (ax == 1 ? 1 : 0); }
static V3 unitAxis(int c, float s) { V3 r = {0, 0, 0}; if (c == 0) r.x = s; else if (c == 1) r.y = s; else r.z = s; return r; }

// ------------------------- STAN --------------------------------------
static M5Canvas cv(&M5.Display);
static int W = 135, H = 240;

static V3    g = {0, 0, 1};
static bool  gInit = false;
static float cant = 0;
static bool  cantValid = false;
static uint32_t zeroFlashUntil = 0;
static uint32_t volOverlayUntil = 0;
static uint32_t lastActivity = 0;
static V3       activityRef = {0, 0, 0};

enum TState { T_IDLE, T_RUN, T_DONE };
static TState   ts = T_IDLE;
static uint32_t tEnd = 0, tDoneAt = 0;
static int32_t  tRemain = 0;
static int      lastSec = -1;

static bool    menuOpen = false;
static uint8_t menuSel = 0;
static const uint8_t MENU_N = 7;

static bool     comboLatch = false;   // ignoruj klikniecia po kombinacji / dlugim trzymaniu
static uint32_t comboT0 = 0;
static bool     zeroFired = false;

// =====================================================================
//  Dzwiek
// =====================================================================
static void say(int seconds) {
  for (auto &c : VOICE_CLIPS) {
    if (c.seconds == seconds) { M5.Speaker.playWav(c.data, c.len, 1, 0, true); return; }
  }
}
static void beep(float f, uint32_t ms) { M5.Speaker.tone(f, ms, 1, true); }

// =====================================================================
//  Poziomica
// =====================================================================
static void imuUpdate() {
  if (!M5.Imu.update()) return;
  float ax, ay, az;
  M5.Imu.getAccel(&ax, &ay, &az);
  V3 a = {ax, ay, az};
  if (norm(a) < 0.2f) return;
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

static void doZero() {
  V3 b = unitAxis(axisComp(S.axis), 1);
  V3 p = sub(g, mul(b, dot(g, b)));
  float pn = norm(p);
  if (pn < 0.5f * norm(g)) { beep(500, 400); return; }
  p = mul(p, 1.0f / pn);
  S.ref[0] = p.x; S.ref[1] = p.y; S.ref[2] = p.z;
  S.cal = true; S.calAxis = S.axis;
  saveSettings();
  zeroFlashUntil = millis() + 400;
  beep(2500, 80); delay(120); beep(2500, 80);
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
    case 0: S.axis = (S.axis + 1) % 3; break;
    case 1: S.invert = !S.invert; break;
    case 2: S.tolIdx = (S.tolIdx + 1) % N_TOL; break;
    case 3: S.volIdx = (S.volIdx + 1) % N_VOL; M5.Speaker.setVolume(VOLUMES[S.volIdx]); say(10); break;  // podglad
    case 4: S.flip = !S.flip; M5.Display.setRotation(S.flip ? 2 : 0); break;
    case 5: S.cal = false; beep(1200, 120); break;
    case 6: menuOpen = false; break;
  }
  saveSettings();
}

static void handleButtons() {
  auto &A = M5.BtnA;
  auto &B = M5.BtnB;
  uint32_t now = millis();
  if (A.isPressed() || B.isPressed()) lastActivity = now;

  // kombinacja obu przyciskow -> menu
  if (A.isPressed() && B.isPressed()) {
    if (!comboLatch) { comboLatch = true; comboT0 = now; zeroFired = true; }
    else if (comboT0 && now - comboT0 > 1500) {
      comboT0 = 0;
      menuOpen = !menuOpen; menuSel = 0;
      beep(1800, 60);
    }
    return;
  }
  if (comboLatch) {                         // czekamy na puszczenie obu
    if (!A.isPressed() && !B.isPressed()) { comboLatch = false; zeroFired = false; }
    return;
  }

  if (menuOpen) {
    if (B.wasClicked()) { menuSel = (menuSel + 1) % MENU_N; beep(2200, 25); }
    if (A.wasClicked()) menuAction();
    return;
  }

  // KEY2 trzymany 3 s -> ZERO
  if (B.isPressed() && !zeroFired && B.pressedFor(3000)) { zeroFired = true; doZero(); }
  if (B.wasReleased()) zeroFired = false;   // klik nie odpali sie po dlugim trzymaniu (M5Unified)

  // KEY1 przytrzymany -> nastepny poziom glosnosci (dziala tez w trakcie odliczania)
  if (A.wasHold()) {
    S.volIdx = (S.volIdx + 1) % N_VOL;
    M5.Speaker.setVolume(VOLUMES[S.volIdx]);
    saveSettings();
    volOverlayUntil = now + 1500;
    if (S.volIdx) beep(2000, 80);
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

static void drawMain() {
  uint32_t now = millis();
  cv.fillScreen(C_BG);
  bool landscape = W > H;
  int timerSize = landscape ? 100 : 82;
  // obszary: poziomica (lx,ly,lw,lh), timer (tx,ty,tw,th)
  int lx = 0, ly = 0, lw = landscape ? W - timerSize : W, lh = landscape ? H : H - timerSize;
  int tx = landscape ? lw : 0, ty = landscape ? 0 : lh, tw = landscape ? timerSize : W, th = landscape ? H : timerSize;

  // --- poziomica: tylko kolor
  float tol = TOLERANCES[S.tolIdx];
  uint16_t col;
  if (!cantValid)              col = C_PANEL;
  else if (fabsf(cant) <= tol) col = C_OK;
  else if (cant < 0)           col = C_RED;
  else                         col = C_BLUE;
  if (now < zeroFlashUntil) col = C_TXT;
  cv.fillRoundRect(lx + 2, ly + 2, lw - 4, lh - 4, 10, col);

  // pasek postepu przytrzymania KEY2 (ZERO)
  if (M5.BtnB.isPressed() && !zeroFired && !comboLatch && M5.BtnB.pressedFor(600)) {
    float f = constrain((now - M5.BtnB.lastChange()) / 3000.0f, 0.f, 1.f);
    cv.fillRect(lx + 10, ly + lh - 14, lw - 20, 6, C_BG);
    cv.fillRect(lx + 10, ly + lh - 14, (int)((lw - 20) * f), 6, C_TXT);
  }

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

static void drawMenu() {
  cv.fillScreen(C_BG);
  cv.setFont(&fonts::Font2);
  cv.setTextDatum(middle_left);
  cv.setTextColor(C_ACC);
  cv.drawString("USTAWIENIA", 6, 10);
  char tol[8]; snprintf(tol, sizeof(tol), "%.2g", TOLERANCES[S.tolIdx]);
  char vol[4]; snprintf(vol, sizeof(vol), "%d", S.volIdx);
  const char *axN[] = {"Z", "Y", "X"};
  const char *lab[MENU_N] = {"Os lufy", "Kierunek", "Tolerancja", "Glosnosc", "Ekran", "Usun ZERO", "Wyjdz"};
  const char *val[MENU_N] = {axN[S.axis], S.invert ? "odwr" : "norm", tol, vol, S.flip ? "180" : "0",
                             S.cal ? "" : "brak", ""};
  int rowH = (H - 46) / MENU_N;
  for (int i = 0; i < MENU_N; i++) {
    int y = 22 + i * rowH;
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
  M5.Display.setBrightness(180);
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

  Serial.printf("[BOARD] %d  IMU=%d  %dx%d\n", (int)M5.getBoard(), (int)M5.Imu.getType(), W, H);
  timerReset();
  lastActivity = millis();
}

// Autowylaczenie: brak przyciskow, timer nie chodzi i urzadzenie lezy nieruchomo przez 10 min
static void autoOff() {
  uint32_t now = millis();
  if (ts == T_RUN || menuOpen) lastActivity = now;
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
  timerUpdate();
  autoOff();

  // obrot ekranu mogl sie zmienic w menu
  if (M5.Display.width() != W) {
    W = M5.Display.width(); H = M5.Display.height();
    cv.deleteSprite(); cv.createSprite(W, H);
  }

  if (now - lastDraw >= 33) {
    lastDraw = now;
    if (menuOpen) drawMenu(); else drawMain();
    cv.pushSprite(0, 0);
  }
  if (now - lastLog >= 500) {
    lastLog = now;
    Serial.printf("g=(%.2f %.2f %.2f) cant=%.2f%s\n", g.x, g.y, g.z, cant, cantValid ? "" : " (n/a)");
  }
}
