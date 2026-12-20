#pragma once
#include <atomic>

namespace hal
{
// One DMA walker, many producers. A nudge before Arm prevents sleeping.
// A nudge after Arm signals the event. The walker always rescans the
// channels after Disarm, including on timeout.
class DmaWake
{
    enum State { Idle, Waiting, Pending };
    std::atomic<State> state{Idle};

public:
    bool Nudge() { return state.exchange(Pending) == Waiting; }
    bool Arm() { return state.exchange(Waiting) == Idle; }
    void Disarm() { state.exchange(Idle); }
};
}
