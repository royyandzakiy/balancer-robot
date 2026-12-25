// core/common/seqlock.hpp — single-writer, many-reader snapshot of a small trivially copyable value
#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace balancer {

// Readers never block the writer: the control loop reads setpoints and params with it, and a
// reader that overlaps a write just retries. Writers must be serialised by the caller (one thread,
// or a mutex around write()). The byte copy races with the writer by design; the sequence check
// throws away any torn copy.
template <typename T>
class Seqlock {
    static_assert(std::is_trivially_copyable_v<T>);

    std::atomic<std::uint32_t> m_seq{0};
    T m_value{};

  public:
    Seqlock() = default;
    explicit Seqlock(const T &initial) : m_value(initial) {}

    void write(const T &value) {
        const auto seq = m_seq.load(std::memory_order_relaxed);
        m_seq.store(seq + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        std::memcpy(static_cast<void *>(&m_value), &value, sizeof(T));
        m_seq.store(seq + 2, std::memory_order_release);
    }

    T read() const {
        T out;
        for (;;) {
            const auto before = m_seq.load(std::memory_order_acquire);
            std::memcpy(static_cast<void *>(&out), &m_value, sizeof(T));
            std::atomic_thread_fence(std::memory_order_acquire);
            const auto after = m_seq.load(std::memory_order_relaxed);
            if ((before & 1U) == 0U && before == after) {
                return out;
            }
        }
    }
};

} // namespace balancer
