#pragma once
#include <atomic>

namespace hal
{
// One sleeper, many producers (the DMA walker; the EE thread's race waits). A producer changes what
// the sleeper checks, then nudges: a nudge before Arm prevents the sleep, one after Arm signals the
// sleeper's event. The sleeper checks again after Disarm, timeout or not.
class WakeGate
{
    enum State { Idle, Waiting, Pending };
    std::atomic<State> state{Idle};

public:
    bool Nudge() { return state.exchange(Pending) == Waiting; }
    bool Arm() { return state.exchange(Waiting) == Idle; }
    void Disarm() { state.exchange(Idle); }
};
}
