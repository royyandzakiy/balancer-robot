// sensing/wheels.cpp — sensor API adapter for the wheel encoders
#include "sensing/wheels.hpp"
#include "core/common/math.hpp"
#include <array>
#include <cmath>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>

namespace balancer::sensing {

#if DT_NODE_EXISTS(DT_ALIAS(qdec_left)) && DT_NODE_EXISTS(DT_ALIAS(qdec_right))

namespace {

const std::array<const struct device *, 2> kEncoders{
    DEVICE_DT_GET(DT_ALIAS(qdec_left)), DEVICE_DT_GET(DT_ALIAS(qdec_right))};

bool read_deg(const struct device *dev, float &out) {
    struct sensor_value value{};
    if (sensor_sample_fetch(dev) != 0 || sensor_channel_get(dev, SENSOR_CHAN_ROTATION, &value) != 0) {
        return false;
    }
    out = sensor_value_to_float(&value);
    return true;
}

} // namespace

bool Wheels::present() {
    return device_is_ready(kEncoders[0]) && device_is_ready(kEncoders[1]);
}

WheelSample Wheels::read() {
    std::array<float, 2> deg{};
    if (!read_deg(kEncoders[0], deg[0]) || !read_deg(kEncoders[1], deg[1])) {
        return {};
    }
    for (std::size_t i = 0; i < 2; ++i) {
        float delta = m_primed ? deg[i] - m_last_deg[i] : deg[i];
        if (m_primed) {
            delta -= 360.0f * std::round(delta / 360.0f);
        }
        m_unwrapped_rad[i] += deg_to_rad(delta);
        m_last_deg[i] = deg[i];
    }
    m_primed = true;
    return WheelSample{.left = m_unwrapped_rad[0], .right = m_unwrapped_rad[1], .valid = true};
}

#else

bool Wheels::present() {
    return false;
}
WheelSample Wheels::read() {
    return {};
}

#endif

} // namespace balancer::sensing
