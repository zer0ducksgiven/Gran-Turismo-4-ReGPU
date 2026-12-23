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

// Opt in only when explicitly requested by name (not inherited from GT4_ARCH_OPT).
inline bool Explicit(const char* overrideName)
{
    const char* value = getenv(overrideName);
    return value && atoi(value) == 1;
}

// Unknown topology keeps the normal policy. An explicit wait or worker
// setting takes precedence at each call site.
struct Policy
{
    unsigned spins;
    int watchUs;
    double awakeMs;
    int textureWorkerLimit;
};
constexpr Policy ForCores(unsigned cores)
{
    if (cores && cores <= 2)
        return {2000, 0, 0, 0};
    if (cores && cores <= 4)
        return {2000, 0, 0, 1};
    return {20000, 200, 1, 8};
}
unsigned AvailableCores();
constexpr unsigned RenderHelpers(unsigned cores, unsigned automatic)
{
    if (cores && cores <= 2)
        return 0;
    if (cores && cores <= 4 && automatic > 1)
        return 1;
    return automatic;
}
const Policy& Scheduling();
}
