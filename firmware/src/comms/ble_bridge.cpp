// comms/ble_bridge.cpp — BLE command writes go through the codec, responses go back as notifications
#include "comms/ble_gatt.h"
#include "comms/codec.hpp"
#include <span>

namespace {

void notify_response(std::span<const std::uint8_t> response, void * /*ctx*/) {
    (void)balancer_ble_send_response(response.data(), static_cast<std::uint16_t>(response.size()));
}

} // namespace

extern "C" void balancer_ble_on_command(const std::uint8_t *data, std::uint16_t len) {
    balancer::comms::handle_request(
        std::span<const std::uint8_t>(data, len), balancer::protocol::Source::Ble, notify_response, nullptr);
}
