// commands/commands.cpp — validates requests and hands them to the supervisor / control loop
#include "commands/commands.hpp"
#include "core/control/controller_set.hpp"
#include "core/params/params.hpp"
#include "rt/shared.hpp"
#include "supervisor/supervisor.hpp"
#include "telemetry/telemetry.hpp"
#include <cerrno>
#include <cmath>
#include <zephyr/kernel.h>

#ifdef CONFIG_BALANCER_SETTINGS
#include "settings/param_storage.hpp"
#endif

namespace balancer::commands {

using protocol::SupervisorState;

namespace {

K_MUTEX_DEFINE(g_param_mutex); // serialises the writers of shared().params

std::unexpected<std::error_code> fail(Errc errc) {
    return std::unexpected(make_error_code(errc));
}

} // namespace

Result arm() {
    const auto state = supervisor::state();
    if (state == SupervisorState::Calibrating || state == SupervisorState::Fault) {
        return fail(Errc::InvalidState);
    }
    return supervisor::post(supervisor::Event::Arm) == 0 ? Result{} : fail(Errc::InvalidState);
}

Result disarm() {
    return supervisor::post(supervisor::Event::Disarm) == 0 ? Result{} : fail(Errc::InvalidState);
}

Result set_mode(std::uint8_t mode) {
    if (mode >= protocol::kModeCount) {
        return fail(Errc::InvalidArgument);
    }
    supervisor::set_mode(static_cast<protocol::Mode>(mode));
    return {};
}

Result drive(const Setpoint &setpoint, protocol::Source source) {
    if (!std::isfinite(setpoint.velocity) || !std::isfinite(setpoint.yaw_rate)) {
        return fail(Errc::InvalidArgument);
    }
    return supervisor::submit_setpoint(setpoint, source) ? Result{} : fail(Errc::InvalidState);
}

Result select_controller(std::size_t index) {
    if (index >= kControllerCount) {
        return fail(Errc::InvalidArgument);
    }
    if (supervisor::state() == SupervisorState::Balancing) {
        return fail(Errc::InvalidState);
    }
    rt::shared().controller_request.store(static_cast<std::uint8_t>(index));
    return {};
}

std::expected<float, std::error_code> param_get(std::uint16_t id) {
    return get_param(rt::shared().params.read(), id);
}

Result param_set(std::uint16_t id, float value) {
    k_mutex_lock(&g_param_mutex, K_FOREVER);
    Params params = rt::shared().params.read();
    auto result = set_param(params, id, value);
    if (result) {
        rt::shared().params.write(params);
    }
    k_mutex_unlock(&g_param_mutex);
    return result;
}

Result param_reset() {
    k_mutex_lock(&g_param_mutex, K_FOREVER);
    rt::shared().params.write(Params{});
    k_mutex_unlock(&g_param_mutex);
    return {};
}

Result param_save() {
#ifdef CONFIG_BALANCER_SETTINGS
    return storage::save(rt::shared().params.read());
#else
    return fail(Errc::Unsupported);
#endif
}

Result telemetry_config(std::uint32_t stream_mask, std::uint32_t decimation) {
    if (decimation < 1 || decimation > 1000) {
        return fail(Errc::OutOfRange);
    }
    telemetry::configure(stream_mask, decimation);
    return {};
}

Status status() {
    return Status{
        .state = supervisor::state(),
        .mode = supervisor::mode(),
        .controller = rt::shared().controller_active.load(),
        .fault = supervisor::fault(),
    };
}

int to_errno(const std::error_code &ec) {
    if (!ec) {
        return 0;
    }
    if (ec.category() != make_error_code(Errc::Success).category()) {
        return -EIO;
    }
    switch (static_cast<Errc>(ec.value())) {
    case Errc::Success:
        return 0;
    case Errc::InvalidArgument:
        return -EINVAL;
    case Errc::InvalidState:
        return -EBUSY;
    case Errc::UnknownParam:
        return -ENOENT;
    case Errc::OutOfRange:
        return -ERANGE;
    case Errc::DecodeFailed:
        return -EBADMSG;
    case Errc::BufferTooSmall:
        return -ENOBUFS;
    case Errc::Unsupported:
        return -ENOTSUP;
    case Errc::Io:
        return -EIO;
    }
    return -EIO;
}

} // namespace balancer::commands
