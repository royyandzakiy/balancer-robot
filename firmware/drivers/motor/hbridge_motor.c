/* balancer,hbridge-motor: DC motor on a TB6612FNG / DRV8833 style H-bridge channel (motor driver class) */
#define DT_DRV_COMPAT balancer_hbridge_motor

#include <balancer/drivers/motor.h>
#include <stdlib.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(hbridge_motor, CONFIG_LOG_DEFAULT_LEVEL);

struct hbridge_motor_config {
    struct pwm_dt_spec pwm;
    struct gpio_dt_spec in1;
    struct gpio_dt_spec in2;
    bool invert;
};

static int hbridge_motor_set(const struct device *dev, int16_t command) {
    const struct hbridge_motor_config *cfg = dev->config;
    const int16_t signed_cmd = cfg->invert ? (int16_t)-command : command;
    const uint32_t pulse = (uint32_t)(((uint64_t)cfg->pwm.period * (uint32_t)abs(signed_cmd)) / MOTOR_COMMAND_MAX);
    int ret;

    /* IN1/IN2 = 1/0 forward, 0/1 reverse, 0/0 coast */
    ret = gpio_pin_set_dt(&cfg->in1, signed_cmd > 0);
    if (ret == 0) {
        ret = gpio_pin_set_dt(&cfg->in2, signed_cmd < 0);
    }
    if (ret == 0) {
        ret = pwm_set_pulse_dt(&cfg->pwm, pulse);
    }
    return ret;
}

static int hbridge_motor_init(const struct device *dev) {
    const struct hbridge_motor_config *cfg = dev->config;

    if (!pwm_is_ready_dt(&cfg->pwm) || !gpio_is_ready_dt(&cfg->in1) || !gpio_is_ready_dt(&cfg->in2)) {
        LOG_ERR("%s: PWM or GPIO not ready", dev->name);
        return -ENODEV;
    }
    int ret = gpio_pin_configure_dt(&cfg->in1, GPIO_OUTPUT_INACTIVE);
    if (ret == 0) {
        ret = gpio_pin_configure_dt(&cfg->in2, GPIO_OUTPUT_INACTIVE);
    }
    if (ret == 0) {
        ret = pwm_set_pulse_dt(&cfg->pwm, 0);
    }
    return ret;
}

static const struct motor_driver_api hbridge_motor_api = {
    .set = hbridge_motor_set,
};

#define HBRIDGE_MOTOR_DEFINE(inst)                                                                                     \
    static const struct hbridge_motor_config hbridge_motor_config_##inst = {                                           \
        .pwm = PWM_DT_SPEC_INST_GET(inst),                                                                             \
        .in1 = GPIO_DT_SPEC_INST_GET(inst, in1_gpios),                                                                 \
        .in2 = GPIO_DT_SPEC_INST_GET(inst, in2_gpios),                                                                 \
        .invert = DT_INST_PROP(inst, invert),                                                                          \
    };                                                                                                                 \
    DEVICE_DT_INST_DEFINE(inst, hbridge_motor_init, NULL, NULL, &hbridge_motor_config_##inst, POST_KERNEL,             \
        CONFIG_KERNEL_INIT_PRIORITY_DEVICE, &hbridge_motor_api);

DT_INST_FOREACH_STATUS_OKAY(HBRIDGE_MOTOR_DEFINE)
