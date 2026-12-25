// supervisor/supervisor.hpp — modes, arming, safety, and who owns the setpoint
#pragma once
#include "core/protocol/messages.hpp"
#include "core/types.hpp"

namespace balancer::supervisor {

enum class Event : std::uint8_t {
    Arm,
    Disarm,
};

void start();

// Queued and handled on the supervisor thread; -ENOMSG when the queue is full
int post(Event event);

protocol::SupervisorState state();
protocol::Fault fault();
protocol::Mode mode();

// Also drops the current setpoint, so a mode change never inherits motion
void set_mode(protocol::Mode mode);

// Accepted only from the source the mode allows. The supervisor forwards it to the control loop
// while balancing and replaces it with zero once it is older than the setpoint timeout.
bool submit_setpoint(const Setpoint &setpoint, protocol::Source source);

} // namespace balancer::supervisor
