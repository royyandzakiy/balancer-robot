// core/control/mixer.hpp — drive/turn effort to per-wheel commands
#pragma once
#include "core/common/math.hpp"
#include "core/params/params.hpp"
#include "core/types.hpp"
#include <cmath>

namespace balancer {

inline float apply_deadband(float command, float deadband) {
    if (command == 0.0f || deadband <= 0.0f) {
        return command;
    }
    return std::copysign(std::fabs(command) * (1.0f - deadband) + deadband, command);
}

// Balance has priority over steering: the turn share is cut back so neither wheel saturates
// because of it while drive is still within range.
inline MotorCommand mix(const Effort &effort, const Params &params) {
    const float drive = clampf(effort.drive, -1.0f, 1.0f);
    const float headroom = 1.0f - std::fabs(drive);
    const float turn = clampf(effort.turn, -headroom, headroom);
    return MotorCommand{
        .left = apply_deadband(drive - turn, params.motor_deadband),
        .right = apply_deadband(drive + turn, params.motor_deadband),
    };
}

} // namespace balancer
