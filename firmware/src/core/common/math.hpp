// core/common/math.hpp — float helpers for the control code (ESP32 FPU is single precision, no double)
#pragma once
#include <algorithm>

namespace balancer {

inline constexpr float kPi = 3.14159265358979f;
inline constexpr float kGravity = 9.80665f;

constexpr float deg_to_rad(float deg) {
    return deg * kPi / 180.0f;
}
constexpr float rad_to_deg(float rad) {
    return rad * 180.0f / kPi;
}
constexpr float clampf(float value, float lo, float hi) {
    return std::clamp(value, lo, hi);
}

// First-order low-pass coefficient for time constant tau at step dt (0 = hold, 1 = no filtering)
constexpr float lowpass_alpha(float dt, float tau) {
    return tau <= 0.0f ? 1.0f : dt / (tau + dt);
}

} // namespace balancer
