// test_closed_loop.cpp — the whole firmware path on native_sim: sensor API, control thread,
// supervisor, motor driver class, simulated plant
#include "core/common/math.hpp"
#include "core/params/params.hpp"
#include "robot_fixture.hpp"
#include <cmath>
#include <zephyr/ztest.h>

using balancer::deg_to_rad;
using balancer::protocol::Fault;
using balancer::protocol::Mode;
using balancer::protocol::Source;
using balancer::protocol::SupervisorState;
namespace commands = balancer::commands;

namespace {

void arm_and_balance() {
    zassert_true(commands::arm().has_value());
    zassert_true(fixture::wait_for(SupervisorState::Balancing, K_SECONDS(1)), "did not start balancing");
}

// Keeps a setpoint alive (the supervisor drops it after the timeout) for `ms`
void drive_for(float velocity, float yaw_rate, int ms, Source source = Source::Shell) {
    for (int t = 0; t < ms; t += 100) {
        zassert_true(commands::drive({.velocity = velocity, .yaw_rate = yaw_rate}, source).has_value());
        k_msleep(100);
    }
}

void before(void * /*fixture*/) {
    fixture::reset_robot();
}

} // namespace

ZTEST_SUITE(closed_loop, nullptr, nullptr, before, nullptr, nullptr);

ZTEST(closed_loop, test_arm_balances_upright) {
    arm_and_balance();
    k_msleep(3000);
    const auto s = fixture::plant_state();
    zassert_equal(commands::status().state, SupervisorState::Balancing);
    zassert_true(std::fabs(s.pitch) < deg_to_rad(2.0f), "pitch %f", static_cast<double>(s.pitch));
    zassert_true(std::fabs(s.x_dot) < 0.05f, "drifting at %f m/s", static_cast<double>(s.x_dot));
}

ZTEST(closed_loop, test_recovers_from_push) {
    arm_and_balance();
    k_msleep(1000);
    sim_plant_push(fixture::plant(), 0.3f);
    k_msleep(3000);
    const auto s = fixture::plant_state();
    zassert_equal(commands::status().state, SupervisorState::Balancing);
    zassert_true(std::fabs(s.pitch) < deg_to_rad(2.0f), "pitch %f", static_cast<double>(s.pitch));
    zassert_true(std::fabs(s.x_dot) < 0.05f, "x_dot %f", static_cast<double>(s.x_dot));
}

ZTEST(closed_loop, test_tracks_setpoint_then_stops_when_it_times_out) {
    arm_and_balance();
    drive_for(0.3f, 0.5f, 3000);
    auto s = fixture::plant_state();
    zassert_within(s.x_dot, 0.3f, 0.08f, "x_dot %f", static_cast<double>(s.x_dot));
    zassert_within(s.yaw_rate, 0.5f, 0.15f, "yaw_rate %f", static_cast<double>(s.yaw_rate));

    // No refresh: the setpoint expires after CONFIG_BALANCER_SETPOINT_TIMEOUT_MS and it brakes
    k_msleep(CONFIG_BALANCER_SETPOINT_TIMEOUT_MS + 2500);
    s = fixture::plant_state();
    zassert_true(std::fabs(s.x_dot) < 0.05f, "still moving at %f", static_cast<double>(s.x_dot));
    zassert_true(std::fabs(s.yaw_rate) < 0.05f, "still turning at %f", static_cast<double>(s.yaw_rate));
}

ZTEST(closed_loop, test_tilt_trips_fault_and_disarm_clears_it) {
    arm_and_balance();
    sim_plant_reset(fixture::plant(), deg_to_rad(60.0f));
    zassert_true(fixture::wait_for(SupervisorState::Fault, K_MSEC(300)));
    zassert_equal(commands::status().fault, Fault::Tilt);
    k_msleep(20);
    const auto snap = balancer::rt::shared().snapshot.read();
    zassert_false(snap.enabled);
    zassert_equal(snap.command.left, 0.0f);

    zassert_false(commands::arm().has_value(), "arming out of a fault must need a disarm first");
    zassert_true(commands::disarm().has_value());
    zassert_true(fixture::wait_for(SupervisorState::Idle, K_MSEC(200)));
    zassert_equal(commands::status().fault, Fault::None);
}

ZTEST(closed_loop, test_armed_waits_until_upright) {
    sim_plant_reset(fixture::plant(), deg_to_rad(20.0f)); // falls over and lies there
    k_msleep(500);
    zassert_true(commands::arm().has_value());
    k_msleep(500);
    zassert_equal(commands::status().state, SupervisorState::Armed);

    sim_plant_reset(fixture::plant(), 0.0f); // picked up and held upright
    zassert_true(fixture::wait_for_estimate(0.0f, K_SECONDS(5)));
    zassert_true(fixture::wait_for(SupervisorState::Balancing, K_SECONDS(1)));
}

ZTEST(closed_loop, test_mode_decides_who_may_drive) {
    zassert_true(commands::set_mode(static_cast<std::uint8_t>(Mode::TeleopApp)).has_value());
    zassert_false(commands::drive({.velocity = 0.2f}, Source::Shell).has_value());
    zassert_true(commands::drive({.velocity = 0.2f}, Source::Ble).has_value());
    zassert_false(commands::set_mode(99).has_value());
}

ZTEST(closed_loop, test_controller_switch_only_when_not_balancing) {
    arm_and_balance();
    zassert_false(commands::select_controller(1).has_value());
    zassert_true(commands::disarm().has_value());
    zassert_true(fixture::wait_for(SupervisorState::Idle, K_MSEC(200)));
    zassert_true(commands::select_controller(1).has_value());
    k_msleep(10);
    zassert_equal(commands::status().controller, 1);

    // pitch_pid holds it upright too (it drifts, so only briefly)
    arm_and_balance();
    k_msleep(1500);
    zassert_equal(commands::status().state, SupervisorState::Balancing);
    zassert_true(std::fabs(fixture::plant_state().pitch) < deg_to_rad(3.0f));
}

ZTEST(closed_loop, test_params_apply_at_the_next_step) {
    const auto *fault_tilt = balancer::find_param("limit.fault_tilt");
    zassert_not_null(fault_tilt);
    zassert_false(commands::param_set(fault_tilt->id, 5.0f).has_value(), "out of range must be rejected");

    arm_and_balance();
    zassert_true(commands::param_set(fault_tilt->id, deg_to_rad(6.0f)).has_value());
    sim_plant_push(fixture::plant(), 0.5f); // fine with the default limit, not with 6 degrees
    zassert_true(fixture::wait_for(SupervisorState::Fault, K_SECONDS(1)));
    zassert_equal(commands::status().fault, Fault::Tilt);
}
