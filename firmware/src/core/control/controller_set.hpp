// core/control/controller_set.hpp — the controllers compiled in, selectable at runtime by index
#pragma once
#include "core/control/cascade_pid.hpp"
#include "core/control/pitch_pid.hpp"
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <variant>

namespace balancer {

// Adding a controller: write a type that satisfies ControllerConcept and append it here. The index
// is the protocol's controller id, so only ever append. LQR / MPC join in plan phase 8.
using ControllerSet = std::variant<CascadePid, PitchPid>;

inline constexpr std::size_t kControllerCount = std::variant_size_v<ControllerSet>;

namespace detail {
template <std::size_t... I>
constexpr auto controller_names(std::index_sequence<I...> /*unused*/) {
    return std::array<std::string_view, sizeof...(I)>{std::variant_alternative_t<I, ControllerSet>::kName...};
}
template <std::size_t... I>
constexpr auto controller_factories(std::index_sequence<I...> /*unused*/) {
    return std::array<ControllerSet (*)(), sizeof...(I)>{
        +[]() -> ControllerSet { return std::variant_alternative_t<I, ControllerSet>{}; }...};
}
} // namespace detail

inline constexpr auto kControllerNames = detail::controller_names(std::make_index_sequence<kControllerCount>{});

// A freshly constructed controller of the given index, or nullopt for an unknown index
inline std::optional<ControllerSet> make_controller(std::size_t index) {
    static constexpr auto kFactories = detail::controller_factories(std::make_index_sequence<kControllerCount>{});
    if (index >= kFactories.size()) {
        return std::nullopt;
    }
    return kFactories[index]();
}

constexpr std::optional<std::size_t> controller_index(std::string_view name) {
    for (std::size_t i = 0; i < kControllerNames.size(); ++i) {
        if (kControllerNames[i] == name) {
            return i;
        }
    }
    return std::nullopt;
}

} // namespace balancer
