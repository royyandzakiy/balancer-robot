// Closed loop on the host: the default gains must balance the simulated robot
#include "sim_harness.hpp"
#include <gtest/gtest.h>

using balancer::controller_index;
using balancer::test::SimHarness;

namespace {

TEST(ClosedLoop, CascadeRecoversFromInitialTiltAndHoldsStill) {
    SimHarness sim;
    sim.tilt(0.1f);
    sim.run(4.0f);

    EXPECT_LT(std::fabs(sim.plant.state().theta), 0.03f);
    EXPECT_LT(std::fabs(sim.plant.state().x_dot), 0.05f);
    EXPECT_LT(std::fabs(sim.plant.state().x), 0.5f);
}

TEST(ClosedLoop, CascadeRejectsAPush) {
    SimHarness sim;
    sim.run(2.0f);
    sim.plant.push(0.3f);
    const float max_pitch = sim.run_max_pitch(4.0f);

    EXPECT_LT(max_pitch, 0.4f) << "fell further than expected";
    EXPECT_LT(std::fabs(sim.plant.state().theta), 0.03f);
    EXPECT_LT(std::fabs(sim.plant.state().x_dot), 0.05f);
}

TEST(ClosedLoop, CascadeTracksVelocityAndYawRate) {
    SimHarness sim;
    sim.run(1.0f);
    sim.setpoint = {.velocity = 0.3f, .yaw_rate = 1.0f};
    sim.run(5.0f);

    EXPECT_NEAR(sim.plant.state().x_dot, 0.3f, 0.08f);
    EXPECT_NEAR(sim.plant.state().psi_dot, 1.0f, 0.25f);
    EXPECT_LT(std::fabs(sim.plant.state().theta), 0.15f);
}

TEST(ClosedLoop, PitchPidHoldsUpright) {
    SimHarness sim;
    ASSERT_TRUE(sim.core.select_controller(*controller_index("pitch_pid")));
    sim.tilt(0.05f);
    const float max_pitch = sim.run_max_pitch(3.0f);

    EXPECT_LT(max_pitch, 0.1f);
}

TEST(ClosedLoop, DisabledLetsItFall) {
    SimHarness sim;
    sim.enabled = false;
    sim.tilt(0.05f);
    sim.run(2.0f);

    EXPECT_GT(std::fabs(sim.plant.state().theta), 1.0f);
    EXPECT_EQ(sim.last.command.left, 0.0f);
    EXPECT_EQ(sim.last.command.right, 0.0f);
}

} // namespace
