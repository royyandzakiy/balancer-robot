"""BLE client for the balancer robot, for the bench and as a reference for the companion app.

    python tools/robot_client.py scan
    python tools/robot_client.py status
    python tools/robot_client.py arm | disarm
    python tools/robot_client.py drive 0.3 0.5 --seconds 3
    python tools/robot_client.py param list | get pitch.kp | set pitch.kp 18 | save
    python tools/robot_client.py ctrl pitch_pid
    python tools/robot_client.py stream --seconds 10 [--csv out.csv]

--address picks a robot; otherwise the first one advertising the robot service is used.
"""

from __future__ import annotations

import argparse
import asyncio
import csv
import sys
import time

from bleak import BleakClient, BleakScanner

from balancer_protocol import (COMMAND_UUID, PROTOCOL_VERSION, RESPONSE_UUID, SERVICE_UUID, TELEMETRY_UUID,
                               Command, Fault, Mode, Response, State, decode_frame, decode_response,
                               encode_command)

CONTROLLERS = ['cascade_pid', 'pitch_pid']  # ControllerSet order in the firmware


class Robot:
    def __init__(self, client: BleakClient):
        self._client = client
        self._responses: asyncio.Queue[Response] = asyncio.Queue()

    async def start(self) -> None:
        await self._client.start_notify(RESPONSE_UUID, self._on_response)
        hello = await self.request(Command.HELLO)
        if hello.results[0] != PROTOCOL_VERSION:
            raise SystemExit(f'robot speaks protocol {hello.results[0]}, this client {PROTOCOL_VERSION}')
        print(f'connected, firmware {hello.results[1]}', file=sys.stderr)

    def _on_response(self, _sender, data: bytearray) -> None:
        self._responses.put_nowait(decode_response(bytes(data)))

    async def request(self, command: Command, *args, timeout: float = 2.0) -> Response:
        await self._client.write_gatt_char(COMMAND_UUID, encode_command(command, *args), response=True)
        response = await asyncio.wait_for(self._responses.get(), timeout)
        if response.status != 0:
            raise SystemExit(f'{command.name} failed: status {response.status}')
        return response

    async def param_list(self) -> list[list]:
        """[id, value, min, max, name] per param; the firmware sends one response each."""
        await self._client.write_gatt_char(COMMAND_UUID, encode_command(Command.PARAM_LIST), response=True)
        params = []
        while True:
            try:
                params.append((await asyncio.wait_for(self._responses.get(), 0.5)).results)
            except asyncio.TimeoutError:
                return params


async def find_robot(address: str | None) -> str:
    if address:
        return address
    devices = await BleakScanner.discover(timeout=5.0, service_uuids=[SERVICE_UUID])
    if not devices:
        raise SystemExit('no robot found')
    return devices[0].address


async def stream(client: BleakClient, seconds: float, csv_path: str | None) -> None:
    writer = None
    out = open(csv_path, 'w', newline='') if csv_path else None
    last_seq = None

    def on_frame(_sender, data: bytearray) -> None:
        nonlocal writer, last_seq
        frame = decode_frame(bytes(data))
        if last_seq is not None and (frame.seq - last_seq) & 0xffff != 1:
            print(f'lost {((frame.seq - last_seq) & 0xffff) - 1} frame(s)', file=sys.stderr)
        last_seq = frame.seq
        for s in frame.samples:
            if out:
                if writer is None:
                    writer = csv.DictWriter(out, fieldnames=list(vars(s)))
                    writer.writeheader()
                writer.writerow(vars(s))
            else:
                print(f'{s.t_us:10d} pitch={s.pitch:+.4f} rate={s.pitch_rate:+.3f} v={s.wheel_vel:+.3f} '
                      f'cmd={s.cmd_left:+.2f}/{s.cmd_right:+.2f} {State(s.state).name}')

    await client.start_notify(TELEMETRY_UUID, on_frame)
    await asyncio.sleep(seconds)
    await client.stop_notify(TELEMETRY_UUID)
    if out:
        out.close()


async def main(args: argparse.Namespace) -> None:
    if args.cmd == 'scan':
        for d in await BleakScanner.discover(timeout=5.0, service_uuids=[SERVICE_UUID]):
            print(d.address, d.name)
        return

    async with BleakClient(await find_robot(args.address)) as client:
        robot = Robot(client)
        await robot.start()
        if args.cmd == 'status':
            r = await robot.request(Command.STATUS)
            state, mode, controller, fault = r.results
            print(f'state={State(state).name.lower()} mode={Mode(mode).name.lower()} '
                  f'controller={CONTROLLERS[controller]} fault={Fault(fault).name.lower()}')
        elif args.cmd in ('arm', 'disarm'):
            await robot.request(Command.ARM if args.cmd == 'arm' else Command.DISARM)
        elif args.cmd == 'mode':
            await robot.request(Command.SET_MODE, int(Mode[args.mode.upper()]))
        elif args.cmd == 'ctrl':
            await robot.request(Command.SELECT_CONTROLLER, CONTROLLERS.index(args.name))
        elif args.cmd == 'drive':
            end = time.monotonic() + args.seconds
            while time.monotonic() < end:  # refresh inside the 500 ms setpoint timeout
                await robot.request(Command.DRIVE, args.velocity, args.yaw_rate)
                await asyncio.sleep(0.1)
        elif args.cmd == 'param':
            if args.action == 'list':
                for pid, value, lo, hi, name in await robot.param_list():
                    print(f'{name:20} {value:10.4f}  id={pid:<3} [{lo:g}, {hi:g}]')
            elif args.action == 'save':
                await robot.request(Command.PARAM_SAVE)
            else:
                ids = {name: pid for pid, _value, _lo, _hi, name in await robot.param_list()}
                if args.name not in ids:
                    raise SystemExit(f'unknown param {args.name}')
                if args.action == 'get':
                    print(f'{args.name}={(await robot.request(Command.PARAM_GET, ids[args.name])).results[1]:.4f}')
                else:
                    await robot.request(Command.PARAM_SET, ids[args.name], float(args.value))
        elif args.cmd == 'stream':
            await robot.request(Command.TELEMETRY_CONFIG, 1, args.decimation)
            await stream(client, args.seconds, args.csv)


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--address', help='BLE address (default: first robot found)')
    sub = p.add_subparsers(dest='cmd', required=True)
    sub.add_parser('scan')
    sub.add_parser('status')
    sub.add_parser('arm')
    sub.add_parser('disarm')
    m = sub.add_parser('mode')
    m.add_argument('mode', choices=[x.name.lower() for x in Mode])
    c = sub.add_parser('ctrl')
    c.add_argument('name', choices=CONTROLLERS)
    d = sub.add_parser('drive')
    d.add_argument('velocity', type=float)
    d.add_argument('yaw_rate', type=float)
    d.add_argument('--seconds', type=float, default=2.0)
    pr = sub.add_parser('param')
    pr.add_argument('action', choices=['list', 'get', 'set', 'save'])
    pr.add_argument('name', nargs='?')
    pr.add_argument('value', nargs='?')
    s = sub.add_parser('stream')
    s.add_argument('--seconds', type=float, default=10.0)
    s.add_argument('--decimation', type=int, default=10)
    s.add_argument('--csv', help='write samples to a CSV file instead of printing')
    return p.parse_args()


if __name__ == '__main__':
    asyncio.run(main(parse_args()))
