// Complementary filter: pitch from gyro + accelerometer, wheel motion from encoders
#include "core/estimation/complementary.hpp"
#include "core/plant/wip_model.hpp"
#include <cmath>
#include <gtest/gtest.h>

using namespace balancer;

namespace {

ImuSample level_imu(float pitch, float rate = 0.0f) {
    return ImuSample{
        .accel = {-kGravity * std::sin(pitch), 0.0f, kGravity * std::cos(pitch)}, .gyro = {0.0f, rate, 0.0f}};
}

TEST(Complementary, StartsFromTheAccelerometerAngle) {
    Complementary est;
    const auto state = est.update(level_imu(0.3f), {}, 0.002f, Params{});
    EXPECT_NEAR(state.pitch, 0.3f, 1e-5f);
}

TEST(Complementary, IntegratesGyroOnShortTimescales) {
    Complementary est;
    Params params;
    params.est_tau = 1000.0f; // practically gyro only
    est.update(level_imu(0.0f), {}, 0.002f, params);
    State state{};
    for (int i = 0; i < 100; ++i) {
        state = est.update(level_imu(0.0f, 1.0f), {}, 0.002f, params); // accel says 0, gyro says 1 rad/s
    }
    EXPECT_NEAR(state.pitch, 0.2f, 0.01f);
}

TEST(Complementary, ConvergesToAccelAgainstGyroBias) {
    Complementary est;
    Params params; // tau 0.5 s
    State state{};
    for (int i = 0; i < 2500; ++i) {
        state = est.update(level_imu(0.1f, 0.02f), {}, 0.002f, params); // constant 0.02 rad/s bias
    }
    // Steady-state error of a complementary filter is bias * tau
    EXPECT_NEAR(state.pitch, 0.1f + 0.02f * params.est_tau, 0.002f);
}

TEST(Complementary, WheelPositionAddsPitchBackToEncoderAngle) {
    Complementary est;
    Params params;
    const float r = params.wheel_radius;
    const auto state = est.update(level_imu(0.05f), {.left = 2.0f, .right = 2.0f, .valid = true}, 0.002f, params);
    EXPECT_NEAR(state.wheel_pos, r * (2.0f + 0.05f), 1e-5f);
}

TEST(Complementary, WheelVelocityFollowsTheRollingPlant) {
    WipModel plant;
    Complementary est;
    Params params;
    plant.set_state({.x_dot = 0.4f});
    State state{};
    for (int i = 0; i < 200; ++i) {
        plant.step(0.002f);
        state = est.update(plant.imu(), plant.wheels(), 0.002f, params);
    }
    EXPECT_NEAR(state.wheel_vel, plant.state().x_dot, 0.02f);
}

TEST(Complementary, NoEncodersMeansNoWheelMotion) {
    Complementary est;
    State state{};
    for (int i = 0; i < 10; ++i) {
        state = est.update(level_imu(0.0f), {.left = 5.0f, .valid = false}, 0.002f, Params{});
    }
    EXPECT_FLOAT_EQ(state.wheel_pos, 0.0f);
    EXPECT_FLOAT_EQ(state.wheel_vel, 0.0f);
}

} // namespace
