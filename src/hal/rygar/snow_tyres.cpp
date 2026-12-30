// Rygar Edition's snow tyres, the host's side (src/game/include/rygar_tyres.h): the row a car gets that GT4 sells none for, and
// what the menus' scripts have to say about them.
#include <map>
#include <string>

#include "hal/game_abi.h"
#include "hal/modules.h"
#include "hal/rygar/features.h"
#include "hal/rygar/snow_tyres.h"
#include "hal/script_patch.h"
#include "hal/vspec.h"

// GT4's snow tyre is one part in five prices, whatever the car, and the disc has a row of it for each car that can buy it. A
// dearer road car's fits them all, and a save that has it on another car loads in GT4 as well: the row is GT4's own
extern "C" unsigned GT4_GAME_ABI gt4_rygar_snow_tyre(unsigned table, int sold)
{
    static const auto rows = [] {
        std::map<std::string, uint32_t> front, rear;
        std::pair<uint32_t, uint32_t> r{ 0, 0 };
        if (!hal::VspecNames("FRONTTIRE", front) || !hal::VspecNames("REARTIRE", rear) || !front.count("ft_nsx_01_m") || !rear.count("rt_nsx_01_m"))
            hal::ModuleNotApplied(hal::rygar::kId, "snow_tyres", "The game's tables have no snow tyre.");
        else
            r = { front["ft_nsx_01_m"], rear["rt_nsx_01_m"] };
        return r;
    }();
    if (sold && !hal::ModuleFeatureOn(hal::rygar::kId, "snow_tyres"))
        return 0;
    return table == 25 ? rows.first : table == 26 ? rows.second : 0;
}

namespace
{
using namespace hal::script;
// The scripts' numbers: a tyre table's stage 12, and the settings' fifth group (normal, sports, racing, dirt, snow)
const char kEnter[] = "if (limited_tire != nil) { if (riding_car.getEquipedParts(25) == 12) { return 1; } }";
const char kSettings[] = "if (tire_frame == 4) { return get_available_tire(4) != -1; }";
// The page has the kinds of the car's group, in order from the group's first: ours comes after its last
const char kChosen[] = "if (offset == 0) { if (tire_idx == 6) { tire_idx = 12; } } else { if (tire_idx == 11) { tire_idx = 12; } }";
}

bool hal::rygar::SnowTyresEnter(std::string& d)
{
    return InsertText(d, "isEquipedLimitedTire", "getEquipedParts", 0, { { "limited_tire", 0 }, { "riding_car", 1 } }, kEnter);
}
bool hal::rygar::SnowTyresSettings(std::string& d)
{
    std::string now = d;
    if (!SnowTyresEnter(now) || !InsertText(now, "is_tire_available", "get_available_tire", 0, { { "tire_frame", 0 } }, kSettings))
        return false;
    d = now;
    return true;
}
bool hal::rygar::SnowTyresArcade(std::string& d)
{
    std::string now = d;
    for (const auto& [last, add] : { std::pair("tire_type_10", "tire_racing_options.push(\"tire_type_12\");"), std::pair("tire_type_5", "tire_normal_options.push(\"tire_type_12\");") })
    {
        Function root;
        if (!Find(now, "", last, root))
            return false;
        const size_t at = After(now, root, kStringConst, Text(last), kPop);
        if (at >= root.list.size() || !InsertText(now, "", last, at, {}, add))
            return false;
    }
    Function f;
    if (!Find(now, "get_tire_index", "IsTireNormal", f))
        return false;
    // where the group's own number has been made, and not where a jump past it (a dirt or snow course's) comes in
    const size_t made = After(now, f, kBinaryOperator, Text("+"), kPop);
    if (made >= f.list.size() || !InsertText(now, "get_tire_index", "IsTireNormal", made, { { "tire_idx", 1 }, { "offset", 3 } }, kChosen))
        return false;
    d = now;
    return true;
}
