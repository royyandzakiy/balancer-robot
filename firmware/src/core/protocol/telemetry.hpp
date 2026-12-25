// core/protocol/telemetry.hpp — fixed little-endian telemetry frame, no codec cost per sample
#pragma once
#include "core/common/errors.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <system_error>

namespace balancer::protocol {

// One control-loop sample. Layout on the wire in protocol/README.md; tools/telemetry.py mirrors it.
struct TelemetrySample {
    std::uint32_t t_us = 0;
    float pitch = 0.0f;
    float pitch_rate = 0.0f;
    float wheel_pos = 0.0f;
    float wheel_vel = 0.0f;
    float yaw_rate = 0.0f;
    float sp_velocity = 0.0f;
    float sp_yaw_rate = 0.0f;
    float cmd_left = 0.0f;  // [-1, 1], sent as int16
    float cmd_right = 0.0f; // [-1, 1], sent as int16
    std::uint8_t state = 0;
    std::uint8_t controller = 0;
    std::uint8_t flags = 0;
};

inline constexpr std::uint8_t kFlagEnabled = 1U << 0U;
inline constexpr std::uint8_t kFlagWheelsValid = 1U << 1U;

inline constexpr std::uint8_t kTelemetryFrameVersion = 1;
inline constexpr std::size_t kFrameHeaderSize = 4; // version u8, count u8, seq u16
inline constexpr std::size_t kSampleWireSize = 40;
inline constexpr float kCommandScale = 32767.0f;

namespace detail {
template <typename T>
void put(std::uint8_t *&out, T value) {
    static_assert(std::endian::native == std::endian::little, "wire format is little-endian");
    std::memcpy(out, &value, sizeof(T));
    out += sizeof(T);
}
template <typename T>
T get(const std::uint8_t *&in) {
    T value;
    std::memcpy(&value, in, sizeof(T));
    in += sizeof(T);
    return value;
}
inline std::int16_t to_wire(float command) {
    return static_cast<std::int16_t>(std::lround(std::clamp(command, -1.0f, 1.0f) * kCommandScale));
}
} // namespace detail

constexpr std::size_t max_samples_per_frame(std::size_t payload_size) {
    return payload_size < kFrameHeaderSize
               ? 0
               : std::min<std::size_t>(255, (payload_size - kFrameHeaderSize) / kSampleWireSize);
}

// Returns the number of bytes written
inline std::expected<std::size_t, std::error_code> encode_frame(
    std::span<const TelemetrySample> samples, std::uint16_t seq, std::span<std::uint8_t> out) {
    if (samples.size() > 255 || out.size() < kFrameHeaderSize + samples.size() * kSampleWireSize) {
        return std::unexpected(make_error_code(Errc::BufferTooSmall));
    }
    std::uint8_t *p = out.data();
    detail::put(p, kTelemetryFrameVersion);
    detail::put(p, static_cast<std::uint8_t>(samples.size()));
    detail::put(p, seq);
    for (const auto &s : samples) {
        detail::put(p, s.t_us);
        detail::put(p, s.pitch);
        detail::put(p, s.pitch_rate);
        detail::put(p, s.wheel_pos);
        detail::put(p, s.wheel_vel);
        detail::put(p, s.yaw_rate);
        detail::put(p, s.sp_velocity);
        detail::put(p, s.sp_yaw_rate);
        detail::put(p, detail::to_wire(s.cmd_left));
        detail::put(p, detail::to_wire(s.cmd_right));
        detail::put(p, s.state);
        detail::put(p, s.controller);
        detail::put(p, s.flags);
        detail::put(p, std::uint8_t{0}); // reserved
    }
    return static_cast<std::size_t>(p - out.data());
}

struct FrameHeader {
    std::uint8_t version;
    std::uint8_t count;
    std::uint16_t seq;
};

// For tests and host tools. Fills out[0..count) and returns the header.
inline std::expected<FrameHeader, std::error_code> decode_frame(
    std::span<const std::uint8_t> in, std::span<TelemetrySample> out) {
    if (in.size() < kFrameHeaderSize) {
        return std::unexpected(make_error_code(Errc::DecodeFailed));
    }
    const std::uint8_t *p = in.data();
    FrameHeader header{};
    header.version = detail::get<std::uint8_t>(p);
    header.count = detail::get<std::uint8_t>(p);
    header.seq = detail::get<std::uint16_t>(p);
    if (header.version != kTelemetryFrameVersion || in.size() < kFrameHeaderSize + header.count * kSampleWireSize ||
        out.size() < header.count) {
        return std::unexpected(make_error_code(Errc::DecodeFailed));
    }
    for (std::size_t i = 0; i < header.count; ++i) {
        auto &s = out[i];
        s.t_us = detail::get<std::uint32_t>(p);
        s.pitch = detail::get<float>(p);
        s.pitch_rate = detail::get<float>(p);
        s.wheel_pos = detail::get<float>(p);
        s.wheel_vel = detail::get<float>(p);
        s.yaw_rate = detail::get<float>(p);
        s.sp_velocity = detail::get<float>(p);
        s.sp_yaw_rate = detail::get<float>(p);
        s.cmd_left = static_cast<float>(detail::get<std::int16_t>(p)) / kCommandScale;
        s.cmd_right = static_cast<float>(detail::get<std::int16_t>(p)) / kCommandScale;
        s.state = detail::get<std::uint8_t>(p);
        s.controller = detail::get<std::uint8_t>(p);
        s.flags = detail::get<std::uint8_t>(p);
        p += 1; // reserved
    }
    return header;
}

} // namespace balancer::protocol
