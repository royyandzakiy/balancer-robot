// robot_fixture.cpp
#include "robot_fixture.hpp"
#include "core/common/math.hpp"
#include <balancer/balancer.h>
#include <cmath>
#include <zephyr/ztest.h>

namespace fixture {

using balancer::protocol::SupervisorState;

const struct device *plant() {
    return DEVICE_DT_GET(DT_ALIAS(imu0));
}

void reset_robot() {
    static bool started = false;
    if (!started) {
        zassert_ok(balancer_start());
        started = true;
        zassert_true(wait_for(SupervisorState::Idle, K_SECONDS(2)), "never finished calibrating");
    }
    (void)balancer::commands::disarm();
    zassert_true(wait_for(SupervisorState::Idle, K_SECONDS(1)));
    zassert_true(balancer::commands::param_reset().has_value());
    zassert_true(balancer::commands::set_mode(static_cast<std::uint8_t>(balancer::protocol::Mode::Tuning)).has_value());
    zassert_true(balancer::commands::select_controller(0).has_value());
    sim_plant_reset(plant(), 0.0f);
    zassert_true(wait_for_estimate(0.0f, K_SECONDS(5)), "estimate did not settle upright");
}

bool wait_for_estimate(float pitch, k_timeout_t timeout) {
    // sim_plant_reset teleports the plant: the gyro sees no rotation, so the complementary filter
    // only converges through the accelerometer (time constant est.tau). A real robot that is
    // picked up and set upright is tracked by the gyro and needs no wait.
    const k_timepoint_t deadline = sys_timepoint_calc(timeout);
    while (std::fabs(balancer::rt::shared().snapshot.read().state.pitch - pitch) > balancer::deg_to_rad(0.5f)) {
        if (sys_timepoint_expired(deadline)) {
            return false;
        }
        k_msleep(10);
    }
    return true;
}

bool wait_for(SupervisorState state, k_timeout_t timeout) {
    const k_timepoint_t deadline = sys_timepoint_calc(timeout);
    while (balancer::commands::status().state != state) {
        if (sys_timepoint_expired(deadline)) {
            return false;
        }
        k_msleep(10);
    }
    return true;
}

sim_plant_state plant_state() {
    sim_plant_state s{};
    sim_plant_get_state(plant(), &s);
    return s;
}

} // namespace fixture
