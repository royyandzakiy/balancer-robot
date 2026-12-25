// core/control/cascade_pid.hpp — velocity PI picks a lean angle, pitch PID holds it
#pragma once
#include "core/control/concepts.hpp"
#include "core/control/pid.hpp"
#include "core/control/pitch_pid.hpp"

namespace balancer {

// To go forward the robot has to lean forward, so the outer loop's output is a pitch reference.
// Drifting forward with a zero setpoint gives a negative velocity error, a backward lean reference,
// and the inner loop drives the wheels forward under the body to get there, which then brakes.
class CascadePid {
    Pid m_velocity;
    Pid m_pitch;

  public:
    static constexpr std::string_view kName = "cascade_pid";

    void reset() {
        m_velocity.reset();
        m_pitch.reset();
    }

    Effort step(const State &state, const Setpoint &setpoint, float dt, const Params &params) {
        const float velocity_error = setpoint.velocity - state.wheel_vel;
        const float pitch_ref = m_velocity.step(velocity_error, 0.0f, dt, params.velocity);
        const float error = state.pitch - params.pitch_trim - pitch_ref;
        return Effort{
            .drive = m_pitch.step(error, state.pitch_rate, dt, params.pitch),
            .turn = yaw_effort(state, setpoint, params),
        };
    }
};

static_assert(ControllerConcept<CascadePid>);

} // namespace balancer
