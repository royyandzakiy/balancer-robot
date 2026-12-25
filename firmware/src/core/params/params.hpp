// core/params/params.hpp — every tunable value, and the id/name table the shell, BLE and settings use
#pragma once
#include "core/common/errors.hpp"
#include "core/common/math.hpp"
#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <system_error>

namespace balancer {

struct PidGains {
    float kp = 0.0f;
    float ki = 0.0f;
    float kd = 0.0f;
    float i_limit = 0.0f;   // clamp on the integral contribution
    float out_limit = 1.0f; // clamp on the output
};

// Defaults balance the simulated plant (core/plant/wip_model.hpp), picked by a gain sweep against
// test/unit/test_closed_loop.cpp with about 2x margin. The real robot will need its own.
struct Params {
    // estimation
    float est_tau = 0.5f;            // complementary filter time constant [s]
    float est_wheel_vel_tau = 0.03f; // wheel velocity low-pass [s]
    float wheel_radius = 0.034f;     // [m]

    // control
    PidGains pitch{.kp = 20.0f, .ki = 0.0f, .kd = 0.6f, .i_limit = 0.3f, .out_limit = 1.0f};
    PidGains velocity{.kp = 0.3f, .ki = 0.05f, .kd = 0.0f, .i_limit = 0.06f, .out_limit = 0.15f};
    float yaw_kp = 0.1f;     // turn effort per rad/s of yaw-rate error
    float yaw_ff = 0.08f;    // turn effort per rad/s of yaw-rate setpoint
    float pitch_trim = 0.0f; // balance point offset [rad]

    // limits and supervision
    float max_velocity = 1.0f;   // setpoint clamp [m/s]
    float max_yaw_rate = 3.0f;   // setpoint clamp [rad/s]
    float fault_tilt = 0.7f;     // |pitch| beyond this trips a fault [rad] (~40 deg)
    float arm_tilt = 0.06f;      // |pitch| below this starts balancing once armed [rad] (~3.5 deg)
    float motor_deadband = 0.0f; // added to non-zero commands to overcome motor friction
};

// Bumped whenever the Params layout changes; persisted settings with another version are dropped.
inline constexpr std::uint16_t kParamsVersion = 1;

struct ParamDef {
    std::uint16_t id;      // stable: part of the BLE protocol (protocol/README.md)
    std::string_view name; // stable: shell and settings
    float min;
    float max;
    float &(*ref)(Params &);
};

// clang-format off
inline constexpr std::array kParamTable{
    ParamDef{1,  "est.tau",            0.01f, 10.0f,  +[](Params &p) -> float & { return p.est_tau; }},
    ParamDef{2,  "est.wheel_vel_tau",  0.0f,  1.0f,   +[](Params &p) -> float & { return p.est_wheel_vel_tau; }},
    ParamDef{3,  "robot.wheel_radius", 0.005f, 0.2f,  +[](Params &p) -> float & { return p.wheel_radius; }},
    ParamDef{10, "pitch.kp",           0.0f,  200.0f, +[](Params &p) -> float & { return p.pitch.kp; }},
    ParamDef{11, "pitch.ki",           0.0f,  200.0f, +[](Params &p) -> float & { return p.pitch.ki; }},
    ParamDef{12, "pitch.kd",           0.0f,  50.0f,  +[](Params &p) -> float & { return p.pitch.kd; }},
    ParamDef{13, "pitch.i_limit",      0.0f,  1.0f,   +[](Params &p) -> float & { return p.pitch.i_limit; }},
    ParamDef{14, "pitch.out_limit",    0.0f,  1.0f,   +[](Params &p) -> float & { return p.pitch.out_limit; }},
    ParamDef{15, "pitch.trim",         -0.3f, 0.3f,   +[](Params &p) -> float & { return p.pitch_trim; }},
    ParamDef{20, "vel.kp",             0.0f,  10.0f,  +[](Params &p) -> float & { return p.velocity.kp; }},
    ParamDef{21, "vel.ki",             0.0f,  10.0f,  +[](Params &p) -> float & { return p.velocity.ki; }},
    ParamDef{22, "vel.kd",             0.0f,  10.0f,  +[](Params &p) -> float & { return p.velocity.kd; }},
    ParamDef{23, "vel.i_limit",        0.0f,  0.5f,   +[](Params &p) -> float & { return p.velocity.i_limit; }},
    ParamDef{24, "vel.out_limit",      0.0f,  0.5f,   +[](Params &p) -> float & { return p.velocity.out_limit; }},
    ParamDef{30, "yaw.kp",             0.0f,  10.0f,  +[](Params &p) -> float & { return p.yaw_kp; }},
    ParamDef{31, "yaw.ff",             0.0f,  10.0f,  +[](Params &p) -> float & { return p.yaw_ff; }},
    ParamDef{40, "limit.velocity",     0.0f,  5.0f,   +[](Params &p) -> float & { return p.max_velocity; }},
    ParamDef{41, "limit.yaw_rate",     0.0f,  20.0f,  +[](Params &p) -> float & { return p.max_yaw_rate; }},
    ParamDef{42, "limit.fault_tilt",   0.1f,  1.5f,   +[](Params &p) -> float & { return p.fault_tilt; }},
    ParamDef{43, "limit.arm_tilt",     0.01f, 0.5f,   +[](Params &p) -> float & { return p.arm_tilt; }},
    ParamDef{44, "motor.deadband",     0.0f,  0.5f,   +[](Params &p) -> float & { return p.motor_deadband; }},
};
// clang-format on

constexpr const ParamDef *find_param(std::uint16_t id) {
    for (const auto &def : kParamTable) {
        if (def.id == id) {
            return &def;
        }
    }
    return nullptr;
}

constexpr const ParamDef *find_param(std::string_view name) {
    for (const auto &def : kParamTable) {
        if (def.name == name) {
            return &def;
        }
    }
    return nullptr;
}

inline std::expected<float, std::error_code> get_param(const Params &params, std::uint16_t id) {
    const auto *def = find_param(id);
    if (def == nullptr) {
        return std::unexpected(make_error_code(Errc::UnknownParam));
    }
    auto copy = params;
    return def->ref(copy);
}

inline std::expected<void, std::error_code> set_param(Params &params, std::uint16_t id, float value) {
    const auto *def = find_param(id);
    if (def == nullptr) {
        return std::unexpected(make_error_code(Errc::UnknownParam));
    }
    if (!(value >= def->min && value <= def->max)) { // also rejects NaN
        return std::unexpected(make_error_code(Errc::OutOfRange));
    }
    def->ref(params) = value;
    return {};
}

} // namespace balancer
