// sensing/imu.cpp — sensor API adapter for the IMU
#include "sensing/imu.hpp"
#include "core/common/errors.hpp"
#include <array>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>

namespace balancer::sensing {

namespace {

const struct device *const kImu = DEVICE_DT_GET(DT_ALIAS(imu0));

struct k_sem *g_ready_sem = nullptr;
const struct sensor_trigger kDataReady = {.type = SENSOR_TRIG_DATA_READY, .chan = SENSOR_CHAN_ALL};

void on_data_ready(const struct device * /*dev*/, const struct sensor_trigger * /*trig*/) {
    if (g_ready_sem != nullptr) {
        k_sem_give(g_ready_sem);
    }
}

bool read_xyz(enum sensor_channel chan, std::array<float, 3> &out) {
    std::array<struct sensor_value, 3> values{};
    if (sensor_channel_get(kImu, chan, values.data()) != 0) {
        return false;
    }
    for (std::size_t i = 0; i < 3; ++i) {
        out[i] = sensor_value_to_float(&values[i]);
    }
    return true;
}

} // namespace

bool Imu::ready() const {
    return device_is_ready(kImu);
}

int Imu::enable_data_ready(struct k_sem *sem) {
    g_ready_sem = sem;
    return sensor_trigger_set(kImu, &kDataReady, on_data_ready);
}

std::expected<ImuSample, std::error_code> Imu::read() {
    ImuSample sample{};
    if (sensor_sample_fetch(kImu) != 0 || !read_xyz(SENSOR_CHAN_ACCEL_XYZ, sample.accel) ||
        !read_xyz(SENSOR_CHAN_GYRO_XYZ, sample.gyro)) {
        return std::unexpected(make_error_code(Errc::Io));
    }
    return sample;
}

} // namespace balancer::sensing
