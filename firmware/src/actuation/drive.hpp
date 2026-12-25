// actuation/drive.hpp — the two wheel motors behind aliases motor-left / motor-right
#pragma once
#include "core/types.hpp"

namespace balancer::actuation {

class Drive {
  public:
    bool ready() const;
    void set(const MotorCommand &command);
    void stop() { set({}); }
};

} // namespace balancer::actuation
