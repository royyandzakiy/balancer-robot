// test_codec.cpp — CBOR requests through comms::handle_request, as the BLE service sees them
#include "comms/codec.hpp"
#include "core/params/params.hpp"
#include "robot_fixture.hpp"
#include <array>
#include <cerrno>
#include <vector>
#include <zcbor_decode.h>
#include <zephyr/ztest.h>

using balancer::comms::handle_request;
using balancer::protocol::Source;

namespace {

struct Captured {
    std::vector<std::vector<std::uint8_t>> responses;
};

void capture(std::span<const std::uint8_t> response, void *ctx) {
    static_cast<Captured *>(ctx)->responses.emplace_back(response.begin(), response.end());
}

Captured request(std::initializer_list<std::uint8_t> bytes) {
    Captured out;
    const std::vector<std::uint8_t> buffer(bytes);
    handle_request(buffer, Source::Ble, capture, &out);
    return out;
}

// Opens the response array and checks [id, status]; leaves the state on the first result
void expect_header(
    zcbor_state_t *state, const std::vector<std::uint8_t> &response, std::uint32_t id, std::int32_t status) {
    zcbor_new_decode_state(state, 3, response.data(), response.size(), 1, nullptr, 0);
    std::uint32_t got_id = 0;
    std::int32_t got_status = 0;
    zassert_true(zcbor_list_start_decode(state));
    zassert_true(zcbor_uint32_decode(state, &got_id));
    zassert_true(zcbor_int32_decode(state, &got_status));
    zassert_equal(got_id, id);
    zassert_equal(got_status, status, "status %d", got_status);
}

void before(void * /*fixture*/) {
    fixture::reset_robot();
}

} // namespace

ZTEST_SUITE(codec, nullptr, nullptr, before, nullptr, nullptr);

ZTEST(codec, test_hello_reports_protocol_version) {
    const auto out = request({0x81, 0x01}); // [1]
    zassert_equal(out.responses.size(), 1U);
    zcbor_state_t state[3];
    expect_header(state, out.responses[0], 1, 0);
    std::uint32_t version = 0;
    zassert_true(zcbor_uint32_decode(state, &version));
    zassert_equal(version, balancer::protocol::kVersion);
}

ZTEST(codec, test_param_set_accepts_float64_and_int) {
    // [8, 10, 12.5] with 12.5 as float64, as Python's cbor2 sends it
    auto out = request({0x83, 0x08, 0x0a, 0xfb, 0x40, 0x29, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    zcbor_state_t state[3];
    expect_header(state, out.responses[0], 8, 0);
    zassert_equal(*balancer::commands::param_get(10), 12.5f);

    out = request({0x83, 0x08, 0x0a, 0x18, 0x1e}); // [8, 10, 30]
    expect_header(state, out.responses[0], 8, 0);
    zassert_equal(*balancer::commands::param_get(10), 30.0f);
}

ZTEST(codec, test_param_get_returns_value) {
    const auto out = request({0x82, 0x07, 0x0a}); // [7, 10] pitch.kp
    zcbor_state_t state[3];
    expect_header(state, out.responses[0], 7, 0);
    std::uint32_t id = 0;
    float value = 0.0f;
    zassert_true(zcbor_uint32_decode(state, &id));
    zassert_true(zcbor_float32_decode(state, &value));
    zassert_equal(id, 10U);
    zassert_equal(value, balancer::Params{}.pitch.kp);
}

ZTEST(codec, test_param_list_emits_one_response_per_param) {
    const auto out = request({0x81, 0x0a}); // [10]
    zassert_equal(out.responses.size(), balancer::kParamTable.size());
}

ZTEST(codec, test_errors) {
    zcbor_state_t state[3];
    expect_header(state, request({0xff}).responses[0], 0, -EBADMSG);                        // not CBOR
    expect_header(state, request({0x81, 0x18, 0x63}).responses[0], 99, -ENOTSUP);           // [99]
    expect_header(state, request({0x81, 0x05}).responses[0], 5, -EINVAL);                   // [5] drive without args
    expect_header(state, request({0x82, 0x07, 0x19, 0x27, 0x0f}).responses[0], 7, -ENOENT); // [7, 9999]
}

ZTEST(codec, test_arm_and_status) {
    zcbor_state_t state[3];
    expect_header(state, request({0x81, 0x02}).responses[0], 2, 0); // [2] arm
    zassert_true(fixture::wait_for(balancer::protocol::SupervisorState::Balancing, K_SECONDS(1)));

    const auto out = request({0x81, 0x0c}); // [12] status
    expect_header(state, out.responses[0], 12, 0);
    std::uint32_t supervisor_state = 0;
    zassert_true(zcbor_uint32_decode(state, &supervisor_state));
    zassert_equal(supervisor_state, static_cast<std::uint32_t>(balancer::protocol::SupervisorState::Balancing));
}
