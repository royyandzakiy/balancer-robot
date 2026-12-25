// core/common/spsc_ring.hpp — lock-free single-producer single-consumer ring (control loop -> telemetry)
#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <optional>

namespace balancer {

// N must be a power of two. push() never blocks: when the consumer falls behind, the newest sample
// is dropped and counted, so the control loop's timing never depends on telemetry.
template <typename T, std::size_t N>
class SpscRing {
    static_assert(N >= 2 && (N & (N - 1)) == 0, "N must be a power of two");

    std::array<T, N> m_buffer{};
    std::atomic<std::size_t> m_head{0}; // written by the producer
    std::atomic<std::size_t> m_tail{0}; // written by the consumer
    std::atomic<std::size_t> m_dropped{0};

  public:
    bool push(const T &value) {
        const auto head = m_head.load(std::memory_order_relaxed);
        if (head - m_tail.load(std::memory_order_acquire) == N) {
            m_dropped.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        m_buffer[head & (N - 1)] = value;
        m_head.store(head + 1, std::memory_order_release);
        return true;
    }

    std::optional<T> pop() {
        const auto tail = m_tail.load(std::memory_order_relaxed);
        if (tail == m_head.load(std::memory_order_acquire)) {
            return std::nullopt;
        }
        T value = m_buffer[tail & (N - 1)];
        m_tail.store(tail + 1, std::memory_order_release);
        return value;
    }

    std::size_t size() const { return m_head.load(std::memory_order_acquire) - m_tail.load(std::memory_order_acquire); }
    std::size_t dropped() const { return m_dropped.load(std::memory_order_relaxed); }
    static constexpr std::size_t capacity() { return N; }
};

} // namespace balancer
