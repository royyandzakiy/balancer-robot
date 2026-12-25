// main.cpp — the firmware is the balancer library; main only starts it
#include <balancer/balancer.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(app, LOG_LEVEL_INF);

int main() {
    const int err = balancer_start();
    if (err != 0) {
        LOG_ERR("balancer_start failed (%d)", err);
    }
    return err;
}
