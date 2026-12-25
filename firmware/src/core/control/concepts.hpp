// core/control/concepts.hpp — what a controller must provide to be swappable at runtime
#pragma once
#include "core/params/params.hpp"
#include "core/types.hpp"
#include <concepts>
#include <string_view>

namespace balancer {

// step() turns the estimated state and the operator's setpoint into a normalised effort. reset()
// runs whenever balancing (re)starts or the controller is switched in, so no stale integrator
// or filter state carries over (bumpless start).
template <typename T>
concept ControllerConcept =
    requires(T &ctrl, const State &state, const Setpoint &setpoint, float dt, const Params &params) {
        { T::kName } -> std::convertible_to<std::string_view>;
        { ctrl.reset() } -> std::same_as<void>;
        { ctrl.step(state, setpoint, dt, params) } -> std::same_as<Effort>;
    };

} // namespace balancer
