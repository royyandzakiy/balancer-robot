// robot_fixture.hpp — start the robot once, put it back to a known state before each test
#pragma once
#include "commands/commands.hpp"
#include "core/protocol/messages.hpp"
#include "rt/shared.hpp"
#include <balancer/drivers/sim_plant.h>
#include <zephyr/kernel.h>

namespace fixture {

const struct device *plant();

// balancer_start() on first use, then: disarm, defaults, upright and still, idle
void reset_robot();

// Polls the supervisor state every 10 ms; false on timeout
bool wait_for(balancer::protocol::SupervisorState state, k_timeout_t timeout);

// Polls the estimated pitch until it is within 0.5 deg of `pitch` [rad]
bool wait_for_estimate(float pitch, k_timeout_t timeout);

sim_plant_state plant_state();

} // namespace fixture
