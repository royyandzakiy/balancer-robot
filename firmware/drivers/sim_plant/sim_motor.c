/* balancer,sim-motor: one wheel motor of the simulated plant (motor driver class) */
#define DT_DRV_COMPAT balancer_sim_motor

#include <balancer/drivers/motor.h>
#include <balancer/drivers/sim_plant.h>
#include <zephyr/device.h>

struct sim_motor_config {
    const struct device *plant;
    enum sim_plant_side side;
};

static int sim_motor_set(const struct device *dev, int16_t command) {
    const struct sim_motor_config *cfg = dev->config;

    sim_plant_set_motor(cfg->plant, cfg->side, (float)command / (float)MOTOR_COMMAND_MAX);
    return 0;
}

static const struct motor_driver_api sim_motor_api = {
    .set = sim_motor_set,
};

#define SIM_MOTOR_DEFINE(inst)                                                                                         \
    static const struct sim_motor_config sim_motor_config_##inst = {                                                   \
        .plant = DEVICE_DT_GET(DT_INST_PHANDLE(inst, plant)),                                                          \
        .side = DT_INST_PROP(inst, side),                                                                              \
    };                                                                                                                 \
    DEVICE_DT_INST_DEFINE(inst, NULL, NULL, NULL, &sim_motor_config_##inst, POST_KERNEL,                               \
        CONFIG_BALANCER_SIM_CHILD_INIT_PRIORITY, &sim_motor_api);

DT_INST_FOREACH_STATUS_OKAY(SIM_MOTOR_DEFINE)
