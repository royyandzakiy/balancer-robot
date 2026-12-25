// rt/control_loop.cpp — the real-time thread. Nothing in the loop logs, allocates or takes a lock.
#include "rt/control_loop.hpp"
#include "actuation/drive.hpp"
#include "core/control/control_core.hpp"
#include "rt/shared.hpp"
#include "sensing/imu.hpp"
#include "sensing/wheels.hpp"
#include <algorithm>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(balancer, CONFIG_BALANCER_LOG_LEVEL);

namespace balancer::rt {

namespace {

constexpr std::uint32_t kNominalUs = CONFIG_BALANCER_CONTROL_PERIOD_US;
constexpr int kMaxConsecutiveSensorErrors = 5;

K_THREAD_STACK_DEFINE(g_stack, CONFIG_BALANCER_CONTROL_STACK_SIZE);
struct k_thread g_thread;
K_SEM_DEFINE(g_tick, 0, 1);
struct k_timer g_pace_timer;
bool g_paced_by_imu = false;

void on_pace_timer(struct k_timer * /*timer*/) {
    k_sem_give(&g_tick);
}

// Gyro bias from the first samples after boot; the robot has to be still
class GyroCalibration {
    std::array<float, 3> m_sum{};
    std::array<float, 3> m_bias{};
    std::uint32_t m_count = 0;

  public:
    // Returns true once done
    bool add(const ImuSample &sample) {
        if (m_count >= CONFIG_BALANCER_CALIBRATION_SAMPLES) {
            return true;
        }
        for (std::size_t i = 0; i < 3; ++i) {
            m_sum[i] += sample.gyro[i];
        }
        if (++m_count == CONFIG_BALANCER_CALIBRATION_SAMPLES) {
            for (std::size_t i = 0; i < 3; ++i) {
                m_bias[i] = m_sum[i] / static_cast<float>(m_count);
            }
            return true;
        }
        return false;
    }

    void remove_bias(ImuSample &sample) const {
        for (std::size_t i = 0; i < 3; ++i) {
            sample.gyro[i] -= m_bias[i];
        }
    }
};

void update_stats(LoopStats &stats, std::uint32_t period_us, std::uint32_t exec_us) {
    if (stats.iterations > 0) {
        stats.period_us = period_us;
        stats.period_us_max = std::max(stats.period_us_max, period_us);
        if (period_us > kNominalUs * 3 / 2) {
            ++stats.overruns;
        }
    }
    stats.exec_us = exec_us;
    stats.exec_us_max = std::max(stats.exec_us_max, exec_us);
    stats.exec_us_avg += 0.01f * (static_cast<float>(exec_us) - stats.exec_us_avg);
    ++stats.iterations;
}

protocol::TelemetrySample to_telemetry(std::uint32_t t_us,
    const StepResult &result,
    const MotorCommand &applied,
    std::uint8_t controller,
    bool enabled,
    bool wheels_valid) {
    return protocol::TelemetrySample{
        .t_us = t_us,
        .pitch = result.state.pitch,
        .pitch_rate = result.state.pitch_rate,
        .wheel_pos = result.state.wheel_pos,
        .wheel_vel = result.state.wheel_vel,
        .yaw_rate = result.state.yaw_rate,
        .sp_velocity = result.setpoint.velocity,
        .sp_yaw_rate = result.setpoint.yaw_rate,
        .cmd_left = applied.left,
        .cmd_right = applied.right,
        .state = 0, // filled in by the telemetry thread, which knows the supervisor state
        .controller = controller,
        .flags = static_cast<std::uint8_t>(
            (enabled ? protocol::kFlagEnabled : 0U) | (wheels_valid ? protocol::kFlagWheelsValid : 0U)),
    };
}

void loop(void * /*p1*/, void * /*p2*/, void * /*p3*/) {
    sensing::Imu imu;
    sensing::Wheels wheels;
    actuation::Drive drive;
    ControlCore core;
    GyroCalibration calibration;
    LoopStats stats;
    Shared &sh = shared();
    int consecutive_errors = 0;
    std::uint32_t last_us = now_us();

    drive.stop();
    for (;;) {
        if (k_sem_take(&g_tick, K_MSEC(100)) != 0) {
            // No sample for 50 periods: the IMU (or its trigger) is gone
            sh.sensor_fault.store(true);
            drive.stop();
            continue;
        }
        const std::uint32_t start_us = now_us();
        const std::uint32_t period_us = start_us - last_us;
        last_us = start_us;

        auto sample = imu.read();
        if (!sample) {
            ++stats.sensor_errors;
            if (++consecutive_errors >= kMaxConsecutiveSensorErrors) {
                sh.sensor_fault.store(true);
            }
            drive.stop();
            continue;
        }
        consecutive_errors = 0;
        sh.sensor_fault.store(false);

        if (!sh.calibrated.load(std::memory_order_relaxed) && calibration.add(*sample)) {
            sh.calibrated.store(true);
        }
        calibration.remove_bias(*sample);
        const WheelSample wheel_sample = wheels.read();

        const std::uint8_t request = sh.controller_request.exchange(kNoRequest);
        if (request != kNoRequest && core.select_controller(request)) {
            sh.controller_active.store(request);
        }

        const Params params = sh.params.read();
        const Setpoint setpoint = sh.setpoint.read();
        const bool enabled = sh.enable.load() && sh.calibrated.load(std::memory_order_relaxed);
        const float dt =
            static_cast<float>(
                stats.iterations == 0 ? kNominalUs : std::clamp(period_us, kNominalUs / 2, kNominalUs * 2)) *
            1e-6f;

        const StepResult result = core.step(*sample, wheel_sample, setpoint, enabled, dt, params);
        const MotorCommand applied = enabled ? result.command : MotorCommand{};
        drive.set(applied);

        update_stats(stats, period_us, now_us() - start_us);
        sh.snapshot.write(Snapshot{
            .t_us = start_us,
            .state = result.state,
            .setpoint = result.setpoint,
            .command = applied,
            .stats = stats,
            .enabled = enabled,
            .wheels_valid = wheel_sample.valid,
        });
        (void)sh.telemetry.push(to_telemetry(start_us, result, applied,
            static_cast<std::uint8_t>(core.controller_index()), enabled, wheel_sample.valid));
    }
}

} // namespace

bool paced_by_imu() {
    return g_paced_by_imu;
}

void start_control_loop() {
    sensing::Imu imu;
    g_paced_by_imu = imu.enable_data_ready(&g_tick) == 0;
    if (!g_paced_by_imu) {
        LOG_INF("IMU has no data-ready trigger, pacing the loop with a %u us timer", kNominalUs);
        k_timer_init(&g_pace_timer, on_pace_timer, nullptr);
        k_timer_start(&g_pace_timer, K_USEC(kNominalUs), K_USEC(kNominalUs));
    }
    k_thread_create(&g_thread, g_stack, K_THREAD_STACK_SIZEOF(g_stack), loop, nullptr, nullptr, nullptr,
        CONFIG_BALANCER_CONTROL_PRIORITY, K_FP_REGS, K_NO_WAIT);
    k_thread_name_set(&g_thread, "control");
}

} // namespace balancer::rt
