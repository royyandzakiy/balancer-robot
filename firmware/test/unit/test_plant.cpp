// The simulated plant behaves like an inverted pendulum on wheels
#include "core/plant/wip_model.hpp"
#include <cmath>
#include <gtest/gtest.h>

using namespace balancer;

namespace {

void run(WipModel &plant, float seconds, float dt = 0.0005f) {
    const int steps = static_cast<int>(std::lround(seconds / dt));
    for (int i = 0; i < steps; ++i) {
        plant.step(dt);
    }
}

TEST(Plant, UprightIsAnEquilibrium) {
    WipModel plant;
    run(plant, 1.0f);
    EXPECT_FLOAT_EQ(plant.state().theta, 0.0f);
    EXPECT_FLOAT_EQ(plant.state().x, 0.0f);
}

TEST(Plant, FallsTowardsTheLeanAndRestsOnTheGround) {
    WipModel plant;
    plant.set_state({.theta = 0.02f});
    run(plant, 2.0f);
    EXPECT_FLOAT_EQ(plant.state().theta, plant.params().max_tilt);

    plant.set_state({.theta = -0.02f});
    run(plant, 2.0f);
    EXPECT_FLOAT_EQ(plant.state().theta, -plant.params().max_tilt);
}

TEST(Plant, ForwardCommandDrivesForwardAndPitchesBack) {
    WipModel plant;
    plant.set_command({.left = 0.5f, .right = 0.5f});
    run(plant, 0.05f);
    EXPECT_GT(plant.state().x_dot, 0.0f);
    EXPECT_LT(plant.state().theta, 0.0f);
}

TEST(Plant, DifferentialCommandTurnsLeftWhenRightWheelLeads) {
    WipModel plant;
    plant.set_command({.left = -0.3f, .right = 0.3f});
    run(plant, 0.2f);
    EXPECT_GT(plant.state().psi_dot, 0.0f);
    EXPECT_NEAR(plant.state().x_dot, 0.0f, 1e-4f);
}

TEST(Plant, ImuSeesGravityAndRates) {
    WipModel plant;
    plant.set_state({.theta = 0.2f, .theta_dot = 0.5f, .psi_dot = -0.1f});
    const auto imu = plant.imu();
    EXPECT_NEAR(std::atan2(-imu.accel[0], imu.accel[2]), 0.2f, 1e-5f);
    EXPECT_FLOAT_EQ(imu.gyro[1], 0.5f);
    EXPECT_FLOAT_EQ(imu.gyro[2], -0.1f);
}

TEST(Plant, EncodersReadWheelsRelativeToChassis) {
    WipModel plant;
    const float r = plant.params().wheel_radius;
    plant.set_state({.x = 0.1f, .theta = 0.05f});
    const auto wheels = plant.wheels();
    EXPECT_NEAR(wheels.left, 0.1f / r - 0.05f, 1e-5f);
    EXPECT_NEAR(wheels.right, 0.1f / r - 0.05f, 1e-5f);
}

TEST(Plant, PushAcceleratesBodyAndTipsItForward) {
    WipModel plant;
    plant.push(0.2f);
    EXPECT_GT(plant.state().theta_dot, 0.0f);
}

TEST(ImuNoise, IsDeterministicAndRoughlyCalibrated) {
    ImuNoise a(42);
    ImuNoise b(42);
    for (int i = 0; i < 10; ++i) {
        EXPECT_FLOAT_EQ(a.gaussian(1.0f), b.gaussian(1.0f));
    }

    ImuNoise n(7);
    double sum = 0.0;
    double sum_sq = 0.0;
    constexpr int kSamples = 20000;
    for (int i = 0; i < kSamples; ++i) {
        const double v = n.gaussian(2.0f);
        sum += v;
        sum_sq += v * v;
    }
    const double mean = sum / kSamples;
    EXPECT_NEAR(mean, 0.0, 0.05);
    EXPECT_NEAR(std::sqrt(sum_sq / kSamples - mean * mean), 2.0, 0.1);
}

} // namespace
