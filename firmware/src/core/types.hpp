// core/types.hpp — signals passed between sensing, estimation, control and actuation
#pragma once
#include <array>

namespace balancer {

// Body frame: x forward, y left, z up. Pitch is positive when leaning forward, which is a positive
// rotation about +y, so pitch rate is gyro y. Yaw rate is gyro z (positive = turning left).
struct ImuSample {
    std::array<float, 3> accel{}; // specific force [m/s^2]
    std::array<float, 3> gyro{};  // [rad/s]
};

// Wheel angles relative to the chassis, as encoders measure them [rad]. valid = false when the
// robot has no encoders: the estimator then reports zero wheel motion.
struct WheelSample {
    float left = 0.0f;
    float right = 0.0f;
    bool valid = false;
};

struct State {
    float pitch = 0.0f;      // [rad]
    float pitch_rate = 0.0f; // [rad/s]
    float wheel_pos = 0.0f;  // distance travelled [m]
    float wheel_vel = 0.0f;  // [m/s]
    float yaw_rate = 0.0f;   // [rad/s]
};

struct Setpoint {
    float velocity = 0.0f; // [m/s]
    float yaw_rate = 0.0f; // [rad/s]
};

// Controller output, normalised: drive moves both wheels, turn spins them in opposite directions
struct Effort {
    float drive = 0.0f;
    float turn = 0.0f;
};

// Per-wheel command, normalised to [-1, 1]
struct MotorCommand {
    float left = 0.0f;
    float right = 0.0f;
};

} // namespace balancer
