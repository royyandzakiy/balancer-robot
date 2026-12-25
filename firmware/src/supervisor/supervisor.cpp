// supervisor/supervisor.cpp — SMF state machine: Calibrating -> Idle -> Armed -> Balancing, Fault
#include "supervisor/supervisor.hpp"
#include "rt/shared.hpp"
#include <atomic>
#include <cmath>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/smf.h>

LOG_MODULE_DECLARE(balancer, CONFIG_BALANCER_LOG_LEVEL);

namespace balancer::supervisor {

using protocol::Fault;
using protocol::Mode;
using protocol::Source;
using protocol::SupervisorState;

namespace {

struct Machine {
    struct smf_ctx ctx; // first member: SMF casts the object to it
    bool has_event;
    Event event;
    std::int64_t upright_since_ms;
};

Machine g_machine{};
std::atomic<SupervisorState> g_state{SupervisorState::Calibrating};
std::atomic<Fault> g_fault{Fault::None};
std::atomic<Mode> g_mode{Mode::Tuning};

struct k_spinlock g_setpoint_lock;
Setpoint g_requested{};
std::int64_t g_requested_at_ms = 0;

K_MSGQ_DEFINE(g_events, sizeof(Event), 8, alignof(Event));
K_THREAD_STACK_DEFINE(g_stack, CONFIG_BALANCER_SUPERVISOR_STACK_SIZE);
struct k_thread g_thread;

extern const struct smf_state kStates[];

const struct smf_state *state_of(SupervisorState state) {
    return &kStates[static_cast<int>(state)];
}

void go(Machine *m, SupervisorState next) {
    smf_set_state(SMF_CTX(m), state_of(next));
}

bool has(const Machine *m, Event event) {
    return m->has_event && m->event == event;
}

void trip(Machine *m, Fault fault) {
    g_fault.store(fault);
    LOG_WRN("fault: %s", protocol::to_string(fault).data());
    go(m, SupervisorState::Fault);
}

// --- Calibrating -----------------------------------------------------------------

void calibrating_entry(void * /*obj*/) {
    g_state.store(SupervisorState::Calibrating);
}

enum smf_state_result calibrating_run(void *obj) {
    if (rt::shared().calibrated.load()) {
        LOG_INF("gyro calibrated");
        go(static_cast<Machine *>(obj), SupervisorState::Idle);
    }
    return SMF_EVENT_HANDLED;
}

// --- Idle --------------------------------------------------------------------------

void idle_entry(void * /*obj*/) {
    g_state.store(SupervisorState::Idle);
    g_fault.store(Fault::None);
}

enum smf_state_result idle_run(void *obj) {
    auto *m = static_cast<Machine *>(obj);
    if (has(m, Event::Arm)) {
        go(m, SupervisorState::Armed);
    }
    return SMF_EVENT_HANDLED;
}

// --- Armed: waits until the robot is held upright ----------------------------------

void armed_entry(void *obj) {
    static_cast<Machine *>(obj)->upright_since_ms = -1;
    g_state.store(SupervisorState::Armed);
}

enum smf_state_result armed_run(void *obj) {
    auto *m = static_cast<Machine *>(obj);
    auto &sh = rt::shared();
    if (has(m, Event::Disarm)) {
        go(m, SupervisorState::Idle);
        return SMF_EVENT_HANDLED;
    }
    if (sh.sensor_fault.load()) {
        trip(m, Fault::SensorFailure);
        return SMF_EVENT_HANDLED;
    }
    const float pitch = sh.snapshot.read().state.pitch;
    const float arm_tilt = sh.params.read().arm_tilt;
    const std::int64_t now = k_uptime_get();
    if (std::fabs(pitch) > arm_tilt) {
        m->upright_since_ms = -1;
    } else if (m->upright_since_ms < 0) {
        m->upright_since_ms = now;
    } else if (now - m->upright_since_ms >= CONFIG_BALANCER_ARM_SETTLE_MS) {
        go(m, SupervisorState::Balancing);
    }
    return SMF_EVENT_HANDLED;
}

// --- Balancing ---------------------------------------------------------------------

void balancing_entry(void * /*obj*/) {
    g_state.store(SupervisorState::Balancing);
    rt::shared().enable.store(true);
    LOG_INF("balancing");
}

void balancing_exit(void * /*obj*/) {
    rt::shared().enable.store(false);
    rt::shared().setpoint.write({});
}

enum smf_state_result balancing_run(void *obj) {
    auto *m = static_cast<Machine *>(obj);
    auto &sh = rt::shared();
    if (has(m, Event::Disarm)) {
        go(m, SupervisorState::Idle);
    } else if (sh.sensor_fault.load()) {
        trip(m, Fault::SensorFailure);
    } else if (std::fabs(sh.snapshot.read().state.pitch) > sh.params.read().fault_tilt) {
        trip(m, Fault::Tilt);
    }
    return SMF_EVENT_HANDLED;
}

// --- Fault: motors off until disarmed ----------------------------------------------

void fault_entry(void * /*obj*/) {
    g_state.store(SupervisorState::Fault);
}

enum smf_state_result fault_run(void *obj) {
    auto *m = static_cast<Machine *>(obj);
    if (has(m, Event::Disarm)) {
        go(m, SupervisorState::Idle);
    }
    return SMF_EVENT_HANDLED;
}

// Indexed by SupervisorState
const struct smf_state kStates[] = {
    SMF_CREATE_STATE(calibrating_entry, calibrating_run, nullptr, nullptr, nullptr),
    SMF_CREATE_STATE(idle_entry, idle_run, nullptr, nullptr, nullptr),
    SMF_CREATE_STATE(armed_entry, armed_run, nullptr, nullptr, nullptr),
    SMF_CREATE_STATE(balancing_entry, balancing_run, balancing_exit, nullptr, nullptr),
    SMF_CREATE_STATE(fault_entry, fault_run, nullptr, nullptr, nullptr),
};

void forward_setpoint() {
    Setpoint setpoint{};
    if (g_state.load() == SupervisorState::Balancing) {
        const k_spinlock_key_t key = k_spin_lock(&g_setpoint_lock);
        if (k_uptime_get() - g_requested_at_ms <= CONFIG_BALANCER_SETPOINT_TIMEOUT_MS) {
            setpoint = g_requested;
        }
        k_spin_unlock(&g_setpoint_lock, key);
    }
    rt::shared().setpoint.write(setpoint);
}

void run(void * /*p1*/, void * /*p2*/, void * /*p3*/) {
    smf_set_initial(SMF_CTX(&g_machine), state_of(SupervisorState::Calibrating));
    for (;;) {
        Event event{};
        while (k_msgq_get(&g_events, &event, K_NO_WAIT) == 0) {
            g_machine.has_event = true;
            g_machine.event = event;
            (void)smf_run_state(SMF_CTX(&g_machine));
        }
        g_machine.has_event = false;
        (void)smf_run_state(SMF_CTX(&g_machine));
        forward_setpoint();
        k_msleep(CONFIG_BALANCER_SUPERVISOR_PERIOD_MS);
    }
}

} // namespace

void start() {
    k_thread_create(&g_thread, g_stack, K_THREAD_STACK_SIZEOF(g_stack), run, nullptr, nullptr, nullptr,
        CONFIG_BALANCER_SUPERVISOR_PRIORITY, K_FP_REGS, K_NO_WAIT);
    k_thread_name_set(&g_thread, "supervisor");
}

int post(Event event) {
    return k_msgq_put(&g_events, &event, K_NO_WAIT) == 0 ? 0 : -ENOMSG;
}

SupervisorState state() {
    return g_state.load();
}
Fault fault() {
    return g_fault.load();
}
Mode mode() {
    return g_mode.load();
}

void set_mode(Mode mode) {
    const k_spinlock_key_t key = k_spin_lock(&g_setpoint_lock);
    g_mode.store(mode);
    g_requested = {};
    g_requested_at_ms = 0;
    k_spin_unlock(&g_setpoint_lock, key);
}

bool submit_setpoint(const Setpoint &setpoint, Source source) {
    const k_spinlock_key_t key = k_spin_lock(&g_setpoint_lock);
    const bool allowed = protocol::may_set_setpoint(g_mode.load(), source);
    if (allowed) {
        g_requested = setpoint;
        g_requested_at_ms = k_uptime_get();
    }
    k_spin_unlock(&g_setpoint_lock, key);
    return allowed;
}

} // namespace balancer::supervisor
