"""Python side of protocol/README.md: CBOR commands and the binary telemetry frame."""

from __future__ import annotations

import enum
import struct
from dataclasses import dataclass

import cbor2

PROTOCOL_VERSION = 1


def _uuid(n: int) -> str:
    return f'6f9a{n:04x}-5b2c-4c63-9e3f-7c1a2b3c4d5e'


SERVICE_UUID = _uuid(1)
COMMAND_UUID = _uuid(2)
RESPONSE_UUID = _uuid(3)
TELEMETRY_UUID = _uuid(4)


class Command(enum.IntEnum):
    HELLO = 1
    ARM = 2
    DISARM = 3
    SET_MODE = 4
    DRIVE = 5
    SELECT_CONTROLLER = 6
    PARAM_GET = 7
    PARAM_SET = 8
    PARAM_SAVE = 9
    PARAM_LIST = 10
    TELEMETRY_CONFIG = 11
    STATUS = 12


class Mode(enum.IntEnum):
    TUNING = 0
    APP = 1
    GAMEPAD = 2


class State(enum.IntEnum):
    CALIBRATING = 0
    IDLE = 1
    ARMED = 2
    BALANCING = 3
    FAULT = 4


class Fault(enum.IntEnum):
    NONE = 0
    TILT = 1
    SENSOR = 2


def encode_command(command: Command, *args: int | float) -> bytes:
    return cbor2.dumps([int(command), *args])


@dataclass
class Response:
    command: int
    status: int
    results: list

    @property
    def ok(self) -> bool:
        return self.status == 0


def decode_response(payload: bytes) -> Response:
    items = cbor2.loads(payload)
    if not isinstance(items, list) or len(items) < 2:
        raise ValueError(f'not a response: {payload.hex()}')
    return Response(command=items[0], status=items[1], results=items[2:])


# --- Telemetry --------------------------------------------------------------------

FRAME_VERSION = 1
_HEADER = struct.Struct('<BBH')
_SAMPLE = struct.Struct('<I7f2h3Bx')
COMMAND_SCALE = 32767.0

FLAG_ENABLED = 1 << 0
FLAG_WHEELS_VALID = 1 << 1


@dataclass
class TelemetrySample:
    t_us: int
    pitch: float
    pitch_rate: float
    wheel_pos: float
    wheel_vel: float
    yaw_rate: float
    sp_velocity: float
    sp_yaw_rate: float
    cmd_left: float
    cmd_right: float
    state: int
    controller: int
    flags: int


@dataclass
class TelemetryFrame:
    seq: int
    samples: list[TelemetrySample]


def decode_frame(payload: bytes) -> TelemetryFrame:
    version, count, seq = _HEADER.unpack_from(payload)
    if version != FRAME_VERSION:
        raise ValueError(f'telemetry frame version {version}, expected {FRAME_VERSION}')
    if len(payload) < _HEADER.size + count * _SAMPLE.size:
        raise ValueError(f'telemetry frame too short for {count} samples')
    samples = []
    for i in range(count):
        f = _SAMPLE.unpack_from(payload, _HEADER.size + i * _SAMPLE.size)
        samples.append(TelemetrySample(*f[:8], f[8] / COMMAND_SCALE, f[9] / COMMAND_SCALE, *f[10:]))
    return TelemetryFrame(seq=seq, samples=samples)


def encode_frame(samples: list[TelemetrySample], seq: int) -> bytes:
    """For tests and replay; the firmware is the real encoder."""
    out = bytearray(_HEADER.pack(FRAME_VERSION, len(samples), seq))
    for s in samples:
        out += _SAMPLE.pack(s.t_us, s.pitch, s.pitch_rate, s.wheel_pos, s.wheel_vel, s.yaw_rate, s.sp_velocity,
                            s.sp_yaw_rate, round(max(-1.0, min(1.0, s.cmd_left)) * COMMAND_SCALE),
                            round(max(-1.0, min(1.0, s.cmd_right)) * COMMAND_SCALE), s.state, s.controller, s.flags)
    return bytes(out)
