// PID, controllers, mixer and the runtime controller switch
#include "core/control/control_core.hpp"
#include <gtest/gtest.h>

using namespace balancer;

namespace {

TEST(Pid, ProportionalAndRateTerms) {
    Pid pid;
    const PidGains gains{.kp = 2.0f, .kd = 0.5f, .out_limit = 10.0f};
    EXPECT_FLOAT_EQ(pid.step(1.0f, 2.0f, 0.01f, gains), 3.0f);
}

TEST(Pid, IntegralIsClampedAgainstWindup) {
    Pid pid;
    const PidGains gains{.kp = 0.0f, .ki = 1.0f, .i_limit = 0.2f, .out_limit = 10.0f};
    float out = 0.0f;
    for (int i = 0; i < 1000; ++i) {
        out = pid.step(1.0f, 0.0f, 0.01f, gains);
    }
    EXPECT_FLOAT_EQ(out, 0.2f);
    // Unwinds as soon as the error flips, instead of first burning off a huge integral
    out = pid.step(-1.0f, 0.0f, 0.01f, gains);
    EXPECT_LT(out, 0.2f);
}

TEST(Pid, OutputIsClamped) {
    Pid pid;
    EXPECT_FLOAT_EQ(pid.step(100.0f, 0.0f, 0.01f, {.kp = 1.0f, .out_limit = 0.5f}), 0.5f);
    EXPECT_FLOAT_EQ(pid.step(-100.0f, 0.0f, 0.01f, {.kp = 1.0f, .out_limit = 0.5f}), -0.5f);
}

TEST(PitchPid, LeaningForwardDrivesForward) {
    PitchPid ctrl;
    const auto effort = ctrl.step({.pitch = 0.1f}, {}, 0.002f, Params{});
    EXPECT_GT(effort.drive, 0.0f);
}

TEST(CascadePid, DriftingForwardLeansBack) {
    CascadePid ctrl;
    // Upright and rolling forward: the outer loop asks for a backward lean, which the inner loop
    // gets by driving the wheels forward first (positive drive)
    const auto effort = ctrl.step({.pitch = 0.0f, .wheel_vel = 0.5f}, {}, 0.002f, Params{});
    EXPECT_GT(effort.drive, 0.0f);
}

TEST(Mixer, TurnYieldsToDrive) {
    const auto cmd = mix({.drive = 0.9f, .turn = 0.5f}, Params{});
    EXPECT_FLOAT_EQ(cmd.left, 0.8f);
    EXPECT_FLOAT_EQ(cmd.right, 1.0f);
}

TEST(Mixer, DeadbandOnlyOnNonZero) {
    Params params;
    params.motor_deadband = 0.1f;
    EXPECT_FLOAT_EQ(mix({}, params).left, 0.0f);
    EXPECT_FLOAT_EQ(mix({.drive = 0.5f}, params).left, 0.55f);
    EXPECT_FLOAT_EQ(mix({.drive = -1.0f}, params).right, -1.0f);
}

TEST(ControllerSet, NamesAndIndicesMatch) {
    for (std::size_t i = 0; i < kControllerCount; ++i) {
        EXPECT_EQ(controller_index(kControllerNames[i]), i);
        EXPECT_EQ(make_controller(i)->index(), i);
    }
    EXPECT_FALSE(controller_index("nope").has_value());
    EXPECT_FALSE(make_controller(kControllerCount).has_value());
}

TEST(ControlCore, DisabledHoldsMotorsOffButStillEstimates) {
    ControlCore core;
    const ImuSample tilted{.accel = {-kGravity * 0.2f, 0.0f, kGravity}};
    const auto result = core.step(tilted, {}, {}, false, 0.002f, Params{});
    EXPECT_GT(result.state.pitch, 0.15f);
    EXPECT_EQ(result.command.left, 0.0f);
}

TEST(ControlCore, ClampsSetpointToLimits) {
    ControlCore core;
    Params params;
    params.max_velocity = 0.5f;
    const auto result =
        core.step({.accel = {0, 0, kGravity}}, {}, {.velocity = 3.0f, .yaw_rate = -50.0f}, true, 0.002f, params);
    EXPECT_FLOAT_EQ(result.setpoint.velocity, 0.5f);
    EXPECT_FLOAT_EQ(result.setpoint.yaw_rate, -params.max_yaw_rate);
}

TEST(ControlCore, SelectControllerRejectsUnknownIndex) {
    ControlCore core;
    EXPECT_TRUE(core.select_controller(1));
    EXPECT_EQ(core.controller_index(), 1U);
    EXPECT_FALSE(core.select_controller(99));
    EXPECT_EQ(core.controller_index(), 1U);
}

} // namespace
