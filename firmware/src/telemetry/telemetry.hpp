// telemetry/telemetry.hpp — drains the control loop's ring, decimates, batches into BLE frames
#pragma once
#include "core/protocol/telemetry.hpp"
#include <cstdint>

namespace balancer::telemetry {

void start();

void configure(std::uint32_t stream_mask, std::uint32_t decimation);

struct Stats {
    std::uint32_t stream_mask;
    std::uint32_t decimation;
    std::uint32_t frames_sent;
    std::uint32_t frames_failed;
    std::uint32_t ring_dropped; // control samples lost because this thread fell behind
};
Stats stats();

// The newest control sample, whether or not anything is subscribed
protocol::TelemetrySample latest();

} // namespace balancer::telemetry
