# BLE protocol

Wire contract between the firmware (`firmware/src/core/protocol/`, `firmware/src/comms/`) and its clients
(`companion-app/`, `tools/`). Version **1** (`kVersion` in `firmware/src/core/protocol/messages.hpp`): bump it on
any incompatible change, and clients refuse a mismatch after `Hello`.

## GATT

One primary service, 128-bit UUIDs `6f9a000N-5b2c-4c63-9e3f-7c1a2b3c4d5e`:

| N | Characteristic | Properties | Payload |
|---|---|---|---|
| 1 | robot service | — | — |
| 2 | command | write, write without response | CBOR request, max 64 bytes |
| 3 | response | notify | CBOR response |
| 4 | telemetry | notify | binary telemetry frame |

The firmware requests MTU 247 and the 2M PHY on connect. Telemetry needs the larger MTU: one sample is 40 bytes.
A firmware update service (MCUmgr SMP) joins later (plan phase 10).

## Commands

A request is a CBOR array `[id, args...]`. Every request gets at least one response on the response
characteristic: `[id, status, results...]`. Status is 0 or a negative errno. Floats may be sent as any CBOR float
width or as an integer.

| id | Command | Args | Results |
|---|---|---|---|
| 1 | Hello | — | protocol_version, firmware_version (text) |
| 2 | Arm | — | — |
| 3 | Disarm (also clears a fault) | — | — |
| 4 | SetMode | mode | — |
| 5 | Drive | velocity m/s, yaw_rate rad/s | — |
| 6 | SelectController | index | — |
| 7 | ParamGet | param id | id, value |
| 8 | ParamSet | param id, value | id |
| 9 | ParamSave (to flash) | — | — |
| 10 | ParamList | — | one response per param: id, value, min, max, name |
| 11 | TelemetryConfig | stream_mask, decimation (1..1000) | — |
| 12 | Status | — | state, mode, controller, fault |

- **Drive** setpoints expire after 500 ms (`CONFIG_BALANCER_SETPOINT_TIMEOUT_MS`): resend at 5–20 Hz while driving.
  They are accepted only from the source the mode allows.
- **SelectController** is refused while balancing. Index = position in `ControllerSet`
  (`firmware/src/core/control/controller_set.hpp`): 0 `cascade_pid`, 1 `pitch_pid`.
- Param ids, names and bounds: `kParamTable` in `firmware/src/core/params/params.hpp`, or ParamList.

| Enum | Values |
|---|---|
| mode | 0 tuning (shell or app), 1 app, 2 gamepad |
| state | 0 calibrating, 1 idle, 2 armed, 3 balancing, 4 fault |
| fault | 0 none, 1 tilt, 2 sensor |

| status | Meaning |
|---|---|
| 0 | ok |
| -EINVAL (-22) | bad or missing arguments |
| -EBUSY (-16) | not allowed in the current state or mode |
| -ENOENT (-2) | unknown param id |
| -ERANGE (-34) | value outside the param's bounds |
| -EBADMSG (-74) | request is not a CBOR array starting with an id |
| -ENOTSUP (-134) | unknown command, or not built in (ParamSave without settings) |
| -EIO (-5) | flash or other I/O failure |

## Telemetry frame

Little-endian. Header, then `count` samples. Samples are every Nth control step (decimation, default 10:
50 Hz at the 500 Hz loop), up to 6 per notification at MTU 247.

| Offset | Type | Field |
|---|---|---|
| 0 | u8 | frame version (1) |
| 1 | u8 | count |
| 2 | u16 | seq, +1 per frame (gaps = lost notifications) |

Sample, 40 bytes:

| Offset | Type | Field |
|---|---|---|
| 0 | u32 | t_us, firmware cycle clock, wraps |
| 4 | f32 | pitch [rad], positive leaning forward |
| 8 | f32 | pitch_rate [rad/s] |
| 12 | f32 | wheel_pos [m] |
| 16 | f32 | wheel_vel [m/s] |
| 20 | f32 | yaw_rate [rad/s] |
| 24 | f32 | setpoint velocity [m/s] |
| 28 | f32 | setpoint yaw_rate [rad/s] |
| 32 | i16 | left motor command × 32767 |
| 34 | i16 | right motor command × 32767 |
| 36 | u8 | supervisor state |
| 37 | u8 | controller index |
| 38 | u8 | flags: bit 0 motors enabled, bit 1 wheel encoders valid |
| 39 | u8 | reserved |

`test_telemetry.cpp` (firmware) and `tools/test_protocol.py` check the same golden frame, so both sides fail
together when the layout changes.
