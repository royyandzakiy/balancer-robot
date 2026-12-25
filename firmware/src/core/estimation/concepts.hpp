// core/estimation/concepts.hpp — what an estimator must provide to be swappable at runtime
#pragma once
#include "core/params/params.hpp"
#include "core/types.hpp"
#include <concepts>
#include <string_view>

namespace balancer {

template <typename T>
concept EstimatorConcept =
    requires(T &est, const ImuSample &imu, const WheelSample &wheels, float dt, const Params &params) {
        { T::kName } -> std::convertible_to<std::string_view>;
        { est.reset() } -> std::same_as<void>;
        { est.update(imu, wheels, dt, params) } -> std::same_as<State>;
    };

} // namespace balancer
