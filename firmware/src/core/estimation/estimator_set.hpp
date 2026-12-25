// core/estimation/estimator_set.hpp — the estimators compiled in; add one here to make it selectable
#pragma once
#include "core/estimation/complementary.hpp"
#include <variant>

namespace balancer {

// Kalman / Madgwick join here as more alternatives (plan phase 8)
using EstimatorSet = std::variant<Complementary>;

} // namespace balancer
