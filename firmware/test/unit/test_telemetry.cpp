// Telemetry frame: round trip, sizes, and the golden bytes tools/test_telemetry.py checks too
#include "core/protocol/telemetry.hpp"
#include <array>
#include <cstdio>
#include <gtest/gtest.h>
#include <string>

using namespace balancer;
using namespace balancer::protocol;

namespace {

TelemetrySample golden_sample() {
    return TelemetrySample{
        .t_us = 123456,
        .pitch = 0.5f,
        .pitch_rate = -1.0f,
        .wheel_pos = 2.0f,
        .wheel_vel = 0.25f,
        .yaw_rate = -0.125f,
        .sp_velocity = 0.75f,
        .sp_yaw_rate = 1.5f,
        .cmd_left = 0.5f,
        .cmd_right = -1.0f,
        .state = 3,
        .controller = 1,
        .flags = kFlagEnabled | kFlagWheelsValid,
    };
}

std::string hex(std::span<const std::uint8_t> bytes) {
    std::string out;
    for (auto b : bytes) {
        char buf[3];
        std::snprintf(buf, sizeof(buf), "%02x", b);
        out += buf;
    }
    return out;
}

TEST(Telemetry, GoldenFrame) {
    const std::array samples{golden_sample()};
    std::array<std::uint8_t, 64> buffer{};
    const auto size = encode_frame(samples, 0x0102, buffer);
    ASSERT_TRUE(size);
    ASSERT_EQ(*size, kFrameHeaderSize + kSampleWireSize);
    // Same hex in tools/test_protocol.py: change both together, and bump kTelemetryFrameVersion
    EXPECT_EQ(hex(std::span(buffer).first(*size)), "01010201"
                                                   "40e20100"
                                                   "0000003f"
                                                   "000080bf"
                                                   "00000040"
                                                   "0000803e"
                                                   "000000be"
                                                   "0000403f"
                                                   "0000c03f"
                                                   "0040"
                                                   "0180"
                                                   "03010300");
}

TEST(Telemetry, RoundTrip) {
    std::array<TelemetrySample, 5> samples{};
    for (std::size_t i = 0; i < samples.size(); ++i) {
        samples[i] = golden_sample();
        samples[i].t_us = static_cast<std::uint32_t>(i);
    }
    std::array<std::uint8_t, 244> buffer{};
    const auto size = encode_frame(samples, 7, buffer);
    ASSERT_TRUE(size);

    std::array<TelemetrySample, 5> decoded{};
    const auto header = decode_frame(std::span(buffer).first(*size), decoded);
    ASSERT_TRUE(header);
    EXPECT_EQ(header->count, 5);
    EXPECT_EQ(header->seq, 7);
    EXPECT_EQ(decoded[4].t_us, 4U);
    EXPECT_FLOAT_EQ(decoded[4].pitch, 0.5f);
    EXPECT_NEAR(decoded[4].cmd_left, 0.5f, 1e-4f);
    EXPECT_EQ(decoded[4].flags, kFlagEnabled | kFlagWheelsValid);
}

TEST(Telemetry, FitsTheBleMtu) {
    EXPECT_EQ(max_samples_per_frame(244), 6U); // MTU 247 - 3 byte ATT header
    EXPECT_EQ(max_samples_per_frame(20), 0U);  // default MTU 23: too small, frames need MTU exchange
}

TEST(Telemetry, RejectsShortBuffers) {
    const std::array samples{golden_sample(), golden_sample()};
    std::array<std::uint8_t, 50> small{};
    EXPECT_EQ(encode_frame(samples, 0, small).error(), make_error_code(Errc::BufferTooSmall));

    std::array<TelemetrySample, 1> out{};
    EXPECT_FALSE(decode_frame(std::span(small).first(3), out));
}

} // namespace
