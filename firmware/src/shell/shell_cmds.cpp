// shell/shell_cmds.cpp — `robot ...` for bench work and the pytest system tests, `sim ...` on native_sim
#include "commands/commands.hpp"
#include "core/common/math.hpp"
#include "core/control/controller_set.hpp"
#include "core/params/params.hpp"
#include "rt/control_loop.hpp"
#include "rt/shared.hpp"
#include "telemetry/telemetry.hpp"
#include <cstdlib>
#include <string_view>
#include <zephyr/shell/shell.h>

#ifdef CONFIG_BALANCER_SIM_PLANT
#include <balancer/drivers/sim_plant.h>
#endif

// Output lines are `key=value` pairs so test/pytest can parse them. The shell macros take NULL,
// not nullptr: they mix it with 0 in a conditional.

namespace {

using namespace balancer;

int report(const struct shell *sh, const commands::Result &result) {
    if (result) {
        shell_print(sh, "ok");
        return 0;
    }
    const int err = commands::to_errno(result.error());
    shell_error(sh, "error=%d (%s)", err, result.error().message().c_str());
    return err;
}

// Same `error=<errno> (<text>)` shape as report(), for errors found before a command runs
int usage(const struct shell *sh, int err, const char *text) {
    shell_error(sh, "error=%d (%s)", err, text);
    return err;
}

bool parse_float(const char *text, float &out) {
    char *end = nullptr;
    out = std::strtof(text, &end);
    return end != text && *end == '\0';
}

int cmd_status(const struct shell *sh, size_t /*argc*/, char ** /*argv*/) {
    const auto status = commands::status();
    const auto snap = rt::shared().snapshot.read();
    const auto tel = telemetry::stats();
    shell_print(sh, "state=%s mode=%s controller=%s fault=%s", protocol::to_string(status.state).data(),
        protocol::to_string(status.mode).data(), kControllerNames[status.controller % kControllerCount].data(),
        protocol::to_string(status.fault).data());
    shell_print(sh, "pitch_deg=%.3f pitch_rate=%.3f wheel_pos=%.3f wheel_vel=%.3f yaw_rate=%.3f",
        static_cast<double>(rad_to_deg(snap.state.pitch)), static_cast<double>(snap.state.pitch_rate),
        static_cast<double>(snap.state.wheel_pos), static_cast<double>(snap.state.wheel_vel),
        static_cast<double>(snap.state.yaw_rate));
    shell_print(sh, "sp_velocity=%.3f sp_yaw_rate=%.3f cmd_left=%.3f cmd_right=%.3f enabled=%d wheels=%d",
        static_cast<double>(snap.setpoint.velocity), static_cast<double>(snap.setpoint.yaw_rate),
        static_cast<double>(snap.command.left), static_cast<double>(snap.command.right), snap.enabled ? 1 : 0,
        snap.wheels_valid ? 1 : 0);
    shell_print(sh,
        "iterations=%u overruns=%u sensor_errors=%u period_us=%u period_us_max=%u exec_us=%u exec_us_max=%u "
        "exec_us_avg=%.1f paced_by_imu=%d",
        snap.stats.iterations, snap.stats.overruns, snap.stats.sensor_errors, snap.stats.period_us,
        snap.stats.period_us_max, snap.stats.exec_us, snap.stats.exec_us_max,
        static_cast<double>(snap.stats.exec_us_avg), rt::paced_by_imu() ? 1 : 0);
    shell_print(sh, "telemetry_mask=%u decimation=%u frames_sent=%u frames_failed=%u ring_dropped=%u", tel.stream_mask,
        tel.decimation, tel.frames_sent, tel.frames_failed, tel.ring_dropped);
    return 0;
}

int cmd_arm(const struct shell *sh, size_t /*argc*/, char ** /*argv*/) {
    return report(sh, commands::arm());
}
int cmd_disarm(const struct shell *sh, size_t /*argc*/, char ** /*argv*/) {
    return report(sh, commands::disarm());
}

int cmd_mode(const struct shell *sh, size_t /*argc*/, char **argv) {
    const std::string_view name{argv[1]};
    for (std::uint8_t i = 0; i < protocol::kModeCount; ++i) {
        if (protocol::to_string(static_cast<protocol::Mode>(i)) == name) {
            return report(sh, commands::set_mode(i));
        }
    }
    return usage(sh, -EINVAL, "unknown mode (tuning, app, gamepad)");
}

int cmd_ctrl(const struct shell *sh, size_t argc, char **argv) {
    if (argc == 1) {
        const auto active = commands::status().controller;
        for (std::size_t i = 0; i < kControllerCount; ++i) {
            shell_print(sh, "%c %u %s", i == active ? '*' : ' ', static_cast<unsigned>(i), kControllerNames[i].data());
        }
        return 0;
    }
    const auto index = controller_index(argv[1]);
    if (!index) {
        return usage(sh, -EINVAL, "unknown controller");
    }
    return report(sh, commands::select_controller(*index));
}

int cmd_drive(const struct shell *sh, size_t /*argc*/, char **argv) {
    Setpoint setpoint{};
    if (!parse_float(argv[1], setpoint.velocity) || !parse_float(argv[2], setpoint.yaw_rate)) {
        return usage(sh, -EINVAL, "usage: robot drive <velocity m/s> <yaw_rate rad/s>");
    }
    return report(sh, commands::drive(setpoint, protocol::Source::Shell));
}

int cmd_param_list(const struct shell *sh, size_t /*argc*/, char ** /*argv*/) {
    for (const auto &def : kParamTable) {
        shell_print(sh, "%s=%.4f id=%u min=%.4f max=%.4f", def.name.data(),
            static_cast<double>(commands::param_get(def.id).value_or(0.0f)), def.id, static_cast<double>(def.min),
            static_cast<double>(def.max));
    }
    return 0;
}

int cmd_param_get(const struct shell *sh, size_t /*argc*/, char **argv) {
    const auto *def = find_param(std::string_view{argv[1]});
    if (def == nullptr) {
        return usage(sh, -ENOENT, "unknown param (robot param list)");
    }
    shell_print(sh, "%s=%.4f", def->name.data(), static_cast<double>(commands::param_get(def->id).value_or(0.0f)));
    return 0;
}

int cmd_param_set(const struct shell *sh, size_t /*argc*/, char **argv) {
    const auto *def = find_param(std::string_view{argv[1]});
    float value = 0.0f;
    if (def == nullptr) {
        return usage(sh, -ENOENT, "unknown param (robot param list)");
    }
    if (!parse_float(argv[2], value)) {
        return usage(sh, -EINVAL, "usage: robot param set <name> <value>");
    }
    return report(sh, commands::param_set(def->id, value));
}

int cmd_param_save(const struct shell *sh, size_t /*argc*/, char ** /*argv*/) {
    return report(sh, commands::param_save());
}
int cmd_param_reset(const struct shell *sh, size_t /*argc*/, char ** /*argv*/) {
    return report(sh, commands::param_reset());
}

int cmd_telem(const struct shell *sh, size_t argc, char **argv) {
    if (argc == 3) {
        return report(
            sh, commands::telemetry_config(std::strtoul(argv[1], nullptr, 0), std::strtoul(argv[2], nullptr, 0)));
    }
    const auto s = telemetry::latest();
    shell_print(sh, "t_us=%u pitch=%.4f pitch_rate=%.4f wheel_vel=%.4f cmd_left=%.3f cmd_right=%.3f state=%u flags=%u",
        s.t_us, static_cast<double>(s.pitch), static_cast<double>(s.pitch_rate), static_cast<double>(s.wheel_vel),
        static_cast<double>(s.cmd_left), static_cast<double>(s.cmd_right), s.state, s.flags);
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_param,
    SHELL_CMD_ARG(list, NULL, "List all parameters", cmd_param_list, 1, 0),
    SHELL_CMD_ARG(get, NULL, "<name>", cmd_param_get, 2, 0),
    SHELL_CMD_ARG(set, NULL, "<name> <value>", cmd_param_set, 3, 0),
    SHELL_CMD_ARG(save, NULL, "Persist to flash", cmd_param_save, 1, 0),
    SHELL_CMD_ARG(reset, NULL, "Back to compiled-in defaults", cmd_param_reset, 1, 0),
    SHELL_SUBCMD_SET_END);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_robot,
    SHELL_CMD_ARG(status, NULL, "State, estimate, loop timing", cmd_status, 1, 0),
    SHELL_CMD_ARG(arm, NULL, "Arm: balancing starts once held upright", cmd_arm, 1, 0),
    SHELL_CMD_ARG(disarm, NULL, "Motors off, clears a fault", cmd_disarm, 1, 0),
    SHELL_CMD_ARG(mode, NULL, "<tuning|app|gamepad>: who may drive", cmd_mode, 2, 0),
    SHELL_CMD_ARG(ctrl, NULL, "[name]: list or select the controller", cmd_ctrl, 1, 1),
    SHELL_CMD_ARG(drive, NULL, "<velocity m/s> <yaw_rate rad/s>, refresh within the timeout", cmd_drive, 3, 0),
    SHELL_CMD(param, &sub_param, "Parameters", NULL),
    SHELL_CMD_ARG(telem, NULL, "[mask decimation]: latest sample, or configure the stream", cmd_telem, 1, 2),
    SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(robot, &sub_robot, "Balancer robot", NULL);

#ifdef CONFIG_BALANCER_SIM_PLANT

const struct device *const kPlant = DEVICE_DT_GET(DT_ALIAS(imu0));

int cmd_sim_state(const struct shell *sh, size_t /*argc*/, char ** /*argv*/) {
    sim_plant_state s{};
    sim_plant_get_state(kPlant, &s);
    shell_print(sh, "x=%.4f x_dot=%.4f pitch_deg=%.3f pitch_rate=%.4f yaw=%.4f yaw_rate=%.4f", static_cast<double>(s.x),
        static_cast<double>(s.x_dot), static_cast<double>(rad_to_deg(s.pitch)), static_cast<double>(s.pitch_rate),
        static_cast<double>(s.yaw), static_cast<double>(s.yaw_rate));
    return 0;
}

int cmd_sim_push(const struct shell *sh, size_t /*argc*/, char **argv) {
    float impulse = 0.0f;
    if (!parse_float(argv[1], impulse)) {
        return usage(sh, -EINVAL, "usage: sim push <impulse N s>");
    }
    sim_plant_push(kPlant, impulse);
    shell_print(sh, "ok");
    return 0;
}

int cmd_sim_reset(const struct shell *sh, size_t argc, char **argv) {
    float pitch_deg = 0.0f;
    if (argc == 2 && !parse_float(argv[1], pitch_deg)) {
        return usage(sh, -EINVAL, "usage: sim reset [pitch deg]");
    }
    sim_plant_reset(kPlant, deg_to_rad(pitch_deg));
    shell_print(sh, "ok");
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_sim,
    SHELL_CMD_ARG(state, NULL, "True plant state", cmd_sim_state, 1, 0),
    SHELL_CMD_ARG(push, NULL, "<impulse N s>: push the body", cmd_sim_push, 2, 0),
    SHELL_CMD_ARG(reset, NULL, "[pitch deg]: upright and still, optionally tilted", cmd_sim_reset, 1, 1),
    SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(sim, &sub_sim, "Simulated plant (native_sim)", NULL);

#endif

} // namespace
