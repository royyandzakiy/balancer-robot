// sensing/wheels.hpp — wheel encoders behind aliases qdec-left / qdec-right, optional
#pragma once
#include "core/types.hpp"
#include <array>

namespace balancer::sensing {

// Quadrature decoders report an angle that may wrap (the ESP32 PCNT counts to its limit), so the
// readings are unwrapped into a continuous angle, assuming less than half a turn per sample.
// Without both aliases in the devicetree read() returns valid = false and the robot balances
// without odometry.
class Wheels {
    std::array<float, 2> m_last_deg{};
    std::array<float, 2> m_unwrapped_rad{};
    bool m_primed = false;

  public:
    static bool present();
    WheelSample read();
};

} // namespace balancer::sensing
