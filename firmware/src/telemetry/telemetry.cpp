// telemetry/telemetry.cpp — telemetry thread
#include "telemetry/telemetry.hpp"
#include "core/common/seqlock.hpp"
#include "rt/shared.hpp"
#include "supervisor/supervisor.hpp"
#include <array>
#include <atomic>
#include <span>
#include <zephyr/kernel.h>

#ifdef CONFIG_BALANCER_BLE
#include "comms/ble_gatt.h"
#endif

namespace balancer::telemetry {

namespace {

constexpr std::size_t kMaxPayload = 244; // MTU 247 - ATT header
constexpr std::size_t kMaxBatch = protocol::max_samples_per_frame(kMaxPayload);

K_THREAD_STACK_DEFINE(g_stack, CONFIG_BALANCER_TELEMETRY_STACK_SIZE);
struct k_thread g_thread;

std::atomic<std::uint32_t> g_stream_mask{1};
std::atomic<std::uint32_t> g_decimation{CONFIG_BALANCER_TELEMETRY_DECIMATION};
std::atomic<std::uint32_t> g_frames_sent{0};
std::atomic<std::uint32_t> g_frames_failed{0};
Seqlock<protocol::TelemetrySample> g_latest;

// Frame payload the current BLE link takes, 0 when nobody is subscribed
std::size_t payload_size() {
#ifdef CONFIG_BALANCER_BLE
    return std::min<std::size_t>(balancer_ble_telemetry_payload(), kMaxPayload);
#else
    return 0;
#endif
}

void send(std::span<const protocol::TelemetrySample> batch, std::uint16_t &seq) {
    std::array<std::uint8_t, kMaxPayload> buffer{};
    const auto size = protocol::encode_frame(batch, seq++, buffer);
    if (!size) {
        g_frames_failed.fetch_add(1);
        return;
    }
#ifdef CONFIG_BALANCER_BLE
    const bool ok = balancer_ble_send_telemetry(buffer.data(), static_cast<std::uint16_t>(*size)) == 0;
#else
    const bool ok = false;
#endif
    (ok ? g_frames_sent : g_frames_failed).fetch_add(1);
}

void run(void * /*p1*/, void * /*p2*/, void * /*p3*/) {
    auto &ring = rt::shared().telemetry;
    std::array<protocol::TelemetrySample, kMaxBatch> batch{};
    std::size_t count = 0;
    std::uint32_t skip = 0;
    std::uint16_t seq = 0;

    for (;;) {
        k_msleep(CONFIG_BALANCER_TELEMETRY_PERIOD_MS);
        const std::size_t payload = (g_stream_mask.load() & 1U) != 0 ? payload_size() : 0;
        const std::size_t per_frame = std::min(kMaxBatch, protocol::max_samples_per_frame(payload));
        const std::uint32_t decimation = g_decimation.load();
        const auto state = static_cast<std::uint8_t>(supervisor::state());

        while (auto sample = ring.pop()) {
            sample->state = state;
            g_latest.write(*sample);
            if (per_frame == 0 || ++skip < decimation) {
                continue;
            }
            skip = 0;
            batch[count++] = *sample;
            if (count == per_frame) {
                send(std::span(batch).first(count), seq);
                count = 0;
            }
        }
        if (count > 0 && per_frame > 0) {
            send(std::span(batch).first(count), seq);
        }
        count = 0;
    }
}

} // namespace

void start() {
    k_thread_create(&g_thread, g_stack, K_THREAD_STACK_SIZEOF(g_stack), run, nullptr, nullptr, nullptr,
        CONFIG_BALANCER_TELEMETRY_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&g_thread, "telemetry");
}

void configure(std::uint32_t stream_mask, std::uint32_t decimation) {
    g_stream_mask.store(stream_mask);
    g_decimation.store(decimation);
}

Stats stats() {
    return Stats{
        .stream_mask = g_stream_mask.load(),
        .decimation = g_decimation.load(),
        .frames_sent = g_frames_sent.load(),
        .frames_failed = g_frames_failed.load(),
        .ring_dropped = static_cast<std::uint32_t>(rt::shared().telemetry.dropped()),
    };
}

protocol::TelemetrySample latest() {
    return g_latest.read();
}

} // namespace balancer::telemetry
