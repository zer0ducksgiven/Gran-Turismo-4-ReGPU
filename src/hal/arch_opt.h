#pragma once
#include <cstdlib>

namespace hal::arch
{
// Opt in for differential testing. Each path can be isolated or excluded.
inline bool Enabled(const char* overrideName)
{
    const char* value = getenv(overrideName);
    if (!value)
        value = getenv("GT4_ARCH_OPT");
    return value && atoi(value) == 1;
}

// Unknown topology keeps the normal policy. An explicit wait or worker
// setting takes precedence at each call site.
struct Policy
{
    unsigned spins;
    int watchUs;
    double awakeMs;
    bool inlineVu;
};
constexpr Policy ForCores(unsigned cores)
{
    if (cores && cores <= 2)
        return {2000, 0, 0, true};
    if (cores && cores <= 4)
        return {2000, 0, 0, false};
    return {20000, 200, 1, false};
}
const Policy& Scheduling();
}
