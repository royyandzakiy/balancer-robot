// drivers/sim_plant/sim_plant.cpp — balancer,sim-plant: the simulated robot, and its IMU (sensor API)
#define DT_DRV_COMPAT balancer_sim_plant

#include "core/plant/wip_model.hpp"
#include <balancer/drivers/sim_plant.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(sim_plant, CONFIG_SENSOR_LOG_LEVEL);

namespace {

constexpr int kSubsteps = 4; // plant at 4x the IMU rate, command held in between

struct Config {
    std::uint32_t odr_hz;
    std::uint32_t noise_seed;
    float initial_pitch;
};

// constinit: devices initialise before C++ static constructors run, so this must need none
struct Data {
    const struct device *dev = nullptr;
    struct k_timer timer{};
    struct k_spinlock lock{};
    balancer::WipModel model{};
    balancer::ImuNoise noise{};
    balancer::ImuSample latest{};  // updated every timer tick
    balancer::ImuSample fetched{}; // what channel_get returns, latched by sample_fetch
    sensor_trigger_handler_t handler = nullptr;
    const struct sensor_trigger *trigger = nullptr;
};

void on_tick(struct k_timer *timer) {
    auto *data = static_cast<Data *>(k_timer_user_data_get(timer));
    const auto *cfg = static_cast<const Config *>(data->dev->config);
    const float dt = 1.0f / static_cast<float>(cfg->odr_hz) / kSubsteps;

    sensor_trigger_handler_t handler = nullptr;
    const struct sensor_trigger *trigger = nullptr;
    {
        const k_spinlock_key_t key = k_spin_lock(&data->lock);
        for (int i = 0; i < kSubsteps; ++i) {
            data->model.step(dt);
        }
        data->latest = data->noise.apply(data->model.imu());
        handler = data->handler;
        trigger = data->trigger;
        k_spin_unlock(&data->lock, key);
    }
    if (handler != nullptr) {
        handler(data->dev, trigger);
    }
}

int sample_fetch(const struct device *dev, enum sensor_channel chan) {
    auto *data = static_cast<Data *>(dev->data);
    if (chan != SENSOR_CHAN_ALL && chan != SENSOR_CHAN_ACCEL_XYZ && chan != SENSOR_CHAN_GYRO_XYZ) {
        return -ENOTSUP;
    }
    const k_spinlock_key_t key = k_spin_lock(&data->lock);
    data->fetched = data->latest;
    k_spin_unlock(&data->lock, key);
    return 0;
}

int channel_get(const struct device *dev, enum sensor_channel chan, struct sensor_value *val) {
    const auto *data = static_cast<const Data *>(dev->data);
    const std::array<float, 3> *src = nullptr;
    switch (chan) {
    case SENSOR_CHAN_ACCEL_XYZ:
        src = &data->fetched.accel;
        break;
    case SENSOR_CHAN_GYRO_XYZ:
        src = &data->fetched.gyro;
        break;
    default:
        return -ENOTSUP;
    }
    for (std::size_t i = 0; i < 3; ++i) {
        sensor_value_from_float(&val[i], (*src)[i]);
    }
    return 0;
}

int trigger_set(const struct device *dev, const struct sensor_trigger *trig, sensor_trigger_handler_t handler) {
    auto *data = static_cast<Data *>(dev->data);
    if (trig->type != SENSOR_TRIG_DATA_READY) {
        return -ENOTSUP;
    }
    const k_spinlock_key_t key = k_spin_lock(&data->lock);
    data->handler = handler;
    data->trigger = trig;
    k_spin_unlock(&data->lock, key);
    return 0;
}

int init(const struct device *dev) {
    auto *data = static_cast<Data *>(dev->data);
    const auto *cfg = static_cast<const Config *>(dev->config);
    data->dev = dev;
    data->noise = balancer::ImuNoise{cfg->noise_seed};
    data->model.set_state({.theta = cfg->initial_pitch});
    data->latest = data->noise.apply(data->model.imu());
    data->fetched = data->latest;

    k_timer_init(&data->timer, on_tick, nullptr);
    k_timer_user_data_set(&data->timer, data);
    const k_timeout_t period = K_USEC(1000000U / cfg->odr_hz);
    k_timer_start(&data->timer, period, period);
    LOG_INF("simulated plant at %u Hz", cfg->odr_hz);
    return 0;
}

const struct sensor_driver_api kApi = {
    .trigger_set = trigger_set,
    .sample_fetch = sample_fetch,
    .channel_get = channel_get,
};

Data &plant_data(const struct device *plant) {
    return *static_cast<Data *>(plant->data);
}

} // namespace

extern "C" {

void sim_plant_set_motor(const struct device *plant, enum sim_plant_side side, float command) {
    auto &data = plant_data(plant);
    const k_spinlock_key_t key = k_spin_lock(&data.lock);
    auto cmd = data.model.command();
    (side == SIM_PLANT_LEFT ? cmd.left : cmd.right) = command;
    data.model.set_command(cmd);
    k_spin_unlock(&data.lock, key);
}

float sim_plant_wheel_angle(const struct device *plant, enum sim_plant_side side) {
    auto &data = plant_data(plant);
    const k_spinlock_key_t key = k_spin_lock(&data.lock);
    const auto wheels = data.model.wheels();
    k_spin_unlock(&data.lock, key);
    return side == SIM_PLANT_LEFT ? wheels.left : wheels.right;
}

void sim_plant_push(const struct device *plant, float impulse) {
    auto &data = plant_data(plant);
    const k_spinlock_key_t key = k_spin_lock(&data.lock);
    data.model.push(impulse);
    k_spin_unlock(&data.lock, key);
}

void sim_plant_reset(const struct device *plant, float pitch) {
    auto &data = plant_data(plant);
    const k_spinlock_key_t key = k_spin_lock(&data.lock);
    data.model.set_state({.theta = pitch});
    data.model.set_command({});
    k_spin_unlock(&data.lock, key);
}

void sim_plant_get_state(const struct device *plant, struct sim_plant_state *out) {
    auto &data = plant_data(plant);
    const k_spinlock_key_t key = k_spin_lock(&data.lock);
    const auto s = data.model.state();
    k_spin_unlock(&data.lock, key);
    *out = sim_plant_state{
        .x = s.x, .x_dot = s.x_dot, .pitch = s.theta, .pitch_rate = s.theta_dot, .yaw = s.psi, .yaw_rate = s.psi_dot};
}

} // extern "C"

#define SIM_PLANT_DEFINE(inst)                                                                                         \
    static constinit Data sim_plant_data_##inst{};                                                                     \
    static const Config sim_plant_config_##inst = {                                                                    \
        .odr_hz = DT_INST_PROP(inst, odr_hz),                                                                          \
        .noise_seed = DT_INST_PROP(inst, noise_seed),                                                                  \
        .initial_pitch = balancer::deg_to_rad(static_cast<float>(DT_INST_PROP(inst, initial_pitch_mdeg)) / 1000.0f),   \
    };                                                                                                                 \
    SENSOR_DEVICE_DT_INST_DEFINE(inst, init, nullptr, &sim_plant_data_##inst, &sim_plant_config_##inst, POST_KERNEL,   \
        CONFIG_SENSOR_INIT_PRIORITY, &kApi);

DT_INST_FOREACH_STATUS_OKAY(SIM_PLANT_DEFINE)
