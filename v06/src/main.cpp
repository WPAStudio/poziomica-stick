// =====================================================================
//  ANTI-CANT + MOWIACY TIMER  -  M5Stack StickS3 (K150)
//
//  Piec trybow ekranu (wybor przy pierwszym uruchomieniu, potem w menu "Tryb"):
//    1 POZIOMICA            - caly ekran w jednym kolorze
//    2 POZIOMICA + KLOCKI   - kolor + pasek 5 (lub 3) pol u gory (domyslny)
//    3 TIMER                - same duze cyfry
//    4 POZIOMICA + TIMER    - kolor i timer
//    5 KLOCKI + TIMER       - pasek pol, kolor i timer
//
//  Wspolne:
//    KEY2 trzymaj 3 s        -> ZERO (po puszczeniu: 1 s uspokojenie + 1 s usredniania)
//    KEY1 + KEY2 razem 1.5 s -> menu ustawien (KEY2 = dalej, KEY1 = zmien / wykonaj)
//    KEY1 trzymaj            -> glosnosc: kolejny poziom (0..5, po 5 -> cisza)
//  Tryby z timerem (3, 4, 5):
//    KEY1 krotko -> start / w trakcie: stop + reset
//    KEY2 krotko -> zmiana czasu 120/90/60/30 s (mowi wybrany czas)
//  Tryby bez timera (1, 2):
//    KEY1 krotko -> jasnosc ekranu (kolejny poziom)
//
//  Poziomica: zielony = poziom, czerwony = odchylenie w lewo, niebieski = w prawo
//  Glos (tylko tryby z timerem): co 30 s aktualny czas, od 10 s co sekunde do zera.
//
//  BLE (eTarget): przechyl lewo/prawo, pochylenie przod/tyl i strzaly. Protokol: BLE.md
// =====================================================================

#include <M5Unified.h>
#include <Preferences.h>
#include "voice.h"
#include "attitude.h"
#include "shot.h"
#include "wave.h"
#include "timerlog.h"
#include "shotlog.h"
#include "aim.h"
#include "imu_fifo.h"
#include "ble_link.h"
#include "screens.h"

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

// Prog wykrycia strzalu [g]. Indeks jest zapisywany w ustawieniach i uzywany w protokole BLE, dlatego
// nowe wartosci dopisujemy na koncu; menu przechodzi po nich rosnaco (nextShotIdx).
static const float    SHOT_G[]     = {3.0f, 5.0f, 8.0f, 12.0f, 2.0f, 4.0f, 6.0f, 10.0f};
static const uint8_t  N_SHOT       = sizeof(SHOT_G) / sizeof(SHOT_G[0]);
static const uint16_t DEAD_MIN_MS = 80, DEAD_MAX_MS = 5000;         // martwy czas po strzale
static const uint8_t  RATE_MAX_HZ  = 50;
static const uint8_t  SHOT_BUF     = ShotLog::SIZE;                            // tyle ostatnich strzalow mozna pobrac ponownie

// ------------------------- USTAWIENIA --------------------------------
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
  bool    bars5   = true;  // pasek klockow (tryby 2 i 5): 5 pol (false = 3 pola)
  float   ref[3]  = {0, 0, 0};
} S;

// uklad ustawien z v03 (klucz "st1") - tylko do jednorazowej migracji
struct SettingsV1 {
  uint8_t axis; bool invert; uint8_t tolIdx, volIdx; bool flip; uint8_t preset; bool cal; uint8_t calAxis; float ref[3];
};

static Preferences prefs;
static void saveSettings() {
  Settings o = S;
  o.mode = compatMode(S.mode);                        // czytelne tez dla v04/v05 (powrot nie kasuje ZERO)
  prefs.begin("stick", false);
  prefs.putBytes("st2", &o, sizeof(o));
  prefs.putUChar("scr6", S.mode);
  prefs.end();
}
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
    if (validSettings(t)) { S = t; S.mode = restoreMode(t.mode, prefs.getUChar("scr6", MODE_UNSET)); ok = true; }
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

// Ustawienia BLE i strzalu maja osobny klucz, zeby aktualizacja z v04 (i powrot do niej) zachowala ZERO.
struct LinkSettings {
  uint8_t  ble      = 1;
  uint8_t  shotIdx  = 1;       // 5 g
  uint16_t deadMs   = 150;
  float    pitchOff = 0;       // [st] "zero" pochylenia, ustawiane z eTarget
} L;

static void saveLink() { prefs.begin("stick", false); prefs.putBytes("ln1", &L, sizeof(L)); prefs.end(); }
static void loadLink() {
  prefs.begin("stick", true);
  if (prefs.getBytesLength("ln1") == sizeof(L)) {
    LinkSettings t; prefs.getBytes("ln1", &t, sizeof(t));
    if (t.ble <= 1 && t.shotIdx < N_SHOT && t.deadMs >= DEAD_MIN_MS && t.deadMs <= DEAD_MAX_MS &&
        isfinite(t.pitchOff) && fabsf(t.pitchOff) <= 90) L = t;
  }
  prefs.end();
}

// Trwaly identyfikator: instalacja (losowa, do skasowania pamieci) + numer uruchomienia
static uint32_t installId = 0, bootNo = 0;
static void loadBootId() {
  if (!prefs.begin("stick", false)) return;           // 0 = nieznany
  uint32_t id = prefs.getUInt("inst", 0), no = prefs.getUInt("boot", 0) + 1;
  if (!id) { do id = esp_random(); while (!id); if (!prefs.putUInt("inst", id)) id = 0; }
  if (no && prefs.putUInt("boot", no)) { installId = id; bootNo = no; }
  prefs.end();
}

// ------------------------- STAN --------------------------------------
static M5Canvas cv(&M5.Display);
static int W = 135, H = 240;

static V3    g = {0, 0, 1};
static bool  gInit = false;
static float cant = 0;
static bool  cantValid = false;
static float pitch = 0;               // [st] + = lufa w gore (bez pitchOff)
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

enum MenuItem : uint8_t { M_MODE, M_CAL, M_BRIGHT, M_BARS, M_AXIS, M_INV, M_TOL, M_VOL, M_FLIP, M_DELZERO, M_BLE, M_SHOT, M_EXIT, MENU_N };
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
static ImuFifo      imu;
static bool         imuFast = false;       // FIFO dziala (bez niego poziomica dziala, ale nie ma strzalow)
static ShotDetector detector;
static WaveRecorder wave;
static AimHistory   aim;
static int16_t centi(float v) { return (int16_t)lroundf(constrain(v * 100.0f, -32766.0f, 32766.0f)); }

static bool zeroActive() { return S.cal && S.calAxis == S.axis; }
static Attitude attitudeOf(V3 v) { return computeAttitude(v, S.axis, S.invert, zeroActive() ? S.ref : nullptr); }

// nowe wskazanie co 10 ms
static void levelSample(V3 a) {
  if (norm(a) < 0.2f) return;
  if (calSt == CAL_SAMPLE) {                 // surowe probki do kalibracji (bez filtra)
    if (calN == 0) { calMin = a; calMax = a; }
    calSum = add(calSum, a); calMin = vmin(calMin, a); calMax = vmax(calMax, a); calN++;
  }
  if (!gInit) { g = a; gInit = true; return; }
  const float k = 0.10f;
  g = {g.x + k * (a.x - g.x), g.y + k * (a.y - g.y), g.z + k * (a.z - g.z)};
}

static void onShot(const ShotEvent &e);

static void imuUpdate() {
  if (!imuFast) {
    float ax, ay, az;
    if (!M5.Imu.update()) return;
    M5.Imu.getAccel(&ax, &ay, &az);
    levelSample({ax, ay, az});
    return;
  }
  static V3 sum = {0, 0, 0};
  static int n = 0;
  static uint32_t drops = 0;
  if (imu.drops != drops) { drops = imu.drops; wave.gap(); aim.gap(); }
  imu.read([](V3 a, uint32_t t) {
    ShotEvent e;
    wave.push(a);
    if (detector.push(a, t, axisComp(S.axis), e)) onShot(e);
    sum = add(sum, a);
    if (++n == ShotDetector::BLOCK) {
      levelSample(mul(sum, 1.0f / n)); sum = {0, 0, 0}; n = 0;
      static bool odd = false;
      if ((odd = !odd)) {                      // co 20 ms: te same wygladzone katy co w pakiecie Stan
        Attitude p = attitudeOf(g);
        aim.push(p.valid ? AimSample{centi(p.cant), centi(p.pitch - L.pitchOff)} : AimSample{AIM_INVALID, AIM_INVALID}, t);
      }
    }
  });
}

static void computeCant() {
  Attitude a = attitudeOf(g);
  cantValid = a.valid;
  if (a.valid) { cant = a.cant; pitch = a.pitch; }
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

static TimerLog timerLog;

static void timerReset(uint8_t why = TE_STOPPED) { timerLog.reset(millis(), why); ts = T_IDLE; tRemain = presetMs(); lastSec = -1; }

static void timerStart() {
  uint32_t now = millis();
  timerLog.start(now, PRESETS_S[S.preset]);
  tRemain = presetMs();
  tEnd = now + tRemain;
  ts = T_RUN;
  lastSec = PRESETS_S[S.preset];
  say(lastSec);                 // od razu mowi czas startowy
}

static void timerUpdate() {
  if (ts != T_RUN) return;
  int32_t r = (int32_t)(tEnd - millis());
  if (r <= 0) {
    timerLog.finish();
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
//  BLE: eTarget
// =====================================================================
static ShotLog  shots;                     // strzaly w serii (numeracja od 1)
static uint16_t session = 0;
static uint16_t seriesNo = 0;              // od 1 w tym uruchomieniu
static uint16_t histNo = 0;                // History w trakcie wysylania (0 = zadna)
static int      histPos = 0;               // -1 = naglowek, potem numer probki
#ifndef STATE_HZ
#define STATE_HZ 10
#endif
static uint8_t  stateHz = STATE_HZ;
static bool     bleUp = false;             // stan z ostatniego linkUpdate()
static bool     zeroRemote = false;        // ZERO zlecone z telefonu - czeka na odpowiedz
static uint32_t shotFlashUntil = 0;
static uint16_t waveNo = 0;                // przebieg w trakcie wysylania (0 = zaden)
static int      wavePos = 0;               // -1 = naglowek, potem numer probki

static InfoPkt infoPkt() {
  return {PROTO_VERSION, FW_VERSION, L.shotIdx, stateHz, (uint16_t)(SHOT_G[L.shotIdx] * 100), L.deadMs, SHOT_BUF, (uint8_t)wave.slotCount()};
}

// nastepny wyzszy prog, po najwyzszym wraca do najnizszego
static uint8_t nextShotIdx(uint8_t cur) {
  int up = -1, low = 0;
  for (int i = 0; i < N_SHOT; i++) {
    if (SHOT_G[i] < SHOT_G[low]) low = i;
    if (SHOT_G[i] > SHOT_G[cur] && (up < 0 || SHOT_G[i] < SHOT_G[up])) up = i;
  }
  return up < 0 ? low : up;
}

static void applyLink() {
  detector.threshold = SHOT_G[L.shotIdx];
  detector.deadMs = L.deadMs;
  bleSetInfo(infoPkt());
}

static void newSeries() {
  uint16_t old = session;
  do session = (uint16_t)esp_random(); while (session == old || session == 0);
  seriesNo++;
  shots.clear();
  histNo = 0;
  waveNo = 0;
  wave.reset();
}

static void onShot(const ShotEvent &e) {
  Attitude a = attitudeOf(e.pre);
  Serial.printf("[STRZAL] t=%u peak=%.1f%s g  %u ms  wzdluz lufy %u%%  cant=%.2f pitch=%.2f%s\n", (unsigned)e.tMs, e.peak,
                e.clipped ? "+" : "", e.durMs, e.axialPct, a.cant, a.pitch - L.pitchOff, e.preOk ? "" : " (niepewne)");
  if (menuOpen || modeSelect || calScreen || calBusy()) return;    // obsluga urzadzenia, nie strzelanie
  uint16_t no = shots.count() + 1;
  ShotPkt p = {};
  p.ver = PROTO_VERSION;
  p.flags = (a.valid ? HF_ANGLES : 0) | (e.clipped ? HF_CLIPPED : 0) | (e.preOk ? 0 : HF_UNCERTAIN) |
            (zeroActive() ? HF_ZEROED : 0) | (L.pitchOff != 0 ? HF_PITCH_ZEROED : 0);
  p.session = session; p.tMs = e.tMs; p.no = no;
  p.cant = centi(a.cant); p.pitch = centi(a.pitch - L.pitchOff);
  p.peak = (uint16_t)lroundf(e.peak * 100); p.durMs = e.durMs; p.axialPct = e.axialPct;

  float tol = TOLERANCES[S.tolIdx];
  RunMatch r = timerLog.match(e.tMs);
  ShotExtPkt x = {};
  x.ver = EXT_VERSION;
  x.flags = a.valid && e.preOk ? XF_VERDICT | (fabsf(a.cant) <= tol ? XF_WITHIN : 0) : 0;
  x.session = session; x.no = no;
  x.tolerance = (uint16_t)centi(tol);
  x.runId = r.id; x.elapsedMs = r.elapsed; x.runState = r.state; x.runTotalS = (uint8_t)r.totalS;
  x.seriesNo = seriesNo; x.bootLow = (uint16_t)bootNo;
  shots.add(p, x);
  wave.shot(no);
  aim.shot(no, e.tMs);
  lastActivity = millis();
  shotFlashUntil = millis() + 500;
}

static uint8_t runCommand(const BleCommand &c) {
  const uint8_t *d = c.data;
  uint16_t u16 = c.len >= 3 ? (uint16_t)(d[1] | (d[2] << 8)) : 0;
  switch (d[0]) {
    case CMD_ZERO_CANT:
      if (modeSelect || menuOpen || calScreen || calBusy() || (hasTimer(S.mode) && ts == T_RUN)) return RS_BUSY;
      calStart(); zeroRemote = true;
      return RS_STARTED;
    case CMD_ZERO_PITCH:
      if (c.len != 2 || d[1] > 1) return RS_BAD;
      if (d[1] && !cantValid) return RS_FAILED;
      L.pitchOff = d[1] ? pitch : 0;
      break;
    case CMD_SENS:
      if (c.len != 2 || d[1] >= N_SHOT) return RS_BAD;
      L.shotIdx = d[1];
      break;
    case CMD_DEAD_TIME:
      if (c.len != 3 || u16 < DEAD_MIN_MS || u16 > DEAD_MAX_MS) return RS_BAD;
      L.deadMs = u16;
      break;
    case CMD_RESEND:
      if (c.len != 3 || u16 == 0) return RS_BAD;
      shots.resend(u16);
      return RS_OK;
    case CMD_NEW_SERIES: newSeries(); return RS_OK;
    case CMD_RATE:
      if (c.len != 2 || d[1] == 0 || d[1] > RATE_MAX_HZ) return RS_BAD;
      stateHz = d[1]; applyLink();
      return RS_OK;
    case CMD_HISTORY:
      if (c.len != 3 || u16 == 0) return RS_BAD;
      if (histNo) return RS_BUSY;
      if (!bleExtWanted(BX_HISTORY) || !aim.has(u16, shots.count())) return RS_FAILED;
      histNo = u16; histPos = -1;
      return RS_STARTED;
    case CMD_SAFE_SERIES:
      if (c.len != 5) return RS_BAD;
      if (u16 != session || (d[3] | (d[4] << 8)) != shots.count()) return RS_FAILED;
      newSeries();
      return RS_OK;
    case CMD_GET_WAVE:
      if (c.len != 3 || u16 == 0) return RS_BAD;
      if (waveNo || wave.status(u16) == WaveRecorder::PENDING) return RS_BUSY;
      if (!bleWaveWanted() || wave.status(u16) != WaveRecorder::READY) return RS_FAILED;
      waveNo = u16; wavePos = -1;
      return RS_STARTED;
    default: return RS_BAD;
  }
  saveLink(); applyLink();
  return RS_OK;
}

// Wysyla kolejne kawalki przebiegu; gdy bufory BLE sa pelne, dokancza w nastepnym obiegu.
static void waveUpdate() {
  if (!waveNo) return;
  if (!bleWaveWanted()) { waveNo = 0; return; }       // rozlaczony
  if (wave.status(waveNo) != WaveRecorder::READY) {   // nadpisany nowszym strzalem
    if (bleReply(CMD_GET_WAVE, RS_FAILED)) waveNo = 0;
    return;
  }
  static uint8_t buf[244];
  int perPkt = (min(blePayload(), (int)sizeof(buf)) - (int)sizeof(WaveChunkHdr)) / (int)sizeof(WaveSample);
  for (int i = 0; i < 4; i++) {
    if (wavePos < 0) {
      WaveHeader h = {{waveNo, WAVE_HEADER}, session, ShotDetector::RATE_HZ, WaveRecorder::LEN, WaveRecorder::PRE,
                      WaveRecorder::LSB_PER_G};
      if (!bleSendWave((const uint8_t *)&h, sizeof(h))) return;
      wavePos = 0;
    } else if (wavePos < WaveRecorder::LEN) {
      int n = min(perPkt, WaveRecorder::LEN - wavePos);
      WaveChunkHdr h = {waveNo, (uint16_t)wavePos};
      memcpy(buf, &h, sizeof(h));
      memcpy(buf + sizeof(h), wave.data(waveNo) + wavePos, n * sizeof(WaveSample));
      if (!bleSendWave(buf, sizeof(h) + n * sizeof(WaveSample))) return;
      wavePos += n;
    } else {
      if (bleReply(CMD_GET_WAVE, RS_OK)) waveNo = 0;
      return;
    }
  }
}

static uint8_t timerState() { return !hasTimer(S.mode) ? TS_OFF : ts == T_RUN ? TS_RUNNING : ts == T_DONE ? TS_DONE : TS_READY; }

// Czas timera: od razu po kazdej zmianie (start, stop, wybor czasu, koniec, tryb) i co 500 ms dla synchronizacji.
static void timerLinkUpdate(uint32_t now) {
  static uint8_t lastSt = 0xFF;
  static uint16_t lastTotal = 0;
  static uint32_t lastEnd = 0, lastSend = 0;
  if (!bleTimerWanted()) { lastSt = 0xFF; return; }   // nowy odbiorca dostanie stan od razu
  uint8_t st = timerState();
  uint16_t total = PRESETS_S[S.preset];
  if (st == lastSt && total == lastTotal && tEnd == lastEnd && now - lastSend < 500) return;
  TimerPkt p = {PROTO_VERSION, st, now, 0, total};
  if (st == TS_READY)   p.remainMs = presetMs();
  if (st == TS_RUNNING) p.remainMs = (uint32_t)max((int32_t)0, (int32_t)(tEnd - now));
  if (!bleSendTimer(p)) return;                       // bufor pelny: ponowimy w nastepnym obiegu
  lastSt = st; lastTotal = total; lastEnd = tEnd; lastSend = now;
}

// Jeden pakiet History na obieg (5 ms), zeby nie wypierac Stanu i strzalow.
static void historyUpdate() {
  if (!histNo) return;
  if (!bleExtWanted(BX_HISTORY)) { histNo = 0; return; }
  if (!aim.has(histNo, shots.count())) {              // nadpisana nowszym strzalem
    if (bleReply(CMD_HISTORY, RS_FAILED)) histNo = 0;
    return;
  }
  const AimHistory::Info &i = aim.get(histNo);
  if (histPos < 0) {
    HistoryHeader h = {histNo, 0xFFFF, session, i.count, i.first, i.last, AimHistory::RATE_HZ, 0};
    if (bleExtNotify(BX_HISTORY, &h, sizeof(h))) histPos = 0;
  } else if (histPos < i.count) {
    int n = min(4, i.count - histPos);
    HistoryChunk h = {histNo, (uint16_t)histPos, {}};
    memcpy(h.v, aim.data(histNo) + histPos, n * sizeof(AimSample));
    if (bleExtNotify(BX_HISTORY, &h, 4 + n * sizeof(AimSample))) histPos += n;
  } else if (bleReply(CMD_HISTORY, RS_OK)) histNo = 0;
}

// Wysyla pakiet, gdy sie zmienil, pojawil sie odbiorca albo minal okres (0 = bez powtarzania).
template <typename T> struct ExtSender {
  T last = {}; bool sent = false; bool have = false; uint32_t at = 0;
  void update(BleExt x, const T &p, uint32_t now, uint32_t repeatMs) {
    bool changed = !have || memcmp(&p, &last, sizeof(p)) != 0;
    if (changed) { last = p; have = true; sent = false; bleExtSet(x, &p, sizeof(p)); }
    if (!bleExtWanted(x)) { sent = false; return; }
    if (sent && !(repeatMs && now - at >= repeatMs)) return;
    if (bleExtNotify(x, &p, sizeof(p))) { sent = true; at = now; }
  }
};

static void extUpdate(uint32_t now) {
  static ExtSender<ExtInfoPkt> info;
  static ExtSender<TimerExtPkt> timer;
  uint8_t caps = EC_SHOTEXT | EC_TIMEREXT | (aim.slotCount() && imuFast ? EC_HISTORY : 0);
  info.update(BX_INFO, {EXT_VERSION, caps, session, installId, bootNo, (uint16_t)centi(TOLERANCES[S.tolIdx]), seriesNo,
                        AimHistory::LEN * 1000 / AimHistory::RATE_HZ, AimHistory::RATE_HZ, (uint8_t)aim.slotCount()}, now, 0);
  timerLog.prune(now);
  const TimerRun &r = timerLog.last();
  timer.update(BX_TIMER, {EXT_VERSION, timerState(), r.reason, 0, r.id, r.start, r.id ? r.end() : 0, r.totalS,
                          (uint16_t)bootNo, seriesNo}, now, 1000);
}

static uint32_t statSlots = 0, statLost = 0;          // diagnostyka na porcie USB

static void linkUpdate() {
  static uint32_t lastState = 0, lastBat = 0;
  static int bat = -1;
  uint32_t now = millis();
  bleUp = bleConnected();
  if (bleUp) lastActivity = now;                      // polaczony z eTarget = nie wylaczaj sie
  bool shotSub = bleShotWanted();
  if (!shotSub) shots.skipAll();                 // po polaczeniu leca nowe strzaly, zalegle przez CMD_RESEND

  BleCommand c;
  while (bleNextCommand(c)) bleReply(c.data[0], runCommand(c));

  if (zeroRemote && !calBusy()) {
    zeroRemote = false;
    bleReply(CMD_ZERO_CANT, calSt == CAL_OK ? RS_OK : RS_FAILED);
  }

  if (shotSub) {                                      // po jednym pakiecie na obieg; nieudane ponawiamy
    shots.pump(bleExtWanted(BX_SHOT), bleSendShot, [](const ShotExtPkt &x) {
      bleExtSet(BX_SHOT, &x, sizeof(x));
      return bleExtNotify(BX_SHOT, &x, sizeof(x));
    });
  }
  extUpdate(now);

  timerLinkUpdate(now);
  historyUpdate();
  waveUpdate();

  uint32_t period = 1000u / stateHz, late = now - lastState;
  if (late < period) return;
  lastState = late < 3 * period ? lastState + period : now;   // staly rytm; krotkie opoznienie wyrownuje nastepny pakiet
  statSlots++;
  if (!bleStateWanted()) return;
  if (bat < 0 || now - lastBat > 5000) { lastBat = now; bat = M5.Power.getBatteryLevel(); }
  StatePkt p = {};
  p.ver = PROTO_VERSION;
  p.flags = (cantValid ? SF_ANGLES : 0) | (zeroActive() ? SF_ZEROED : 0) | (calBusy() ? SF_CALIBRATING : 0) |
            (cantValid && fabsf(cant) <= TOLERANCES[S.tolIdx] ? SF_LEVEL : 0) | (imuFast ? SF_SHOT_READY : 0) |
            (L.pitchOff != 0 ? SF_PITCH_ZEROED : 0);
  p.session = session; p.tMs = now;
  p.cant = centi(cant); p.pitch = centi(pitch - L.pitchOff);
  p.shots = shots.count(); p.battery = bat < 0 ? 255 : (uint8_t)bat;
  if (!bleSendState(p)) statLost++;
}

// =====================================================================
//  Przyciski
// =====================================================================
static void menuAction() {
  switch (menuSel) {
    case M_MODE:    S.mode = nextMode(S.mode); timerReset(TE_MODE); break;
    case M_CAL:     menuOpen = false; calScreen = true; calSt = CAL_OFF; return;
    case M_BRIGHT:  S.brIdx = (S.brIdx + 1) % N_BR; applyBrightness(); break;
    case M_BARS:    S.bars5 = !S.bars5; break;
    case M_AXIS:    S.axis = (S.axis + 1) % 3; break;
    case M_INV:     S.invert = !S.invert; break;
    case M_TOL:     S.tolIdx = (S.tolIdx + 1) % N_TOL; break;
    case M_VOL:     S.volIdx = (S.volIdx + 1) % N_VOL; M5.Speaker.setVolume(VOLUMES[S.volIdx]); say(10); break;  // podglad
    case M_FLIP:    S.flip = !S.flip; M5.Display.setRotation(S.flip ? 2 : 0); break;
    case M_DELZERO: S.cal = false; beep(1200, 120); break;
    case M_BLE:
      L.ble = !L.ble;
      if (L.ble) { if (!bleEnable(infoPkt())) { L.ble = 0; beep(500, 300); } } else bleDisable();
      saveLink(); return;
    case M_SHOT:    L.shotIdx = nextShotIdx(L.shotIdx); saveLink(); applyLink(); return;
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
    if (B.wasClicked()) { modeSel = nextMode(modeSel); beep(2200, 25); }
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
    if (hasTimer(S.mode) && ts == T_RUN) beep(500, 300);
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

  if (!hasTimer(S.mode)) {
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

// ekran glowny w wybranym trybie + komunikaty
static void drawMain() {
  uint32_t now = millis();
  static int bat = -1;
  static uint32_t batAt = 0;
  if (bat < 0 || now - batAt > 5000) { batAt = now; bat = M5.Power.getBatteryLevel(); }
  ScreenView v;
  v.mode = S.mode;
  v.cantValid = cantValid; v.cant = cant; v.tol = TOLERANCES[S.tolIdx]; v.bars5 = S.bars5;
  v.zeroFlash = now < zeroFlashUntil;
  v.totalMs = presetMs();
  v.remainMs = ts == T_IDLE ? v.totalMs : tRemain;
  v.running = ts == T_RUN; v.done = ts == T_DONE;
  v.alarm = ts == T_DONE && now - tDoneAt < 5000 && (now / 250) % 2 == 0;
  v.link = bleUp; v.hit = now < shotFlashUntil; v.shots = shots.count();
  v.battery = bat;
  drawScreen(cv, v);

  Area a = messageArea(S.mode);
  drawZeroHold(10, a.y + a.h - (S.mode == MODE_CLOCK ? 6 : 14), W - 20);
  drawCalOverlay(a.x, a.y, a.w, a.h);
  drawStatus(cv, v);

  char buf[16];
  if (now < brOverlayUntil) {
    snprintf(buf, sizeof(buf), "%d%%", (S.brIdx + 1) * 100 / N_BR);
    drawBox(a.x, a.y, a.w, a.h, "JASNOSC", buf, C_TXT);
  } else if (now < volOverlayUntil) {
    if (S.volIdx) snprintf(buf, sizeof(buf), "%d / %d", S.volIdx, N_VOL - 1); else snprintf(buf, sizeof(buf), "cisza");
    drawBox(a.x, a.y, a.w, a.h, "GLOSNOSC", buf, C_TXT);
  }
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
  char sh[8];  snprintf(sh, sizeof(sh), "%.0fg", SHOT_G[L.shotIdx]);
  static const char *const MODE_SHORT[] = {"1 Poz", "2 P+K", "3 Tim", "4 P+T", "5 K+T"};
  const char *axN[] = {"Z", "Y", "X"};
  const char *lab[MENU_N] = {"Tryb", "Kalibracja", "Jasnosc", "Pasek", "Os lufy", "Kierunek",
                             "Tolerancja", "Glosnosc", "Ekran", "Usun ZERO", "Bluetooth", "Czulosc", "Wyjdz"};
  const char *val[MENU_N] = {MODE_SHORT[modeNumber(S.mode) - 1], ">", br, S.bars5 ? "5" : "3",
                             axN[S.axis], S.invert ? "odwr" : "norm", tol, vol, S.flip ? "180" : "0",
                             zeroState(), L.ble ? "zal" : "wyl", imuFast ? sh : "brak", ""};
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
  loadLink();
  loadBootId();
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
  imuFast = imu.begin();
  {                                                   // 64 przebiegi = 120 kB w PSRAM; bez PSRAM tylko 8
    int slots = SHOT_BUF;
    size_t one = WaveRecorder::LEN * sizeof(WaveSample);
    auto *m = (WaveSample *)heap_caps_malloc(slots * one, MALLOC_CAP_SPIRAM);
    if (!m) { slots = 8; m = (WaveSample *)malloc(slots * one); }
    wave.begin(m, m ? slots : 0);
    slots = AimHistory::MAX_SLOTS;
    auto *h = (AimSample *)heap_caps_malloc(slots * AimHistory::LEN * sizeof(AimSample), MALLOC_CAP_SPIRAM);
    if (!h) { slots = 8; h = (AimSample *)malloc(slots * AimHistory::LEN * sizeof(AimSample)); }
    aim.begin(h, h ? slots : 0);
  }
  newSeries();
  applyLink();
  bool bleOk = L.ble && bleEnable(infoPkt());
  Serial.printf("[BLE] %s  [IMU] FIFO %s  prog=%.0f g  przebiegi=%d historia=%d start=%u\n", L.ble ? (bleOk ? bleName() : "BLAD") : "wyl", imuFast ? "ok" : "BLAD",
                SHOT_G[L.shotIdx], wave.slotCount(), aim.slotCount(), (unsigned)bootNo);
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

// Czujnik, timer i lacze. Wolane takze w polowie rysowania, bo caly ekran zajmuje ok. 20 ms.
static void service() {
  static uint32_t lastImu = 0, lastLink = 0;
  uint32_t now = millis();
  if (now - lastImu >= 10) { lastImu = now; imuUpdate(); computeCant(); }
  if (hasTimer(S.mode)) timerUpdate();
  if (now - lastLink >= 5) { lastLink = now; linkUpdate(); }
}

void loop() {
  static uint32_t lastDraw = 0, lastLog = 0;
  static uint32_t prevLoop = 0, maxLoop = 0, lastStat = 0;
  M5.update();
  uint32_t now = millis();
  if (prevLoop) maxLoop = max(maxLoop, now - prevLoop);
  prevLoop = now;
  if (now - lastStat >= 5000) {
    Serial.printf("[LACZE] stan %u Hz: %.1f okresow/s, odrzucone %u, najdluzszy obieg %u ms, fifo_drops=%u\n", stateHz,
                  statSlots * 1000.0f / (now - lastStat), (unsigned)statLost, (unsigned)maxLoop, (unsigned)imu.drops);
    statSlots = statLost = maxLoop = 0; lastStat = now;
  }

  service();
  handleButtons();
  calUpdate();
  autoOff();

  // obrot ekranu mogl sie zmienic w menu
  if (M5.Display.width() != W) {
    W = M5.Display.width(); H = M5.Display.height();
    cv.deleteSprite(); cv.createSprite(W, H);
  }

  if (now - lastDraw >= 33) {
    lastDraw = now;
    if (modeSelect)             drawModeList(cv, modeSel);
    else if (menuOpen)          drawMenu();
    else if (calScreen)         drawCal();
    else                        drawMain();
    service();
    cv.pushSprite(0, 0);
  }
  if (now - lastLog >= 500) {
    lastLog = now;
    Serial.printf("g=(%.2f %.2f %.2f) cant=%.2f pitch=%.2f%s fifo_drops=%u\n", g.x, g.y, g.z, cant, pitch, cantValid ? "" : " (n/a)", (unsigned)imu.drops);
  }
}
