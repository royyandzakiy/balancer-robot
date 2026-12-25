/* balancer,sim-qdec: wheel encoder of the simulated plant, SENSOR_CHAN_ROTATION in degrees */
#define DT_DRV_COMPAT balancer_sim_qdec

#include <balancer/drivers/sim_plant.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>

struct sim_qdec_config {
    const struct device *plant;
    enum sim_plant_side side;
};

struct sim_qdec_data {
    float angle_deg;
};

static int sim_qdec_sample_fetch(const struct device *dev, enum sensor_channel chan) {
    const struct sim_qdec_config *cfg = dev->config;
    struct sim_qdec_data *data = dev->data;

    if (chan != SENSOR_CHAN_ALL && chan != SENSOR_CHAN_ROTATION) {
        return -ENOTSUP;
    }
    data->angle_deg = sim_plant_wheel_angle(cfg->plant, cfg->side) * (180.0f / 3.14159265f);
    return 0;
}

static int sim_qdec_channel_get(const struct device *dev, enum sensor_channel chan, struct sensor_value *val) {
    const struct sim_qdec_data *data = dev->data;

    if (chan != SENSOR_CHAN_ROTATION) {
        return -ENOTSUP;
    }
    return sensor_value_from_float(val, data->angle_deg);
}

static DEVICE_API(sensor, sim_qdec_api) = {
    .sample_fetch = sim_qdec_sample_fetch,
    .channel_get = sim_qdec_channel_get,
};

#define SIM_QDEC_DEFINE(inst)                                                                                          \
    static struct sim_qdec_data sim_qdec_data_##inst;                                                                  \
    static const struct sim_qdec_config sim_qdec_config_##inst = {                                                     \
        .plant = DEVICE_DT_GET(DT_INST_PHANDLE(inst, plant)),                                                          \
        .side = DT_INST_PROP(inst, side),                                                                              \
    };                                                                                                                 \
    SENSOR_DEVICE_DT_INST_DEFINE(inst, NULL, NULL, &sim_qdec_data_##inst, &sim_qdec_config_##inst, POST_KERNEL,        \
        CONFIG_BALANCER_SIM_CHILD_INIT_PRIORITY, &sim_qdec_api);

DT_INST_FOREACH_STATUS_OKAY(SIM_QDEC_DEFINE)
