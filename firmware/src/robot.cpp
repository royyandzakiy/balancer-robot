// robot.cpp — startup order and the shared state
#include "actuation/drive.hpp"
#include "rt/control_loop.hpp"
#include "rt/shared.hpp"
#include "sensing/imu.hpp"
#include "sensing/wheels.hpp"
#include "supervisor/supervisor.hpp"
#include "telemetry/telemetry.hpp"
#include <balancer/balancer.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#ifdef CONFIG_BALANCER_SETTINGS
#include "settings/param_storage.hpp"
#endif
#ifdef CONFIG_BALANCER_BLE
#include "comms/ble_gatt.h"
#endif

LOG_MODULE_REGISTER(balancer, CONFIG_BALANCER_LOG_LEVEL);

namespace balancer::rt {

namespace {
constinit Shared g_shared{};
} // namespace

Shared &shared() {
    return g_shared;
}

std::uint32_t now_us() {
    return k_cyc_to_us_floor32(k_cycle_get_32());
}

} // namespace balancer::rt

extern "C" int balancer_start(void) {
    using namespace balancer;
    static bool started = false;
    if (started) {
        return -EALREADY;
    }
    if (!sensing::Imu{}.ready() || !actuation::Drive{}.ready()) {
        LOG_ERR("IMU or motors not ready, check the imu0 / motor-left / motor-right aliases");
        return -ENODEV;
    }
    started = true;
    LOG_INF("wheel encoders: %s", sensing::Wheels::present() ? "yes" : "no (balancing without odometry)");

#ifdef CONFIG_BALANCER_SETTINGS
    storage::load(); // before the loop starts, so it never runs with defaults it should not have
#endif
    supervisor::start();
    telemetry::start();
    rt::start_control_loop();
#ifdef CONFIG_BALANCER_BLE
    (void)balancer_ble_init();
#endif
    return 0;
}
