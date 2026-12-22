// Protokol BLE poziomica <-> eTarget, wersja 1. Opis: BLE.md
// Liczby little-endian. Pakiety maja <= 20 bajtow, wiec dzialaja bez negocjacji MTU
// (przebieg wstrzasu wykorzystuje wieksze MTU, jesli jest).
#pragma once
#include <stdint.h>

#define PROTO_VERSION 1
#define FW_VERSION    5

#define UUID_SERVICE "7b1e0001-5c3a-4f0e-9a52-6d1f8c2e4b70"
#define UUID_STATE   "7b1e0002-5c3a-4f0e-9a52-6d1f8c2e4b70"   // read, notify
#define UUID_SHOT    "7b1e0003-5c3a-4f0e-9a52-6d1f8c2e4b70"   // read, notify
#define UUID_CMD     "7b1e0004-5c3a-4f0e-9a52-6d1f8c2e4b70"   // write, notify (odpowiedzi)
#define UUID_INFO    "7b1e0005-5c3a-4f0e-9a52-6d1f8c2e4b70"   // read
#define UUID_WAVE    "7b1e0006-5c3a-4f0e-9a52-6d1f8c2e4b70"   // notify
#define UUID_TIMER   "7b1e0007-5c3a-4f0e-9a52-6d1f8c2e4b70"   // read, notify
// Rozszerzenia: opcjonalne, wykrywane po obecnosci charakterystyk
#define EXT_VERSION 1
#define UUID_EXTINFO  "7b1e0008-5c3a-4f0e-9a52-6d1f8c2e4b70"  // read, notify
#define UUID_SHOTEXT  "7b1e0009-5c3a-4f0e-9a52-6d1f8c2e4b70"  // read, notify
#define UUID_TIMEREXT "7b1e000a-5c3a-4f0e-9a52-6d1f8c2e4b70"  // read, notify
#define UUID_HISTORY  "7b1e000b-5c3a-4f0e-9a52-6d1f8c2e4b70"  // notify

#pragma pack(push, 1)
struct StatePkt {
  uint8_t  ver;
  uint8_t  flags;      // SF_*
  uint16_t session;    // losowy numer serii: zmienia sie po restarcie i po CMD_NEW_SERIES
  uint32_t tMs;        // zegar urzadzenia
  int16_t  cant;       // 0.01 st, + = w prawo
  int16_t  pitch;      // 0.01 st, + = lufa w gore
  uint16_t shots;      // liczba strzalow w serii
  uint8_t  battery;    // %, 255 = nieznana
  uint8_t  reserved;
};
struct ShotPkt {
  uint8_t  ver;
  uint8_t  flags;      // HF_*
  uint16_t session;
  uint32_t tMs;        // chwila strzalu, ten sam zegar co w StatePkt
  uint16_t no;         // numer strzalu w serii, od 1
  int16_t  cant;       // polozenie tuz przed strzalem
  int16_t  pitch;
  uint16_t peak;       // 0.01 g
  uint8_t  durMs;
  uint8_t  axialPct;
};
struct InfoPkt {
  uint8_t  ver;
  uint8_t  fw;
  uint8_t  sensIdx;
  uint8_t  rateHz;
  uint16_t threshold;  // 0.01 g
  uint16_t deadMs;
  uint8_t  shotBuffer; // ile ostatnich strzalow mozna pobrac ponownie
  uint8_t  waveBuffer; // dla ilu ostatnich strzalow jest przebieg wstrzasu
};
// Przebieg: najpierw naglowek (offset = WAVE_HEADER), potem kawalki: WaveChunkHdr + n * {i16 x, y, z}
struct WaveChunkHdr { uint16_t no, offset; };
struct WaveHeader {
  WaveChunkHdr h;
  uint16_t session;
  uint16_t rateHz;     // probek na sekunde
  uint16_t samples;    // ile probek w calosci
  uint16_t pre;        // ktora probka to chwila strzalu
  uint16_t lsbPerG;
};
struct TimerPkt {
  uint8_t  ver;
  uint8_t  state;      // TS_*
  uint32_t tMs;        // zegar urzadzenia, ten sam co w StatePkt i ShotPkt
  uint32_t remainMs;   // ile zostalo w chwili tMs
  uint16_t totalS;     // ustawiony czas
};
struct ExtInfoPkt {
  uint8_t  ver, caps;       // EC_*
  uint16_t session;
  uint32_t installId;       // losowy, trwaly; 0 = nieznany
  uint32_t bootNo;          // +1 przy kazdym starcie; 0 = nieznany
  uint16_t tolerance;       // 0.01 st
  uint16_t seriesNo;        // od 1 w tym uruchomieniu
  uint16_t historyMs;
  uint8_t  historyHz, historySlots;
};
struct ShotExtPkt {
  uint8_t  ver, flags;      // XF_*
  uint16_t session, no;
  uint16_t tolerance;       // 0.01 st, z chwili strzalu
  uint16_t runId;           // 0 = brak odliczania
  uint32_t elapsedMs;       // 0xFFFFFFFF = brak
  uint16_t seriesNo;
  uint16_t bootLow;
  uint8_t  runState;        // SR_* (timerlog.h)
  uint8_t  runTotalS;
};
struct TimerExtPkt {
  uint8_t  ver, state;      // TS_*
  uint8_t  reason;          // TE_* (timerlog.h)
  uint8_t  reserved;
  uint16_t runId;
  uint32_t startMs, endMs;
  uint16_t totalS, bootLow, seriesNo;
};
struct HistoryHeader {
  uint16_t no, marker;      // marker = 0xFFFF
  uint16_t session, count;
  uint32_t firstMs, lastMs;
  uint8_t  rateHz, reserved;
};
struct HistoryChunk { uint16_t no, offset; int16_t v[8]; };   // do 4 par {przechyl, pochylenie}
struct ReplyPkt { uint8_t op, status; };
#pragma pack(pop)
static_assert(sizeof(StatePkt) == 16 && sizeof(ShotPkt) == 18 && sizeof(InfoPkt) == 10 && sizeof(WaveHeader) == 14 && sizeof(TimerPkt) == 12 &&
              sizeof(ExtInfoPkt) == 20 && sizeof(ShotExtPkt) == 20 && sizeof(TimerExtPkt) == 20 &&
              sizeof(HistoryHeader) == 18 && sizeof(HistoryChunk) == 20, "rozmiar pakietu");

static const uint16_t WAVE_HEADER = 0xFFFF;

enum : uint8_t {
  SF_ANGLES = 0x01, SF_ZEROED = 0x02, SF_CALIBRATING = 0x04, SF_LEVEL = 0x08, SF_SHOT_READY = 0x10, SF_PITCH_ZEROED = 0x20
};
enum : uint8_t {
  HF_ANGLES = 0x01, HF_CLIPPED = 0x02, HF_UNCERTAIN = 0x04, HF_ZEROED = 0x08, HF_PITCH_ZEROED = 0x20
};
enum : uint8_t {
  CMD_ZERO_CANT  = 0x01,   // -
  CMD_ZERO_PITCH = 0x02,   // u8: 1 = biezace pochylenie to 0, 0 = usun
  CMD_SENS       = 0x03,   // u8: indeks progu
  CMD_DEAD_TIME  = 0x04,   // u16 ms
  CMD_RESEND     = 0x05,   // u16: od ktorego strzalu
  CMD_NEW_SERIES = 0x06,   // -
  CMD_RATE       = 0x07,   // u8: Hz
  CMD_GET_WAVE   = 0x08,   // u16: numer strzalu (diagnostyka)
  CMD_HISTORY    = 0x09,   // u16: numer strzalu
  CMD_SAFE_SERIES = 0x0A   // u16 sesja, u16 ostatni odebrany numer
};
enum : uint8_t { TS_OFF = 0, TS_READY = 1, TS_RUNNING = 2, TS_DONE = 3 };   // OFF = tryb sama poziomica
enum : uint8_t { EC_SHOTEXT = 0x01, EC_TIMEREXT = 0x02, EC_HISTORY = 0x04 };
enum : uint8_t { XF_VERDICT = 0x01, XF_WITHIN = 0x02 };
enum : uint8_t { RS_OK = 0, RS_BAD = 1, RS_BUSY = 2, RS_FAILED = 3, RS_STARTED = 4 };
