/*
 * Balancer robot library entry point: the app calls balancer_start() once.
 */
#ifndef BALANCER_BALANCER_H_
#define BALANCER_BALANCER_H_

#ifdef __cplusplus
extern "C" {
#endif

/* Loads parameters, starts the supervisor, control loop and telemetry threads and BLE.
 * Returns -ENODEV when the IMU or the motors are missing, -EALREADY on a second call.
 */
int balancer_start(void);

#ifdef __cplusplus
}
#endif

#endif /* BALANCER_BALANCER_H_ */
