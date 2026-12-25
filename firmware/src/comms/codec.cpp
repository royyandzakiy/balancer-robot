// comms/codec.cpp — request decoding and response encoding with zcbor
#include "comms/codec.hpp"
#include "commands/commands.hpp"
#include "core/params/params.hpp"
#include <array>
#include <cerrno>
#include <string_view>
#include <zcbor_decode.h>
#include <zcbor_encode.h>

#if __has_include(<app_version.h>)
#include <app_version.h>
#define BALANCER_FW_VERSION APP_VERSION_STRING
#else
#define BALANCER_FW_VERSION "0.0.0"
#endif

namespace balancer::comms {

using protocol::CommandId;

namespace {

// Builds one response: [id, status, results...]
class Response {
    std::array<std::uint8_t, kMaxResponseSize> m_buffer{};
    zcbor_state_t m_state[3]{};
    bool m_ok = true;

  public:
    static constexpr std::size_t kMaxItems = 8;

    Response(std::uint32_t id, int status) {
        zcbor_new_encode_state(m_state, 3, m_buffer.data(), m_buffer.size(), 0);
        m_ok = zcbor_list_start_encode(m_state, kMaxItems) && zcbor_uint32_put(m_state, id) &&
               zcbor_int32_put(m_state, status);
    }

    Response &u32(std::uint32_t v) { return m_ok = m_ok && zcbor_uint32_put(m_state, v), *this; }
    Response &f32(float v) { return m_ok = m_ok && zcbor_float32_put(m_state, v), *this; }
    Response &text(std::string_view v) {
        return m_ok = m_ok && zcbor_tstr_encode_ptr(m_state, v.data(), v.size()), *this;
    }

    void emit(Emit emit, void *ctx) {
        if (m_ok && zcbor_list_end_encode(m_state, kMaxItems)) {
            emit(std::span<const std::uint8_t>(
                     m_buffer.data(), static_cast<std::size_t>(m_state->payload - m_buffer.data())),
                ctx);
        }
    }
};

int status_of(const commands::Result &result) {
    return result ? 0 : commands::to_errno(result.error());
}

// Floats may arrive as any CBOR float width, or as an integer ("kp 30")
bool decode_float(zcbor_state_t *state, float &out) {
    double d = 0.0;
    if (zcbor_float_decode(state, &d)) {
        out = static_cast<float>(d);
        return true;
    }
    std::int32_t i = 0;
    if (zcbor_int32_decode(state, &i)) {
        out = static_cast<float>(i);
        return true;
    }
    return false;
}

void emit_param(std::uint32_t id, const ParamDef &def, Emit emit, void *ctx) {
    const float value = commands::param_get(def.id).value_or(0.0f);
    Response(id, 0).u32(def.id).f32(value).f32(def.min).f32(def.max).text(def.name).emit(emit, ctx);
}

} // namespace

void handle_request(std::span<const std::uint8_t> request, protocol::Source source, Emit emit, void *ctx) {
    zcbor_state_t state[3];
    zcbor_new_decode_state(state, 3, request.data(), request.size(), 1, nullptr, 0);

    std::uint32_t id = 0;
    if (!zcbor_list_start_decode(state) || !zcbor_uint32_decode(state, &id)) {
        Response(id, -EBADMSG).emit(emit, ctx);
        return;
    }

    // Each case decodes its arguments; `ok` turns false on a missing or mistyped one
    bool ok = true;
    std::uint32_t a = 0;
    std::uint32_t b = 0;
    float x = 0.0f;
    float y = 0.0f;
    const auto end = [&] { return ok && zcbor_list_end_decode(state); };

    switch (static_cast<CommandId>(id)) {
    case CommandId::Hello:
        if (end()) {
            Response(id, 0).u32(protocol::kVersion).text(BALANCER_FW_VERSION).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::Arm:
        if (end()) {
            Response(id, status_of(commands::arm())).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::Disarm:
        if (end()) {
            Response(id, status_of(commands::disarm())).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::SetMode:
        ok = zcbor_uint32_decode(state, &a);
        if (end()) {
            Response(id, status_of(commands::set_mode(static_cast<std::uint8_t>(a > 255 ? 255 : a)))).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::Drive:
        ok = decode_float(state, x) && decode_float(state, y);
        if (end()) {
            Response(id, status_of(commands::drive({.velocity = x, .yaw_rate = y}, source))).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::SelectController:
        ok = zcbor_uint32_decode(state, &a);
        if (end()) {
            Response(id, status_of(commands::select_controller(a))).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::ParamGet:
        ok = zcbor_uint32_decode(state, &a);
        if (end()) {
            const auto value = commands::param_get(static_cast<std::uint16_t>(a));
            if (value) {
                Response(id, 0).u32(a).f32(*value).emit(emit, ctx);
            } else {
                Response(id, commands::to_errno(value.error())).u32(a).emit(emit, ctx);
            }
            return;
        }
        break;
    case CommandId::ParamSet:
        ok = zcbor_uint32_decode(state, &a) && decode_float(state, x);
        if (end()) {
            Response(id, status_of(commands::param_set(static_cast<std::uint16_t>(a), x))).u32(a).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::ParamSave:
        if (end()) {
            Response(id, status_of(commands::param_save())).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::ParamList:
        if (end()) {
            for (const auto &def : kParamTable) {
                emit_param(id, def, emit, ctx);
            }
            return;
        }
        break;
    case CommandId::TelemetryConfig:
        ok = zcbor_uint32_decode(state, &a) && zcbor_uint32_decode(state, &b);
        if (end()) {
            Response(id, status_of(commands::telemetry_config(a, b))).emit(emit, ctx);
            return;
        }
        break;
    case CommandId::Status:
        if (end()) {
            const auto s = commands::status();
            Response(id, 0)
                .u32(static_cast<std::uint32_t>(s.state))
                .u32(static_cast<std::uint32_t>(s.mode))
                .u32(s.controller)
                .u32(static_cast<std::uint32_t>(s.fault))
                .emit(emit, ctx);
            return;
        }
        break;
    default:
        Response(id, -ENOTSUP).emit(emit, ctx);
        return;
    }
    Response(id, -EINVAL).emit(emit, ctx); // wrong or missing arguments
}

} // namespace balancer::comms
