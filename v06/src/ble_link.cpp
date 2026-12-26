#include <Arduino.h>
#include <BLE.h>
#include "ble_link.h"

static BLEServer         server;
static BLECharacteristic chState, chShot, chCmd, chInfo, chWave, chTimer, chExt[BX_N];
static QueueHandle_t     cmdQ = nullptr;
static bool              started = false;
static char              name[24] = "";

template <typename T> static const uint8_t *raw(const T &t) { return reinterpret_cast<const uint8_t *>(&t); }

static bool setupServer(const InfoPkt &info) {
  if (!cmdQ) cmdQ = xQueueCreate(16, sizeof(BleCommand));
  if (!cmdQ) return false;
  uint64_t mac = ESP.getEfuseMac();                 // ostatnie 2 bajty adresu odrozniaja urzadzenia
  snprintf(name, sizeof(name), "Poziomica-%02X%02X", (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));

  BTStatus st = BLE.begin(name);
  if (!st) { Serial.printf("[BLE] begin: %s\n", st.toString()); return false; }
  server = BLE.createServer();
  if (!server) return false;
  server.advertiseOnDisconnect(true);
  BLEService svc = server.createService(BLEUUID(UUID_SERVICE), 24);
  if (!svc) return false;
  chState = svc.createCharacteristic(BLEUUID(UUID_STATE), BLEProperty::Read | BLEProperty::Notify, BLEPermission::ReadOpen);
  chShot  = svc.createCharacteristic(BLEUUID(UUID_SHOT), BLEProperty::Read | BLEProperty::Notify, BLEPermission::ReadOpen);
  chCmd   = svc.createCharacteristic(BLEUUID(UUID_CMD), BLEProperty::Write | BLEProperty::WriteNR | BLEProperty::Notify,
                                     BLEPermission::WriteOpen);
  chInfo  = svc.createCharacteristic(BLEUUID(UUID_INFO), BLEProperty::Read, BLEPermission::ReadOpen);
  chWave  = svc.createCharacteristic(BLEUUID(UUID_WAVE), BLEProperty::Notify, BLEPermission::None);
  chTimer = svc.createCharacteristic(BLEUUID(UUID_TIMER), BLEProperty::Read | BLEProperty::Notify, BLEPermission::ReadOpen);
  static const char *const extUuid[BX_N] = {UUID_EXTINFO, UUID_SHOTEXT, UUID_TIMEREXT, UUID_HISTORY};
  for (int i = 0; i < BX_N; i++) {
    bool rd = i != BX_HISTORY;
    chExt[i] = svc.createCharacteristic(BLEUUID(extUuid[i]), rd ? BLEProperty::Read | BLEProperty::Notify : BLEProperty::Notify,
                                        rd ? BLEPermission::ReadOpen : BLEPermission::None);
    if (!chExt[i]) return false;
  }
  if (!chTimer || !chState || !chShot || !chCmd || !chInfo || !chWave) return false;
  chCmd.onWrite([](BLECharacteristic &c, const BLEConnInfo &) {     // watek BLE: tylko do kolejki
    size_t len = 0;
    const uint8_t *d = c.getValue(&len);
    BleCommand cmd = {};
    if (!d || len == 0 || len > sizeof(cmd.data)) return;
    cmd.len = len;
    memcpy(cmd.data, d, len);
    xQueueSend(cmdQ, &cmd, 0);
  });
  chInfo.setValue(raw(info), sizeof(info));
  st = server.start();
  if (!st) { Serial.printf("[BLE] server: %s\n", st.toString()); return false; }

  BLEAdvertising adv = BLE.getAdvertising();
  adv.addServiceUUID(BLEUUID(UUID_SERVICE));
  adv.setScanResponse(true);                        // UUID + nazwa nie mieszcza sie w jednym pakiecie
  adv.setInterval(100, 200);
  return true;
}

bool bleEnable(const InfoPkt &info) {
  if (!started) started = setupServer(info);
  if (!started) return false;
  server.advertiseOnDisconnect(true);
  BTStatus st = BLE.startAdvertising();
  Serial.printf("[BLE] %s: %s\n", name, st.toString());
  return (bool)st;
}

void bleDisable() {
  if (!started) return;
  server.advertiseOnDisconnect(false);
  for (auto &c : server.getConnections()) server.disconnect(c.getHandle());
  server.stopAdvertising();
}

bool bleConnected() { return started && server.getConnectedCount() > 0; }
const char *bleName() { return name; }
bool bleNextCommand(BleCommand &c) { return cmdQ && xQueueReceive(cmdQ, &c, 0) == pdTRUE; }
bool bleStateWanted() { return started && chState.getSubscribedCount() > 0; }
bool bleShotWanted()  { return started && chShot.getSubscribedCount() > 0; }
void bleSetInfo(const InfoPkt &p) { if (started) chInfo.setValue(raw(p), sizeof(p)); }

bool bleSendState(const StatePkt &p) {
  if (!started) return false;
  chState.setValue(raw(p), sizeof(p));
  return (bool)chState.notify(raw(p), sizeof(p));
}
bool bleSendShot(const ShotPkt &p) {
  if (!started) return false;
  chShot.setValue(raw(p), sizeof(p));
  return (bool)chShot.notify(raw(p), sizeof(p));
}
bool bleTimerWanted() { return started && chTimer.getSubscribedCount() > 0; }
bool bleSendTimer(const TimerPkt &p) {
  if (!started) return false;
  chTimer.setValue(raw(p), sizeof(p));
  return (bool)chTimer.notify(raw(p), sizeof(p));
}
bool bleExtWanted(BleExt x) { return started && chExt[x].getSubscribedCount() > 0; }
void bleExtSet(BleExt x, const void *d, size_t len) { if (started) chExt[x].setValue((const uint8_t *)d, len); }
bool bleExtNotify(BleExt x, const void *d, size_t len) { return started && (bool)chExt[x].notify((const uint8_t *)d, len); }
bool bleReply(uint8_t op, uint8_t status) {
  if (!started) return false;
  ReplyPkt r = {op, status};
  return (bool)chCmd.notify(raw(r), sizeof(r));
}
bool bleWaveWanted() { return started && chWave.getSubscribedCount() > 0; }
int blePayload() {
  auto subs = chWave.getSubscribedConnections();
  int mtu = subs.empty() ? 23 : server.getPeerMTU(subs[0]);
  return (mtu < 23 ? 23 : mtu) - 3;
}
bool bleSendWave(const uint8_t *d, size_t len) { return started && (bool)chWave.notify(d, len); }
