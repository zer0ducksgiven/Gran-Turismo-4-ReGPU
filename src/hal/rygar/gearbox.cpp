// The real gearboxes' side that isn't the car's: the switch, and which gearbox each car has (gearbox_data.h, from
// docs/car-gearboxes.csv). The gearboxes: src/game/include/gearbox.h; in the race: src/game/runtime/gearbox.c.
#include <algorithm>
#include <cstring>
#include <iterator>

#include "hal/game_abi.h"
#include "hal/modules.h"
#include "hal/rygar/features.h"
#include "hal/rygar/gearbox_data.h"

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
