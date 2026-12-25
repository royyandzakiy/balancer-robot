"""Helpers for driving the firmware over its shell: `robot ...` / `sim ...` print key=value lines."""

import re
import time

from twister_harness import Shell

_PAIR = re.compile(r'([\w.]+)=(\S+)')  # keys like pitch.kp
_ANSI = re.compile(r'\x1b\[[0-9;]*m')


def lines_of(shell: Shell, command: str) -> list[str]:
    """Runs a shell command; its output lines without the shell's colour codes."""
    return [_ANSI.sub('', line).strip() for line in shell.exec_command(command)]


def run(shell: Shell, command: str) -> dict[str, str]:
    """Runs a shell command and merges every key=value pair it printed."""
    values: dict[str, str] = {}
    for line in lines_of(shell, command):
        values.update(_PAIR.findall(line))
    return values


def status(shell: Shell) -> dict[str, str]:
    return run(shell, 'robot status')


def number(values: dict[str, str], key: str) -> float:
    return float(values[key])


def wait_for_state(shell: Shell, state: str, timeout: float = 3.0) -> dict[str, str]:
    deadline = time.monotonic() + timeout
    while True:
        values = status(shell)
        if values.get('state') == state:
            return values
        if time.monotonic() > deadline:
            raise AssertionError(f'expected state={state}, last status: {values}')
        time.sleep(0.1)


def arm_and_balance(shell: Shell) -> None:
    wait_for_state(shell, 'idle')
    ok(shell, 'robot arm')
    wait_for_state(shell, 'balancing')


def ok(shell: Shell, command: str) -> None:
    lines = lines_of(shell, command)
    assert 'ok' in lines, f'{command!r}: {lines}'


def fails(shell: Shell, command: str) -> None:
    lines = lines_of(shell, command)
    assert any(line.startswith('error=') for line in lines), f'{command!r} should fail: {lines}'
