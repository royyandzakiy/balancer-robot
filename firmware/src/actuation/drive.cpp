// actuation/drive.cpp — motor driver class adapter
#include "actuation/drive.hpp"
#include "core/common/math.hpp"
#include <balancer/drivers/motor.h>
#include <cmath>
#include <cstdint>
#include <zephyr/device.h>

namespace balancer::actuation {

namespace {

const struct device *const kLeft = DEVICE_DT_GET(DT_ALIAS(motor_left));
const struct device *const kRight = DEVICE_DT_GET(DT_ALIAS(motor_right));

std::int16_t to_driver(float command) {
    return static_cast<std::int16_t>(std::lround(clampf(command, -1.0f, 1.0f) * MOTOR_COMMAND_MAX));
}

} // namespace

bool Drive::ready() const {
    return device_is_ready(kLeft) && device_is_ready(kRight);
}

void Drive::set(const MotorCommand &command) {
    (void)motor_set(kLeft, to_driver(command.left));
    (void)motor_set(kRight, to_driver(command.right));
}

} // namespace balancer::actuation
