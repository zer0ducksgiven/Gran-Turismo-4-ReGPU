#include "hal/arch_opt.h"
#include "hal/wake_gate.h"
#include "host/take_pace.h"
#include <cassert>
#include <cstdint>
#include <memory>

int main()
{
    using hal::arch::RenderHelpers;
    static_assert(RenderHelpers(0, 3) == 3 && RenderHelpers(8, 3) == 3);
    static_assert(RenderHelpers(1, 1) == 0 && RenderHelpers(2, 3) == 0);
    static_assert(RenderHelpers(3, 3) == 1 && RenderHelpers(4, 1) == 1);

    // Every ordering of a nudge relative to the walker's sleep window.
    hal::WakeGate wake;
    assert(!wake.Nudge()); // before arm: consume on next poll without sleeping
    assert(!wake.Nudge());
    assert(!wake.Arm());
    wake.Disarm();
    assert(wake.Arm());
    assert(wake.Nudge()); // already armed: wake the walker once
    assert(!wake.Nudge());
    wake.Disarm();
    assert(wake.Arm());
    wake.Disarm(); // timeout
    assert(!wake.Nudge());
    assert(!wake.Arm());
    wake.Disarm();

    // Take pacing: a game a frame ahead of the cap's grid is caught up with, a late game is followed, and a game
    // ahead by any amount gets the cap's rate.
    {
        using namespace std::chrono;
        using T = host::TakePace::Clock::time_point;
        const nanoseconds period(1'000'000'000LL / 60);
        // The game's frames ready one a period apart, `ahead` of the takes; take(i) is when frame i is taken.
        const auto run = [&](nanoseconds ready0, nanoseconds every, int frames, auto check) {
            host::TakePace pace;
            T took{}, allowed{};
            for (int i = 0; i < frames; i++)
            {
                const T ready = T{} + ready0 + i * every;
                took = std::max(allowed, ready);
                check(i, took, ready);
                allowed = pace.Next(took, period);
                assert(allowed > took);
            }
        };
        // Frames all there from the start (a game far ahead): never sooner than the cap's grid plus the lead.
        run(nanoseconds(0), nanoseconds(0), 600, [&](int i, T took, T) { assert(took - T{} >= i * period - host::TakePace::kLead * period); });
        // A game a frame ahead at the cap's rate: the waiting is gone within some 40 frames, and stays so.
        run(-period, period, 600, [&](int i, T took, T ready) { assert(i < 40 || took - ready < microseconds(1)); });
        // A late game (59.94 Hz): every frame taken when it is there.
        run(nanoseconds(0), nanoseconds(16'683'350), 600, [&](int, T took, T ready) { assert(took == ready); });
        // Takes never closer together than a period less the slack.
        run(nanoseconds(0), nanoseconds(0), 100, [&, last = T{} - period](int, T took, T) mutable { assert(took - last >= period - milliseconds(2)); last = took; });
    }
}
