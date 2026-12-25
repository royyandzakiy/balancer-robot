// core/control/control_core.hpp — one control step: estimate, control, mix; what the loop and the tests run
#pragma once
#include "core/common/math.hpp"
#include "core/control/controller_set.hpp"
#include "core/control/mixer.hpp"
#include "core/estimation/estimator_set.hpp"
#include <cstddef>
#include <utility>

namespace balancer {

struct StepResult {
    State state;
    Setpoint setpoint; // after clamping to the limits
    MotorCommand command;
};

class ControlCore {
    EstimatorSet m_estimator{};
    ControllerSet m_controller{};
    bool m_was_enabled = false;

  public:
    // Takes effect at the next step and resets the new controller (bumpless start)
    bool select_controller(std::size_t index) {
        auto next = make_controller(index);
        if (!next) {
            return false;
        }
        m_controller = std::move(*next);
        m_was_enabled = false;
        return true;
    }

    std::size_t controller_index() const { return m_controller.index(); }

    void reset_estimator() {
        std::visit([](auto &est) { est.reset(); }, m_estimator);
    }

    // enabled = false keeps estimating but holds the motors off and the controller reset
    StepResult step(const ImuSample &imu,
        const WheelSample &wheels,
        const Setpoint &requested,
        bool enabled,
        float dt,
        const Params &params) {
        StepResult out{};
        out.state = std::visit([&](auto &est) { return est.update(imu, wheels, dt, params); }, m_estimator);
        out.setpoint = Setpoint{
            .velocity = clampf(requested.velocity, -params.max_velocity, params.max_velocity),
            .yaw_rate = clampf(requested.yaw_rate, -params.max_yaw_rate, params.max_yaw_rate),
        };

        if (!enabled) {
            m_was_enabled = false;
            return out;
        }
        if (!m_was_enabled) {
            std::visit([](auto &ctrl) { ctrl.reset(); }, m_controller);
            m_was_enabled = true;
        }
        const Effort effort =
            std::visit([&](auto &ctrl) { return ctrl.step(out.state, out.setpoint, dt, params); }, m_controller);
        out.command = mix(effort, params);
        return out;
    }
};

} // namespace balancer
