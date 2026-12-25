/* BLE robot service: GATT table, advertising, connection handling (see ble_gatt.h) */
#include "comms/ble_gatt.h"

#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(balancer, CONFIG_BALANCER_LOG_LEVEL);

/* UUIDs: protocol/README.md */
#define ROBOT_UUID(n) BT_UUID_128_ENCODE(0x6f9a0000 + (n), 0x5b2c, 0x4c63, 0x9e3f, 0x7c1a2b3c4d5e)

static const struct bt_uuid_128 robot_svc_uuid = BT_UUID_INIT_128(ROBOT_UUID(1));
static const struct bt_uuid_128 command_uuid = BT_UUID_INIT_128(ROBOT_UUID(2));
static const struct bt_uuid_128 response_uuid = BT_UUID_INIT_128(ROBOT_UUID(3));
static const struct bt_uuid_128 telemetry_uuid = BT_UUID_INIT_128(ROBOT_UUID(4));

#define COMMAND_MAX_LEN 64

struct command_msg {
    uint16_t len;
    uint8_t data[COMMAND_MAX_LEN];
};

K_MSGQ_DEFINE(command_queue, sizeof(struct command_msg), 8, 4);

static struct bt_conn *current_conn;
static bool response_subscribed;
static bool telemetry_subscribed;

static void command_work_handler(struct k_work *work) {
    struct command_msg msg;

    ARG_UNUSED(work);
    while (k_msgq_get(&command_queue, &msg, K_NO_WAIT) == 0) {
        balancer_ble_on_command(msg.data, msg.len);
    }
}

static K_WORK_DEFINE(command_work, command_work_handler);

/* Runs on the BT RX thread: copy and leave, the command executes on the workqueue */
static ssize_t on_command_write(struct bt_conn *conn,
    const struct bt_gatt_attr *attr,
    const void *buf,
    uint16_t len,
    uint16_t offset,
    uint8_t flags) {
    struct command_msg msg = {.len = len};

    ARG_UNUSED(conn);
    ARG_UNUSED(attr);
    ARG_UNUSED(flags);
    if (offset != 0) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    }
    if (len > COMMAND_MAX_LEN) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }
    memcpy(msg.data, buf, len);
    if (k_msgq_put(&command_queue, &msg, K_NO_WAIT) != 0) {
        return BT_GATT_ERR(BT_ATT_ERR_INSUFFICIENT_RESOURCES);
    }
    k_work_submit(&command_work);
    return len;
}

static void on_response_ccc(const struct bt_gatt_attr *attr, uint16_t value) {
    ARG_UNUSED(attr);
    response_subscribed = value == BT_GATT_CCC_NOTIFY;
}

static void on_telemetry_ccc(const struct bt_gatt_attr *attr, uint16_t value) {
    ARG_UNUSED(attr);
    telemetry_subscribed = value == BT_GATT_CCC_NOTIFY;
}

/* attrs: 0 service, 1-2 command, 3-4 response, 5 its CCC, 6-7 telemetry, 8 its CCC */
BT_GATT_SERVICE_DEFINE(robot_svc,
    BT_GATT_PRIMARY_SERVICE(&robot_svc_uuid),
    BT_GATT_CHARACTERISTIC(&command_uuid.uuid,
        BT_GATT_CHRC_WRITE | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
        BT_GATT_PERM_WRITE,
        NULL,
        on_command_write,
        NULL),
    BT_GATT_CHARACTERISTIC(&response_uuid.uuid, BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_NONE, NULL, NULL, NULL),
    BT_GATT_CCC(on_response_ccc, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
    BT_GATT_CHARACTERISTIC(&telemetry_uuid.uuid, BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_NONE, NULL, NULL, NULL),
    BT_GATT_CCC(on_telemetry_ccc, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE), );

static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, ROBOT_UUID(1)),
};

static const struct bt_data sd[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void advertise(void) {
    int err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));

    if (err != 0 && err != -EALREADY) {
        LOG_ERR("advertising failed (%d)", err);
    }
}

static void mtu_exchanged(struct bt_conn *conn, uint8_t err, struct bt_gatt_exchange_params *params) {
    ARG_UNUSED(params);
    LOG_INF("MTU %u (%s)", bt_gatt_get_mtu(conn), err == 0 ? "exchanged" : "exchange failed");
}

static struct bt_gatt_exchange_params mtu_params = {.func = mtu_exchanged};

static void on_connected(struct bt_conn *conn, uint8_t err) {
    if (err != 0) {
        return;
    }
    current_conn = bt_conn_ref(conn);
    LOG_INF("connected");
    /* Telemetry frames need more than the default 23 byte MTU */
    (void)bt_gatt_exchange_mtu(conn, &mtu_params);
#ifdef CONFIG_BT_USER_PHY_UPDATE
    (void)bt_conn_le_phy_update(conn, BT_CONN_LE_PHY_PARAM_2M);
#endif
}

static void on_disconnected(struct bt_conn *conn, uint8_t reason) {
    LOG_INF("disconnected (0x%02x)", reason);
    if (current_conn == conn) {
        bt_conn_unref(current_conn);
        current_conn = NULL;
    }
    response_subscribed = false;
    telemetry_subscribed = false;
}

/* The connection object is free again: advertise for the next one */
static void on_recycled(void) {
    advertise();
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
    .connected = on_connected,
    .disconnected = on_disconnected,
    .recycled = on_recycled,
};

int balancer_ble_init(void) {
    int err = bt_enable(NULL);

    if (err != 0) {
        LOG_WRN("Bluetooth unavailable (%d), running without BLE", err);
        return err;
    }
    advertise();
    LOG_INF("advertising as \"%s\"", CONFIG_BT_DEVICE_NAME);
    return 0;
}

uint16_t balancer_ble_telemetry_payload(void) {
    struct bt_conn *conn = current_conn;

    if (conn == NULL || !telemetry_subscribed) {
        return 0;
    }
    return bt_gatt_get_mtu(conn) - 3;
}

int balancer_ble_send_telemetry(const uint8_t *data, uint16_t len) {
    if (current_conn == NULL || !telemetry_subscribed) {
        return -ENOTCONN;
    }
    return bt_gatt_notify(current_conn, &robot_svc.attrs[7], data, len);
}

int balancer_ble_send_response(const uint8_t *data, uint16_t len) {
    if (current_conn == NULL || !response_subscribed) {
        return -ENOTCONN;
    }
    return bt_gatt_notify(current_conn, &robot_svc.attrs[4], data, len);
}
