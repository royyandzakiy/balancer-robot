// actuation/actuator.hpp — auxiliary actuator (arm, servo, light...), empty until the hardware is chosen
#pragma once
#include <concepts>
#include <cstdint>

namespace balancer::actuation {

// What the commands layer will send; extend when the actuator exists (plan: Actuator stub)
struct ActuatorCommand {
    std::uint8_t channel = 0;
    float value = 0.0f; // normalised, meaning depends on the actuator
};

template <typename T>
concept ActuatorConcept = requires(T &act, const ActuatorCommand &cmd) {
    { act.init() } -> std::same_as<int>;
    { act.apply(cmd) } -> std::same_as<int>;
    { act.stop() } -> std::same_as<void>;
};

// Accepts everything, does nothing. Replace with a real backend chosen at compile time.
struct NullActuator {
    int init() { return 0; }
    int apply(const ActuatorCommand & /*cmd*/) { return 0; }
    void stop() {}
};

static_assert(ActuatorConcept<NullActuator>);

using Actuator = NullActuator;

} // namespace balancer::actuation
