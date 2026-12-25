// core/control/pitch_pid.hpp — balance on pitch alone; holds upright but drifts, no velocity loop
#pragma once
#include "core/control/concepts.hpp"
#include "core/control/pid.hpp"

namespace balancer {

// Yaw-rate tracking shared by the controllers: feed-forward on the setpoint plus P on the error
inline float yaw_effort(const State &state, const Setpoint &setpoint, const Params &params) {
    return params.yaw_ff * setpoint.yaw_rate + params.yaw_kp * (setpoint.yaw_rate - state.yaw_rate);
}

class PitchPid {
    Pid m_pitch;

  public:
    static constexpr std::string_view kName = "pitch_pid";

    void reset() { m_pitch.reset(); }

    Effort step(const State &state, const Setpoint &setpoint, float dt, const Params &params) {
        // Leaning forward (positive pitch) needs the wheels to drive forward (positive effort)
        const float error = state.pitch - params.pitch_trim;
        return Effort{
            .drive = m_pitch.step(error, state.pitch_rate, dt, params.pitch),
            .turn = yaw_effort(state, setpoint, params),
        };
    }
};

static_assert(ControllerConcept<PitchPid>);

} // namespace balancer
