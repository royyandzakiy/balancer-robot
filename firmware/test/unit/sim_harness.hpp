// test/unit/sim_harness.hpp — plant + ControlCore at the firmware's rates, for closed-loop tests
#pragma once
#include "core/control/control_core.hpp"
#include "core/plant/wip_model.hpp"
#include <cmath>
#include <functional>

namespace balancer::test {

// Same structure as the firmware loop on native_sim: 500 Hz control, plant integrated at 2 kHz
// with the command held in between (zero-order hold), noisy IMU without bias.
struct SimHarness {
    static constexpr float kControlDt = 0.002f;
    static constexpr int kSubsteps = 4;

    WipModel plant;
    ImuNoise noise;
    ControlCore core;
    Params params;
    Setpoint setpoint;
    bool enabled = true;
    StepResult last{};
    float time = 0.0f;

    SimHarness() { noise.gyro_bias = {0.0f, 0.0f, 0.0f}; }

    void tilt(float pitch) {
        auto s = plant.state();
        s.theta = pitch;
        plant.set_state(s);
    }

    // Runs for `seconds`; check() is called after every control step and may stop the run early
    void run(float seconds, const std::function<void(const SimHarness &)> &check = {}) {
        const int steps = static_cast<int>(std::lround(seconds / kControlDt));
        for (int i = 0; i < steps; ++i) {
            last = core.step(noise.apply(plant.imu()), plant.wheels(), setpoint, enabled, kControlDt, params);
            plant.set_command(enabled ? last.command : MotorCommand{});
            for (int k = 0; k < kSubsteps; ++k) {
                plant.step(kControlDt / kSubsteps);
            }
            time += kControlDt;
            if (check) {
                check(*this);
            }
        }
    }

    // Largest |pitch| seen over the run
    float run_max_pitch(float seconds) {
        float max_pitch = 0.0f;
        run(seconds, [&](const SimHarness &h) { max_pitch = std::max(max_pitch, std::fabs(h.plant.state().theta)); });
        return max_pitch;
    }
};

} // namespace balancer::test
