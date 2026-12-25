// Seqlock and SPSC ring, including a two-thread stress run (meaningful under the asan preset too)
#include "core/common/seqlock.hpp"
#include "core/common/spsc_ring.hpp"
#include <atomic>
#include <gtest/gtest.h>
#include <thread>

using namespace balancer;

namespace {

struct Pair {
    std::uint64_t a;
    std::uint64_t b; // always == a, so a torn read shows up
};

TEST(Seqlock, ReadsWhatWasWritten) {
    Seqlock<Pair> lock({1, 1});
    EXPECT_EQ(lock.read().a, 1U);
    lock.write({7, 7});
    EXPECT_EQ(lock.read().b, 7U);
}

TEST(Seqlock, NeverReturnsATornValue) {
    Seqlock<Pair> lock({0, 0});
    std::atomic<bool> stop{false};
    std::thread writer([&] {
        for (std::uint64_t i = 1; !stop.load(); ++i) {
            lock.write({i, i});
        }
    });
    for (int i = 0; i < 200000; ++i) {
        const auto v = lock.read();
        ASSERT_EQ(v.a, v.b);
    }
    stop = true;
    writer.join();
}

TEST(SpscRing, FifoAndDropsWhenFull) {
    SpscRing<int, 4> ring;
    for (int i = 0; i < 4; ++i) {
        EXPECT_TRUE(ring.push(i));
    }
    EXPECT_FALSE(ring.push(99));
    EXPECT_EQ(ring.dropped(), 1U);
    for (int i = 0; i < 4; ++i) {
        EXPECT_EQ(ring.pop(), i);
    }
    EXPECT_FALSE(ring.pop().has_value());
}

TEST(SpscRing, KeepsOrderAcrossThreads) {
    SpscRing<std::uint32_t, 64> ring;
    constexpr std::uint32_t kCount = 100000;
    std::thread producer([&] {
        for (std::uint32_t i = 0; i < kCount;) {
            if (ring.push(i)) {
                ++i;
            }
        }
    });
    std::uint32_t expected = 0;
    while (expected < kCount) {
        if (auto v = ring.pop()) {
            ASSERT_EQ(*v, expected);
            ++expected;
        }
    }
    producer.join();
}

} // namespace
