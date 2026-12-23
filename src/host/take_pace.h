#pragma once
// GT4_ARCH_PACE (src/host/presenter.cpp): when the renderer may take the next frame under max_fps.
// A GCRA cap on the takes: each is due a period after the one before, or after its own take if that was late,
// and may come up to kLead periods early, but never more than `slack` sooner than a period after the last
// take. A frame left waiting by the cap's grid is so taken a little sooner each time until none waits; the
// rate stays the cap's, plus kLead frames once, however far ahead the game runs.
#include <algorithm>
#include <chrono>

namespace host
{
struct TakePace
{
    using Clock = std::chrono::steady_clock;
    static constexpr int kLead = 4;
    Clock::time_point due{};
    // `took`: the last take; `period`: the cap's. The earliest the next take may come.
    Clock::time_point Next(Clock::time_point took, std::chrono::nanoseconds period)
    {
        const auto slack = std::min<std::chrono::nanoseconds>(std::chrono::milliseconds(2), period / 4);
        due = std::max(due, took) + period;
        return std::max(due - kLead * period, took + period - slack);
    }
};
} // namespace host
