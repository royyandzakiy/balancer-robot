/*
 * Simulated robot for native_sim: a wheeled inverted pendulum stepped by a timer. The plant node is
 * the IMU (sensor API); balancer,sim-motor and balancer,sim-qdec nodes drive and read its wheels.
 * The functions below are for the sim motor/encoder drivers, the shell and tests.
 */
#ifndef BALANCER_DRIVERS_SIM_PLANT_H_
#define BALANCER_DRIVERS_SIM_PLANT_H_

#include <zephyr/device.h>

#ifdef __cplusplus
extern "C" {
#endif

enum sim_plant_side {
    SIM_PLANT_LEFT = 0,
    SIM_PLANT_RIGHT = 1,
};

struct sim_plant_state {
    float x;          /* [m] */
    float x_dot;      /* [m/s] */
    float pitch;      /* [rad], positive leaning forward */
    float pitch_rate; /* [rad/s] */
    float yaw;        /* [rad] */
    float yaw_rate;   /* [rad/s] */
};

/* command in [-1, 1] */
void sim_plant_set_motor(const struct device *plant, enum sim_plant_side side, float command);

/* Wheel angle relative to the chassis, accumulated (no wrap) [rad] */
float sim_plant_wheel_angle(const struct device *plant, enum sim_plant_side side);

/* Horizontal impulse at the centre of mass [N s] */
void sim_plant_push(const struct device *plant, float impulse);

/* Upright, at rest, at the origin, then tilted by pitch [rad] */
void sim_plant_reset(const struct device *plant, float pitch);

void sim_plant_get_state(const struct device *plant, struct sim_plant_state *out);

#ifdef __cplusplus
}
#endif

#endif /* BALANCER_DRIVERS_SIM_PLANT_H_ */
