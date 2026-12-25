/*
 * Minimal DC motor driver class: one signed command per motor. Implemented by the H-bridge driver
 * (real robot) and the simulated motor (native_sim), so the app never knows which it has.
 */
#ifndef BALANCER_DRIVERS_MOTOR_H_
#define BALANCER_DRIVERS_MOTOR_H_

#include <errno.h>
#include <stdint.h>
#include <zephyr/device.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MOTOR_COMMAND_MAX 1000

struct motor_driver_api {
    int (*set)(const struct device *dev, int16_t command);
};

/* command in [-MOTOR_COMMAND_MAX, MOTOR_COMMAND_MAX]; 0 lets the motor coast */
static inline int motor_set(const struct device *dev, int16_t command) {
    const struct motor_driver_api *api = (const struct motor_driver_api *)dev->api;

    if (command > MOTOR_COMMAND_MAX || command < -MOTOR_COMMAND_MAX) {
        return -EINVAL;
    }
    return api->set(dev, command);
}

#ifdef __cplusplus
}
#endif

#endif /* BALANCER_DRIVERS_MOTOR_H_ */
