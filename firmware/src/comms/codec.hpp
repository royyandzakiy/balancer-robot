// comms/codec.hpp — CBOR requests in, CBOR responses out (protocol/README.md), transport-agnostic
#pragma once
#include "core/protocol/messages.hpp"
#include <cstdint>
#include <span>

namespace balancer::comms {

// Called once per response; most requests have one, ParamList has one per parameter.
// The buffer is only valid during the call.
using Emit = void (*)(std::span<const std::uint8_t> response, void *ctx);

inline constexpr std::size_t kMaxRequestSize = 64;
inline constexpr std::size_t kMaxResponseSize = 64;

// Decodes [id, args...], executes it through commands::, and emits [id, status, results...].
// A request that does not decode gets [id or 0, -EBADMSG].
void handle_request(std::span<const std::uint8_t> request, protocol::Source source, Emit emit, void *ctx);

} // namespace balancer::comms
