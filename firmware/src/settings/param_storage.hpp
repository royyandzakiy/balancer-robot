// settings/param_storage.hpp — parameters persisted with the Zephyr settings subsystem
#pragma once
#include "core/params/params.hpp"
#include <expected>
#include <system_error>

namespace balancer::storage {

// Loads "balancer/params" into rt::shared().params. A blob from another kParamsVersion is ignored,
// so a firmware with a changed Params layout boots with defaults instead of garbage.
void load();

std::expected<void, std::error_code> save(const Params &params);

} // namespace balancer::storage
