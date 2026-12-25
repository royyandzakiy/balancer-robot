// core/protocol/messages.hpp — ids shared with the companion app and tools (protocol/README.md)
#pragma once
#include <cstdint>
#include <string_view>

namespace balancer::protocol {

// Bumped on any incompatible change to commands, responses or the telemetry frame
inline constexpr std::uint32_t kVersion = 1;

// Commands are CBOR arrays [id, args...]; responses are [id, status, results...]
enum class CommandId : std::uint8_t {
    Hello = 1,            // [] -> [protocol_version, firmware_version]
    Arm = 2,              // []
    Disarm = 3,           // []
    SetMode = 4,          // [mode]
    Drive = 5,            // [velocity m/s, yaw_rate rad/s]
    SelectController = 6, // [index]
    ParamGet = 7,         // [id] -> [id, value]
    ParamSet = 8,         // [id, value]
    ParamSave = 9,        // []
    ParamList = 10,       // [] -> one response per param: [id, value, min, max, name]
    TelemetryConfig = 11, // [stream_mask, decimation]
    Status = 12,          // [] -> [state, mode, controller, fault]
};

// Who may set the motion setpoint. The supervisor ignores setpoints from any other source.
enum class Mode : std::uint8_t {
    Tuning = 0,        // shell or app (bench work, tests)
    TeleopApp = 1,     // the companion app over BLE
    TeleopGamepad = 2, // the Xbox controller (plan phase 7)
};
inline constexpr std::uint8_t kModeCount = 3;

enum class Source : std::uint8_t {
    Shell = 0,
    Ble = 1,
    Gamepad = 2,
};

enum class SupervisorState : std::uint8_t {
    Calibrating = 0,
    Idle = 1,
    Armed = 2,
    Balancing = 3,
    Fault = 4,
};

enum class Fault : std::uint8_t {
    None = 0,
    Tilt = 1,
    SensorFailure = 2,
};

constexpr std::string_view to_string(Mode mode) {
    switch (mode) {
    case Mode::Tuning:
        return "tuning";
    case Mode::TeleopApp:
        return "app";
    case Mode::TeleopGamepad:
        return "gamepad";
    }
    return "?";
}

constexpr std::string_view to_string(SupervisorState state) {
    switch (state) {
    case SupervisorState::Calibrating:
        return "calibrating";
    case SupervisorState::Idle:
        return "idle";
    case SupervisorState::Armed:
        return "armed";
    case SupervisorState::Balancing:
        return "balancing";
    case SupervisorState::Fault:
        return "fault";
    }
    return "?";
}

constexpr std::string_view to_string(Fault fault) {
    switch (fault) {
    case Fault::None:
        return "none";
    case Fault::Tilt:
        return "tilt";
    case Fault::SensorFailure:
        return "sensor";
    }
    return "?";
}

constexpr bool may_set_setpoint(Mode mode, Source source) {
    switch (mode) {
    case Mode::Tuning:
        return source == Source::Shell || source == Source::Ble;
    case Mode::TeleopApp:
        return source == Source::Ble;
    case Mode::TeleopGamepad:
        return source == Source::Gamepad;
    }
    return false;
}

} // namespace balancer::protocol
