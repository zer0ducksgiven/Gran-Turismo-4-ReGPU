#pragma once
// How the credits of a trial's cups go over to the player's on the page after it: as a race's prize does (GT4's
// share/prize_action.ad: onPrizeCheck, makePrizeFast, makePrizeSlow).
#include <algorithm>

namespace hal::rygar
{
struct PrizeCount
{
    static constexpr int kUnit = 10;
    int left = 0, unit = kUnit; // credits still to go over, and how many go at a time

    void Fast() // a button goes down: the largest power of ten there is still room for
    {
        while (left > unit)
            unit *= 10;
        Fit();
    }
    void Slow() { unit = kUnit; } // and up again
    int Step()
    {
        left = std::max(0, left - unit);
        Fit();
        return left;
    }

private:
    void Fit()
    {
        while (left < unit && unit > 1)
            unit /= 10;
    }
};
}
