// core/estimation/complementary.hpp — pitch from gyro + accelerometer, wheel motion from encoders
#pragma once
#include "core/common/math.hpp"
#include "core/estimation/concepts.hpp"
#include <cmath>

namespace balancer {

class Complementary {
    float m_pitch = 0.0f;
    float m_wheel_pos = 0.0f;
    float m_wheel_vel = 0.0f;
    bool m_initialised = false;

  public:
    static constexpr std::string_view kName = "complementary";

    void reset() { *this = Complementary{}; }

    State update(const ImuSample &imu, const WheelSample &wheels, float dt, const Params &params) {
        // Lean angle from the specific force: atan2(-f_x, f_z) is the pitch when not accelerating
        const float accel_pitch = std::atan2(-imu.accel[0], imu.accel[2]);
        const float pitch_rate = imu.gyro[1];

        if (!m_initialised) {
            m_pitch = accel_pitch;
        } else {
            const float k = lowpass_alpha(dt, params.est_tau);
            m_pitch = (1.0f - k) * (m_pitch + pitch_rate * dt) + k * accel_pitch;
        }

        // Encoders measure the wheel relative to the chassis, so the ground distance adds the pitch back
        float wheel_pos = m_wheel_pos;
        if (wheels.valid) {
            wheel_pos = params.wheel_radius * (0.5f * (wheels.left + wheels.right) + m_pitch);
        }
        if (m_initialised && dt > 0.0f) {
            const float raw_vel = (wheel_pos - m_wheel_pos) / dt;
            m_wheel_vel += lowpass_alpha(dt, params.est_wheel_vel_tau) * (raw_vel - m_wheel_vel);
        }
        m_wheel_pos = wheel_pos;
        m_initialised = true;

        return State{
            .pitch = m_pitch,
            .pitch_rate = pitch_rate,
            .wheel_pos = m_wheel_pos,
            .wheel_vel = m_wheel_vel,
            .yaw_rate = imu.gyro[2],
        };
    }
};

static_assert(EstimatorConcept<Complementary>);

} // namespace balancer
