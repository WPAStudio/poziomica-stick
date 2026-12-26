# BLE protocol: level ↔ eTarget (version 1)

[Polski](BLE.md) | **English**

> This page covers the base protocol. Optional extensions (tolerance verdict, timer run IDs, persistent boot ID, 3 s position history) are currently documented only in [Polish](BLE.md#rozszerzenia-wersja-1). They use separate characteristics and do not change anything below.

The level is a peripheral (GATT server). It advertises as `Poziomica-XXXX` and accepts one connection at a time, without pairing. Numbers are **little-endian**. The packets below are at most 20 bytes, so no MTU negotiation is needed. Scan by service UUID, not by name.

| Item | UUID | Operations |
|---|---|---|
| Service | `7b1e0001-5c3a-4f0e-9a52-6d1f8c2e4b70` | |
| State | `7b1e0002-…` | read, notify (10 Hz by default) |
| Shot | `7b1e0003-…` | read (last sent), notify |
| Command | `7b1e0004-…` | write, notify (replies) |
| Info | `7b1e0005-…` | read |
| Timer | `7b1e0007-…` | read, notify |

**Signs:** cant `+` right, `−` left; pitch `+` muzzle up, `−` muzzle down. The sensor does **not** measure horizontal rotation (aiming left/right).

## State (16 bytes)

| Byte | Type | Field |
|---|---|---|
| 0 | u8 | protocol version |
| 1 | u8 | flags: 0x01 angles valid, 0x02 cant ZERO set, 0x04 calibrating, 0x08 within tolerance, 0x10 shot detection working, 0x20 pitch zero set |
| 2 | u16 | session number (random) |
| 4 | u32 | device clock [ms] |
| 8 | i16 | cant [0.01°] |
| 10 | i16 | pitch [0.01°] |
| 12 | u16 | shots in the series |
| 14 | u8 | battery [%], 255 = unknown |
| 15 | u8 | reserved |

## Shot (18 bytes)

| Byte | Type | Field |
|---|---|---|
| 0 | u8 | protocol version |
| 1 | u8 | flags: 0x01 angles valid, 0x02 sensor saturated, 0x04 position uncertain, 0x08 cant ZERO set, 0x20 pitch zero set |
| 2 | u16 | session number |
| 4 | u32 | time of the shot [ms], same clock as State |
| 8 | u16 | shot number in the series, from 1 |
| 10 | i16 | cant [0.01°] |
| 12 | i16 | pitch [0.01°] |
| 14 | u16 | peak acceleration [0.01 g] |
| 16 | u8 | shock duration [ms], up to 40 |
| 17 | u8 | share of the shock along the barrel [%] |

Angles are averaged over about 180–30 ms **before** the shot. Position is marked uncertain within 300 ms of the previous shot or right after power-on.

Use the shot time field, not the moment of reception:

```
offset = min(state_received_at − state.clock)      // over the last few dozen packets
shot_time = shot.time + offset
```

## Timer (12 bytes)

| Byte | Type | Field |
|---|---|---|
| 0 | u8 | protocol version |
| 1 | u8 | state: 0 = off (mode without a timer), 1 = ready, 2 = running, 3 = finished |
| 2 | u32 | device clock [ms], same as in State and Shot |
| 6 | u32 | time left [ms] at that moment |
| 10 | u16 | selected time [s]: 120 / 90 / 60 / 30 |

Sent right after notifications are enabled, on every change, and every 500 ms. Count down locally and treat each packet as a sync. Round seconds **up** to match the device: `seconds = (left_ms + 999) / 1000`. Hide the timer in state 0. After a disconnect, do not assume the timer is still running.

Time of a shot since the start (for a shot fired while running):

```
end = timer.clock + timer.left_ms                  // from a packet in state 2
since_start = selected_time·1000 − (end − shot.time)
```

Older v05 firmware lacks this characteristic. If it is missing, skip the timer.

## Info (10 bytes)

`u8` protocol version, `u8` firmware version, `u8` threshold index, `u8` state rate [Hz], `u16` threshold [0.01 g], `u16` dead time [ms], `u8` shot buffer size, `u8` reserved.

## Commands

First byte is the code, followed by arguments. The reply is a notification: `u8 code, u8 status`.
Status: 0 OK, 1 bad data, 2 busy, 3 failed, 4 started.

| Code | Argument | Action |
|---|---|---|
| 0x01 | – | cant ZERO: status 4 first, then 0 or 3 after about 2 s |
| 0x02 | u8 | pitch: 1 = current becomes 0°, 0 = clear |
| 0x03 | u8 | shot threshold: 0 = 3 g, 1 = 5 g, 2 = 8 g, 3 = 12 g, 4 = 2 g, 5 = 4 g, 6 = 6 g, 7 = 10 g |
| 0x04 | u16 | dead time after a shot, 80–5000 ms (default 150) |
| 0x05 | u16 | resend shots from this number (last 64 are kept) |
| 0x06 | – | new series: counter reset, new session number. Clears the shot buffer immediately, does not stop the timer |
| 0x07 | u8 | state rate, 1–50 Hz (until power-off) |

Commands 0x02–0x04 are remembered after power-off.

## Recommended client flow

1. Scan by service UUID, connect, read Info and check the protocol version.
2. Enable notifications for Command, Shot, Timer, then State. On Android, run GATT operations one at a time.
3. After reconnecting, compare the session number. If unchanged and the shot count exceeds the last known number N, send `0x05` with N+1. If changed, start a new series.
4. Identify shots by (session, number) and ignore duplicates.
5. Android 12+: `BLUETOOTH_SCAN` (with `neverForLocation`) and `BLUETOOTH_CONNECT`. Older: `ACCESS_FINE_LOCATION`.

An accelerometer cannot reliably tell a shot from a hard knock, so let the user delete a shot. The default 5 g threshold is a starting point and needs checking at the range.
