#pragma once
// Rygar Edition's features and options (docs/RYGAR-EDITION-PLAN.md): gt4.ini rygar turns them all off together, rygar_off
// lists the ones turned off (comma-separated keys), rygar_<option> holds each number. The launcher's page is made from this
// file by tools/module_features.py (launcher/GT4Launcher/wwwroot/module_features.js): run it after changing a row here.
// GT4_RYGAR, GT4_RYGAR_OFF and GT4_RYGAR_<OPTION> override them for test runs.
#include "hal/modules.h"

namespace hal::rygar
{
inline constexpr const char* kId = "rygar";
inline constexpr ModuleFeature kFeatures[] = {
    { "qualifying", "Race weekend", "Qualifying", "A session alone on the track sets the grid. Without a time you start last.", "race" },
    { "start_types", "Race weekend", "Cup start types", "Beginner cups stand on the grid; open cars and wagons roll off at 30 km/h.", "race" },
    { "penalties", "Rules", "Penalties", "Time lost for contact, walls, cones and leaving the track with all four wheels.", "race" },
    { "disqualification", "Rules", "Disqualification", "A very hard impact ends your race.", "race" },
    { "payouts", "Economy", "Higher payouts", "The top three are paid more, the others nothing.", "race" },
    { "beginner_wear", "Economy", "No wear in Beginner events", "Beginner races use no fuel and no tyres.", "start" },
};
inline constexpr ModuleOption kOptions[] = {
    { "penalty_s", "penalties", "Length", "How long a penalty lasts.", "s", 1, 10, 1, 5 },
    { "dq_g", "disqualification", "Impact", "The force that ends your race.", "g", 4, 12, 0.5, 6 },
    { "payout", "payouts", "Multiplier", "What the top three are paid, against GT4's prizes.", "x", 1, 3, 0.1, 1.5 },
};
}
