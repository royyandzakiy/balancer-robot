// settings/param_storage.cpp — settings handler for "balancer/params"
#include "settings/param_storage.hpp"
#include "rt/shared.hpp"
#include <cstring>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

LOG_MODULE_DECLARE(balancer, CONFIG_BALANCER_LOG_LEVEL);

namespace balancer::storage {

namespace {

struct Blob {
    std::uint16_t version;
    std::uint16_t size;
    Params params;
};

int on_set(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg) {
    const char *next = nullptr;
    if (settings_name_steq(name, "params", &next) == 0 || next != nullptr) {
        return -ENOENT;
    }
    Blob blob{};
    if (len != sizeof(blob)) {
        LOG_WRN("stored params have the wrong size, using defaults");
        return 0;
    }
    const ssize_t read = read_cb(cb_arg, &blob, sizeof(blob));
    if (read != static_cast<ssize_t>(sizeof(blob))) {
        return read < 0 ? static_cast<int>(read) : -EIO;
    }
    if (blob.version != kParamsVersion || blob.size != sizeof(Params)) {
        LOG_WRN("stored params are version %u, firmware is %u: using defaults", blob.version, kParamsVersion);
        return 0;
    }
    rt::shared().params.write(blob.params);
    LOG_INF("params loaded from flash");
    return 0;
}

} // namespace

SETTINGS_STATIC_HANDLER_DEFINE(balancer, "balancer", nullptr, on_set, nullptr, nullptr);

void load() {
    int err = settings_subsys_init();
    if (err == 0) {
        err = settings_load_subtree("balancer");
    }
    if (err != 0) {
        LOG_WRN("settings unavailable (%d), using default params", err);
    }
}

std::expected<void, std::error_code> save(const Params &params) {
    const Blob blob{.version = kParamsVersion, .size = sizeof(Params), .params = params};
    if (settings_save_one("balancer/params", &blob, sizeof(blob)) != 0) {
        return std::unexpected(make_error_code(Errc::Io));
    }
    return {};
}

} // namespace balancer::storage
