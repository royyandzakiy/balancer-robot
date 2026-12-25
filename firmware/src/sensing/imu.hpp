// sensing/imu.hpp — the IMU behind devicetree alias imu0, through the Zephyr sensor API
#pragma once
#include "core/types.hpp"
#include <expected>
#include <system_error>
#include <zephyr/kernel.h>

namespace balancer::sensing {

// Same code for the simulated plant (native_sim) and a real IMU driver; only the devicetree differs.
// Axis mapping is identity: mount the IMU x forward, y left, z up, or remap here (plan phase 6).
class Imu {
  public:
    bool ready() const;

    // Gives `sem` on every new sample. Fails with -ENOTSUP when the driver has no data-ready
    // trigger; the control loop then paces itself with a timer instead.
    int enable_data_ready(struct k_sem *sem);

    std::expected<ImuSample, std::error_code> read();
};

} // namespace balancer::sensing
