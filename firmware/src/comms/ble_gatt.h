/*
 * BLE robot service. The GATT table and advertising live in C (ble_gatt.c): Zephyr's GATT macros
 * build compound literals, which C++ does not accept. ble_bridge.cpp handles the commands.
 */
#ifndef BALANCER_COMMS_BLE_GATT_H_
#define BALANCER_COMMS_BLE_GATT_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* bt_enable + advertising. Fails (and the robot runs without BLE) when there is no controller,
 * e.g. on native_sim without --bt-dev.
 */
int balancer_ble_init(void);

/* Bytes one telemetry notification may carry, 0 when nobody is subscribed */
uint16_t balancer_ble_telemetry_payload(void);

int balancer_ble_send_telemetry(const uint8_t *data, uint16_t len);
int balancer_ble_send_response(const uint8_t *data, uint16_t len);

/* Implemented in ble_bridge.cpp, called on the system workqueue for every command write */
void balancer_ble_on_command(const uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* BALANCER_COMMS_BLE_GATT_H_ */
