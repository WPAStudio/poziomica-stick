// Serwer BLE. Wszystkie funkcje wolaj z loop(); zapisy z telefonu trafiaja do kolejki (bleNextCommand).
#pragma once
#include "protocol.h"

struct BleCommand { uint8_t len; uint8_t data[8]; };

bool bleEnable(const InfoPkt &info);     // pierwsze wywolanie uruchamia BLE
void bleDisable();                       // rozlacza i przestaje sie rozglaszac
bool bleConnected();
const char *bleName();
bool bleNextCommand(BleCommand &c);
bool bleStateWanted();                   // ktos subskrybuje
bool bleShotWanted();
void bleSetInfo(const InfoPkt &p);
void bleSendState(const StatePkt &p);
bool bleSendShot(const ShotPkt &p);      // false = sprobuj ponownie
bool bleTimerWanted();
bool bleSendTimer(const TimerPkt &p);
bool bleReply(uint8_t op, uint8_t status);
bool bleWaveWanted();
int  blePayload();                       // ile bajtow miesci jeden notify (MTU - 3)
bool bleSendWave(const uint8_t *d, size_t len);
