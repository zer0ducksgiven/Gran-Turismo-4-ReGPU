#include "mirrors.h"

#include <atomic>
#include <cmath>
#include <cstdlib>

#include <windows.h>

#include "host/settings.h"

namespace
{
std::atomic<ULONGLONG> g_wantedAt{ 0 }, g_drawnAt{ 0 };
bool g_drawing = false; // (the game's thread alone)
}

namespace mirrors
{
void Wanted() { g_wantedAt = GetTickCount64(); }
bool Drawn()
{
    const ULONGLONG at = g_drawnAt.load();
    return at && GetTickCount64() - at < 10000;
}
}

extern "C" int GT4_GAME_ABI gt4_cabin_mirror(int view, unsigned step)
{
    if (!GetSettings().cockpitMirrors || !g_wantedAt.load() || GetTickCount64() - g_wantedAt.load() > 500)
        return 0;
    // once a step: not for the pictures between two steps, nor each screen or eye
    static unsigned last = ~0u;
    static ULONGLONG at = 0;
    g_drawing = view <= 0 && (step != last || GetTickCount64() - at > 60);
    if (g_drawing)
        last = step, at = GetTickCount64(), g_drawnAt = at;
    return g_drawing ? 2 : 1;
}
extern "C" void GT4_GAME_ABI gt4_cabin_mirror_rect(float* r)
{
    r[0] = float(mirrors::kLeft), r[1] = float(mirrors::kTop), r[2] = float(mirrors::kWide), r[3] = float(mirrors::kHigh);
}
extern "C" void GT4_GAME_ABI gt4_cabin_mirror_projection(float* p)
{
    if (!g_drawing)
        return;
    p[0] = std::copysign(1.0f / mirrors::kTanX, p[0]), p[5] = std::copysign(1.0f / mirrors::kTanY, p[5]);
}
extern "C" void GT4_GAME_ABI gt4_cabin_mirror_done(void) { g_drawing = false; }
extern "C" int GT4_GAME_ABI gt4_cabin_mirror_model(int model, int own) { return !g_drawing ? model : own ? 0 : 1; }
