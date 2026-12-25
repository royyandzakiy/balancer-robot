// commands/commands.hpp — everything the shell, BLE and (later) the gamepad can ask of the robot
#pragma once
#include "core/protocol/messages.hpp"
#include "core/types.hpp"
#include <cstddef>
#include <cstdint>
#include <expected>
#include <system_error>

namespace balancer::commands {

using Result = std::expected<void, std::error_code>;

Result arm();
Result disarm();
Result set_mode(std::uint8_t mode);
Result drive(const Setpoint &setpoint, protocol::Source source);

// Not while balancing; takes effect at the next control step
Result select_controller(std::size_t index);

std::expected<float, std::error_code> param_get(std::uint16_t id);
Result param_set(std::uint16_t id, float value);
Result param_reset(); // back to the compiled-in defaults
Result param_save();  // to flash, loaded again at boot

// stream_mask bit 0: control samples (the only stream so far). decimation in [1, 1000].
Result telemetry_config(std::uint32_t stream_mask, std::uint32_t decimation);

struct Status {
    protocol::SupervisorState state;
    protocol::Mode mode;
    std::uint8_t controller;
    protocol::Fault fault;
};
Status status();

// errno-style code for the wire and the shell
int to_errno(const std::error_code &ec);

} // namespace balancer::commands
