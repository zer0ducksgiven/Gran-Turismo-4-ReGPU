// A switch tried on and off within one run (a test aid). GT4_AB=NAME turns the switch NAME over every 16 pictures; the
// presenter (the Mac's GPU layer with GT4_SDL_GPUTIME=1) logs the GPU's time a picture of either side and their difference, block against block, so a
// machine that warms up, or another part of the course, counts for both alike. Otherwise NAME=0, 1 as any switch.
#pragma once
#include <atomic>
#include <cstdlib>
#include <cstring>

namespace host::ab
{
inline std::atomic<unsigned> picture{ 0 };
inline const char* const name = getenv("GT4_AB");
inline bool Phase() { return (picture.load(std::memory_order_relaxed) >> 4) & 1; }
// 0, 1 as set or by default; 2: the one under test
inline int Mode(const char* n, bool def)
{
    if (name && !strcmp(name, n))
        return 2;
    const char* e = getenv(n);
    return e ? atoi(e) != 0 : def;
}
}
#define GT4_AB_SWITCH(n, def) ([] { static const int v = host::ab::Mode(n, def); return v == 2 ? host::ab::Phase() : v != 0; }())
