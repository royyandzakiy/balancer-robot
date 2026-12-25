"""System tests: the real firmware on native_sim, through its shell, like a person at the bench.

Each test gets a freshly booted firmware (twister's dut fixture), so the order does not matter.
The simulated plant runs in real time, so the sleeps below are real seconds.
"""

import time

from twister_harness import Shell

from robot import arm_and_balance, fails, number, ok, run, status, wait_for_state


def test_boots_calibrates_and_idles(shell: Shell):
    values = wait_for_state(shell, 'idle')
    assert values['fault'] == 'none'
    assert values['controller'] == 'cascade_pid'
    assert values['paced_by_imu'] == '1'
    assert values['wheels'] == '1'


def test_balances_and_rejects_a_push(shell: Shell):
    arm_and_balance(shell)
    time.sleep(1.0)
    ok(shell, 'sim push 0.3')
    time.sleep(3.0)

    values = status(shell)
    plant = run(shell, 'sim state')
    assert values['state'] == 'balancing'
    assert abs(number(plant, 'pitch_deg')) < 2.0
    assert abs(number(plant, 'x_dot')) < 0.05
    assert int(values['overruns']) == 0


def test_drives_then_stops_when_the_setpoint_times_out(shell: Shell):
    arm_and_balance(shell)
    for _ in range(25):  # 2.5 s, refreshed well inside the 500 ms timeout
        ok(shell, 'robot drive 0.3 0')
        time.sleep(0.1)
    assert abs(number(run(shell, 'sim state'), 'x_dot') - 0.3) < 0.1

    time.sleep(3.0)  # no refresh: back to zero, and braked
    values = status(shell)
    assert number(values, 'sp_velocity') == 0.0
    assert abs(number(run(shell, 'sim state'), 'x_dot')) < 0.05


def test_falling_over_trips_a_fault_until_disarmed(shell: Shell):
    arm_and_balance(shell)
    ok(shell, 'sim reset 60')
    values = wait_for_state(shell, 'fault', timeout=1.0)
    assert values['fault'] == 'tilt'
    assert values['enabled'] == '0'

    fails(shell, 'robot arm')
    ok(shell, 'robot disarm')
    assert wait_for_state(shell, 'idle')['fault'] == 'none'


def test_params_are_bounded_and_take_effect(shell: Shell):
    wait_for_state(shell, 'idle')
    fails(shell, 'robot param set pitch.kp 1000')
    fails(shell, 'robot param set no.such 1')
    ok(shell, 'robot param set pitch.kp 18.5')
    assert number(run(shell, 'robot param get pitch.kp'), 'pitch.kp') == 18.5

    listing = run(shell, 'robot param list')
    assert number(listing, 'pitch.kp') == 18.5
    ok(shell, 'robot param reset')
    assert number(run(shell, 'robot param get pitch.kp'), 'pitch.kp') == 20.0


def test_controller_switch_only_while_not_balancing(shell: Shell):
    arm_and_balance(shell)
    fails(shell, 'robot ctrl pitch_pid')
    ok(shell, 'robot disarm')
    wait_for_state(shell, 'idle')
    ok(shell, 'robot ctrl pitch_pid')
    time.sleep(0.1)
    assert status(shell)['controller'] == 'pitch_pid'


def test_mode_decides_who_may_drive(shell: Shell):
    wait_for_state(shell, 'idle')
    ok(shell, 'robot mode app')
    assert status(shell)['mode'] == 'app'
    fails(shell, 'robot drive 0.2 0')  # the shell is not the app
    ok(shell, 'robot mode tuning')
    ok(shell, 'robot drive 0.2 0')
