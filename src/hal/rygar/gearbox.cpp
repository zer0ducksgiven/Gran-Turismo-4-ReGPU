// The real gearboxes' side that isn't the car's: the switch, and which gearbox each car has (gearbox_data.h, from
// docs/car-gearboxes.csv). The gearboxes: src/game/include/gearbox.h; in the race: src/game/runtime/gearbox.c.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <mutex>
#include <vector>

#include "hal/game_abi.h"
#include "hal/modules.h"
#include "hal/rygar/features.h"
#include "hal/rygar/gearbox_data.h"
#include "hal/rygar/gearbox_sound.h"
#include "hal/spu2.h"

using namespace hal;

// bit 0: on; bit 1: every car, else the trial's three; bit 2: what is mistreated wears out
extern "C" int GT4_GAME_ABI gt4_gearbox_option(void)
{
    if (!ModuleFeatureOn(rygar::kId, "gearbox"))
        return 0;
    return 1 | (ModuleOptionValue(rygar::kId, "gearbox_cars") > 0 ? 2 : 0) | (ModuleOptionValue(rygar::kId, "gearbox_wear") > 0 ? 4 : 0);
}

// gearbox.h's GBX_ of a car: -1 for one not in the trial (all: every car is in it)
extern "C" int GT4_GAME_ABI gt4_gearbox_of(const char* label, int all)
{
    static constexpr const char* kTrial[] = { "s2000_a_99", "mclaren_f1_gtr_long_97", "m3_csl_03" };
    if (!label || (!all && std::none_of(std::begin(kTrial), std::end(kTrial), [&](const char* car) { return !strcmp(car, label); })))
        return -1;
    const auto end = std::end(rygar::kGearboxes);
    const auto at = std::lower_bound(std::begin(rygar::kGearboxes), end, label, [](const rygar::CarGearbox& c, const char* l) { return strcmp(c.car, l) < 0; });
    return at != end && !strcmp(at->car, label) ? int(at->gearbox) : 0;
}

// Its sound, pulled by the mix's thread
namespace
{
std::mutex g_soundLock;
rygar::GearboxSound g_sound;
rygar::GearboxSound::Wanted g_soundWanted;
uint64_t g_soundAt = 0;
bool PullSound(int16_t* out, uint32_t frames)
{
    std::lock_guard guard(g_soundLock);
    if (GetTickCount64() - g_soundAt > 120) // (paused, or the race is over)
        g_soundWanted.grind = g_soundWanted.starter = 0;
    if (g_sound.Silent() && g_soundWanted.grind <= 0 && g_soundWanted.starter <= 0)
        return false;
    static std::vector<float> made;
    made.resize(size_t(frames) * 2);
    g_sound.Render(made.data(), frames, g_soundWanted);
    for (size_t i = 0; i < made.size(); i++)
        out[i] = int16_t(std::clamp(made[i] * 26000.0f, -32000.0f, 32000.0f));
    return true;
}
}
// once a picture: what is heard now. grind, starter, left, right in 1/1000; teeth passing in a second; the engine's turns in 1000 s
extern "C" void GT4_GAME_ABI gt4_gearbox_noise(int grind, int teeth, int starter, int crank, int left, int right)
{
    static std::once_flag once;
    if (grind > 0 || starter > 0)
        std::call_once(once, [] { spu2::SetGearbox(PullSound); });
    std::lock_guard guard(g_soundLock);
    g_soundWanted = { float(grind) / 1000, float(teeth), float(starter) / 1000, float(crank) / 1000, float(left) / 1000, float(right) / 1000 };
    g_soundAt = GetTickCount64();
}
