// rt/shared.hpp — state shared between the control loop and the slower threads, lock-free on the loop side
#pragma once
#include "core/common/seqlock.hpp"
#include "core/common/spsc_ring.hpp"
#include "core/params/params.hpp"
#include "core/protocol/telemetry.hpp"
#include "core/types.hpp"
#include <atomic>
#include <cstdint>

namespace balancer::rt {

struct LoopStats {
    std::uint32_t iterations = 0;
    std::uint32_t overruns = 0; // steps that started more than 1.5 periods after the previous one
    std::uint32_t sensor_errors = 0;
    std::uint32_t period_us = 0; // last
    std::uint32_t period_us_max = 0;
    std::uint32_t exec_us = 0; // last step's execution time
    std::uint32_t exec_us_max = 0;
    float exec_us_avg = 0.0f; // exponential average
};

struct Snapshot {
    std::uint32_t t_us = 0;
    State state;
    Setpoint setpoint;
    MotorCommand command;
    LoopStats stats;
    bool enabled = false;
    bool wheels_valid = false;
};

inline constexpr std::uint8_t kNoRequest = 0xff;

// One writer per field, noted next to it. Readers never block the control loop.
struct Shared {
    Seqlock<Params> params;                                   // commands (under their mutex), settings at boot
    Seqlock<Setpoint> setpoint;                               // supervisor
    Seqlock<Snapshot> snapshot;                               // control loop
    std::atomic<bool> enable{false};                          // supervisor: run the controller and the motors
    std::atomic<std::uint8_t> controller_request{kNoRequest}; // commands, consumed by the loop
    std::atomic<std::uint8_t> controller_active{0};           // control loop
    std::atomic<bool> calibrated{false};                      // control loop, after the boot gyro calibration
    std::atomic<bool> sensor_fault{false};                    // control loop, IMU stopped answering
    SpscRing<protocol::TelemetrySample, CONFIG_BALANCER_TELEMETRY_RING_SIZE> telemetry; // control loop -> telemetry
};

Shared &shared();

std::uint32_t now_us();

} // namespace balancer::rt
