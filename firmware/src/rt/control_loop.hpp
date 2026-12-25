// rt/control_loop.hpp — the real-time thread: IMU -> estimator -> controller -> motors
#pragma once

namespace balancer::rt {

// Paced by the IMU's data-ready trigger, or by a k_timer when the driver has none
void start_control_loop();

// True when the loop is paced by the IMU rather than the fallback timer
bool paced_by_imu();

} // namespace balancer::rt
