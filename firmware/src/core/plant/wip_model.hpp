// core/plant/wip_model.hpp — wheeled inverted pendulum + DC motors, for native_sim and the host tests
#pragma once
#include "core/common/math.hpp"
#include "core/types.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace balancer {

struct WipParams {
    float body_mass = 0.9f;           // M, chassis + battery [kg]
    float com_height = 0.07f;         // l, axle to centre of mass [m]
    float body_inertia = 0.0012f;     // about the centre of mass, pitch axis [kg m^2]
    float wheel_mass = 0.05f;         // both wheels [kg]
    float wheel_radius = 0.034f;      // [m]
    float track_width = 0.15f;        // wheel to wheel [m]
    float yaw_inertia = 0.004f;       // [kg m^2]
    float yaw_damping = 0.002f;       // [N m s]
    float motor_stall_torque = 0.25f; // per motor at the wheel, after the gearbox [N m]
    float motor_free_speed = 25.0f;   // wheel speed relative to the chassis at full command [rad/s]
    float max_tilt = 1.4f;            // the chassis rests on the ground beyond this [rad]
};

struct WipState {
    float x = 0.0f;         // ground distance [m]
    float x_dot = 0.0f;     // [m/s]
    float theta = 0.0f;     // pitch, positive leaning forward [rad]
    float theta_dot = 0.0f; // [rad/s]
    float psi = 0.0f;       // yaw [rad]
    float psi_dot = 0.0f;   // [rad/s]
};

// Sagittal dynamics from the Lagrangian of a body on a wheel axle, with the motor torque tau acting
// between them (wheels +tau, body -tau):
//   (M + m_w + I_w/r^2) x'' + M l cos(th) th'' - M l sin(th) th'^2 = tau / r
//   M l cos(th) x'' + (I_b + M l^2) th'' - M g l sin(th)            = -tau
// Yaw is a damped rigid body driven by the torque difference. No wheel slip.
class WipModel {
    WipParams m_params;
    WipState m_state;
    MotorCommand m_command;
    float m_ground_accel = 0.0f; // x'' of the last step, for the accelerometer

    struct Derivative {
        float x_dot, x_ddot, theta_dot, theta_ddot, psi_dot, psi_ddot;
    };

    // Per-motor torque from a normalised command and the wheel speed relative to the chassis
    float motor_torque(float command, float wheel_rel_speed) const {
        return m_params.motor_stall_torque *
               (clampf(command, -1.0f, 1.0f) - wheel_rel_speed / m_params.motor_free_speed);
    }

    Derivative derive(const WipState &s) const {
        const auto &p = m_params;
        const float r = p.wheel_radius;
        const float half_track = 0.5f * p.track_width;
        const float rel_left = (s.x_dot - half_track * s.psi_dot) / r - s.theta_dot;
        const float rel_right = (s.x_dot + half_track * s.psi_dot) / r - s.theta_dot;
        const float tau_left = motor_torque(m_command.left, rel_left);
        const float tau_right = motor_torque(m_command.right, rel_right);
        const float tau = tau_left + tau_right;

        const float sin_t = std::sin(s.theta);
        const float cos_t = std::cos(s.theta);
        const float wheel_inertia = 0.5f * p.wheel_mass * r * r;
        const float a11 = p.body_mass + p.wheel_mass + wheel_inertia / (r * r);
        const float a12 = p.body_mass * p.com_height * cos_t;
        const float a22 = p.body_inertia + p.body_mass * p.com_height * p.com_height;
        const float b1 = tau / r + p.body_mass * p.com_height * sin_t * s.theta_dot * s.theta_dot;
        const float b2 = p.body_mass * kGravity * p.com_height * sin_t - tau;
        const float det = a11 * a22 - a12 * a12;

        const float psi_ddot = ((tau_right - tau_left) * half_track / r - p.yaw_damping * s.psi_dot) / p.yaw_inertia;
        return Derivative{
            .x_dot = s.x_dot,
            .x_ddot = (b1 * a22 - a12 * b2) / det,
            .theta_dot = s.theta_dot,
            .theta_ddot = (a11 * b2 - a12 * b1) / det,
            .psi_dot = s.psi_dot,
            .psi_ddot = psi_ddot,
        };
    }

    static WipState advance(const WipState &s, const Derivative &d, float dt) {
        return WipState{
            .x = s.x + d.x_dot * dt,
            .x_dot = s.x_dot + d.x_ddot * dt,
            .theta = s.theta + d.theta_dot * dt,
            .theta_dot = s.theta_dot + d.theta_ddot * dt,
            .psi = s.psi + d.psi_dot * dt,
            .psi_dot = s.psi_dot + d.psi_ddot * dt,
        };
    }

  public:
    constexpr explicit WipModel(const WipParams &params = {}) : m_params(params) {}

    const WipParams &params() const { return m_params; }
    const WipState &state() const { return m_state; }
    void set_state(const WipState &state) { m_state = state; }
    void set_command(const MotorCommand &command) { m_command = command; }
    const MotorCommand &command() const { return m_command; }

    // Horizontal impulse at the body's centre of mass [N s], e.g. a push from the shell or a test.
    // Its generalised impulse is (J, J l cos(th)); the mass matrix maps it to velocity changes.
    void push(float impulse) {
        const auto &p = m_params;
        const float cos_t = std::cos(m_state.theta);
        const float a11 = p.body_mass + p.wheel_mass + 0.5f * p.wheel_mass; // I_w / r^2 = m_w / 2
        const float a12 = p.body_mass * p.com_height * cos_t;
        const float a22 = p.body_inertia + p.body_mass * p.com_height * p.com_height;
        const float b1 = impulse;
        const float b2 = impulse * p.com_height * cos_t;
        const float det = a11 * a22 - a12 * a12;
        m_state.x_dot += (b1 * a22 - a12 * b2) / det;
        m_state.theta_dot += (a11 * b2 - a12 * b1) / det;
    }

    // One RK4 step. Keep dt at or below 1 ms; the body time constant is around 80 ms.
    void step(float dt) {
        const WipState s = m_state;
        const Derivative k1 = derive(s);
        const Derivative k2 = derive(advance(s, k1, 0.5f * dt));
        const Derivative k3 = derive(advance(s, k2, 0.5f * dt));
        const Derivative k4 = derive(advance(s, k3, dt));
        const auto combine = [dt](float a, float b, float c, float d) {
            return dt / 6.0f * (a + 2.0f * b + 2.0f * c + d);
        };
        m_state.x += combine(k1.x_dot, k2.x_dot, k3.x_dot, k4.x_dot);
        m_state.x_dot += combine(k1.x_ddot, k2.x_ddot, k3.x_ddot, k4.x_ddot);
        m_state.theta += combine(k1.theta_dot, k2.theta_dot, k3.theta_dot, k4.theta_dot);
        m_state.theta_dot += combine(k1.theta_ddot, k2.theta_ddot, k3.theta_ddot, k4.theta_ddot);
        m_state.psi += combine(k1.psi_dot, k2.psi_dot, k3.psi_dot, k4.psi_dot);
        m_state.psi_dot += combine(k1.psi_ddot, k2.psi_ddot, k3.psi_ddot, k4.psi_ddot);
        m_ground_accel = k1.x_ddot;

        // Fallen over: the chassis lies on the ground, the wheels can still turn
        if (std::fabs(m_state.theta) > m_params.max_tilt) {
            m_state.theta = std::copysign(m_params.max_tilt, m_state.theta);
            m_state.theta_dot = 0.0f;
        }
    }

    // Noise-free IMU at the axle: gravity plus the ground acceleration, in the body frame
    ImuSample imu() const {
        const float sin_t = std::sin(m_state.theta);
        const float cos_t = std::cos(m_state.theta);
        return ImuSample{
            .accel = {m_ground_accel * cos_t - kGravity * sin_t, 0.0f, m_ground_accel * sin_t + kGravity * cos_t},
            .gyro = {0.0f, m_state.theta_dot, m_state.psi_dot},
        };
    }

    // Wheel angles relative to the chassis, as quadrature encoders see them
    WheelSample wheels() const {
        const float half_track = 0.5f * m_params.track_width;
        const float r = m_params.wheel_radius;
        return WheelSample{
            .left = (m_state.x - half_track * m_state.psi) / r - m_state.theta,
            .right = (m_state.x + half_track * m_state.psi) / r - m_state.theta,
            .valid = true,
        };
    }
};

// Deterministic sensor noise (xorshift + sum of uniforms), so simulated runs repeat exactly
class ImuNoise {
    std::uint32_t m_state;

    float uniform() {
        m_state ^= m_state << 13U;
        m_state ^= m_state >> 17U;
        m_state ^= m_state << 5U;
        return static_cast<float>(m_state) / 4294967296.0f - 0.5f;
    }

  public:
    float accel_sigma = 0.05f;                            // [m/s^2]
    float gyro_sigma = 0.003f;                            // [rad/s]
    std::array<float, 3> gyro_bias{0.0f, 0.01f, -0.005f}; // [rad/s], removed by the boot calibration

    constexpr explicit ImuNoise(std::uint32_t seed = 0x1234567U) : m_state(seed == 0 ? 1 : seed) {}

    // Approximately normal, standard deviation sigma (sum of four uniforms has variance 1/3)
    float gaussian(float sigma) { return sigma * 1.7320508f * (uniform() + uniform() + uniform() + uniform()); }

    ImuSample apply(ImuSample sample) {
        for (std::size_t i = 0; i < 3; ++i) {
            sample.accel[i] += gaussian(accel_sigma);
            sample.gyro[i] += gyro_bias[i] + gaussian(gyro_sigma);
        }
        return sample;
    }
};

} // namespace balancer
