// core/control/pid.hpp — PID on an error signal, with the rate supplied by the caller
#pragma once
#include "core/common/math.hpp"
#include "core/params/params.hpp"

namespace balancer {

// The caller passes the error rate instead of the PID differentiating the error: for pitch that is
// the gyro rate, which is cleaner than a derivative of the estimate and avoids setpoint kicks.
class Pid {
    float m_integral = 0.0f;

  public:
    void reset() { m_integral = 0.0f; }

    float step(float error, float error_rate, float dt, const PidGains &gains) {
        if (gains.ki > 0.0f) {
            const float limit = gains.i_limit / gains.ki;
            m_integral = clampf(m_integral + error * dt, -limit, limit);
        } else {
            m_integral = 0.0f;
        }
        const float out = gains.kp * error + gains.ki * m_integral + gains.kd * error_rate;
        return clampf(out, -gains.out_limit, gains.out_limit);
    }

    float integral() const { return m_integral; }
};

} // namespace balancer
