"""Protocol contract checks; the golden bytes match firmware/test/unit/test_telemetry.cpp and the
CBOR requests in firmware/test/ztest/robot/src/test_codec.cpp."""

import math

import cbor2

from balancer_protocol import (FLAG_ENABLED, FLAG_WHEELS_VALID, Command, TelemetrySample, decode_frame,
                               decode_response, encode_command, encode_frame)

GOLDEN_FRAME = bytes.fromhex(
    '01010201'
    '40e20100'
    '0000003f'
    '000080bf'
    '00000040'
    '0000803e'
    '000000be'
    '0000403f'
    '0000c03f'
    '0040'
    '0180'
    '03010300')

GOLDEN_SAMPLE = TelemetrySample(t_us=123456, pitch=0.5, pitch_rate=-1.0, wheel_pos=2.0, wheel_vel=0.25,
                                yaw_rate=-0.125, sp_velocity=0.75, sp_yaw_rate=1.5, cmd_left=0.5, cmd_right=-1.0,
                                state=3, controller=1, flags=FLAG_ENABLED | FLAG_WHEELS_VALID)


def test_decodes_the_firmware_golden_frame():
    frame = decode_frame(GOLDEN_FRAME)
    assert frame.seq == 0x0102
    assert len(frame.samples) == 1
    s = frame.samples[0]
    assert s.t_us == 123456
    assert s.pitch == 0.5 and s.yaw_rate == -0.125
    assert math.isclose(s.cmd_left, 0.5, abs_tol=1e-4)
    assert s.cmd_right == -1.0
    assert s.flags == FLAG_ENABLED | FLAG_WHEELS_VALID


def test_encodes_the_same_golden_frame():
    assert encode_frame([GOLDEN_SAMPLE], 0x0102) == GOLDEN_FRAME


def test_commands_match_what_the_firmware_tests_decode():
    assert encode_command(Command.HELLO) == bytes([0x81, 0x01])
    assert encode_command(Command.PARAM_GET, 10) == bytes([0x82, 0x07, 0x0a])
    assert encode_command(Command.PARAM_SET, 10, 12.5) == bytes.fromhex('83080afb4029000000000000')
    assert encode_command(Command.PARAM_SET, 10, 30) == bytes([0x83, 0x08, 0x0a, 0x18, 0x1e])


def test_decodes_a_response():
    response = decode_response(cbor2.dumps([7, 0, 10, 20.0]))
    assert response.ok and response.command == Command.PARAM_GET and response.results == [10, 20.0]
    assert not decode_response(cbor2.dumps([8, -34, 10])).ok
