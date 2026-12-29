// Extended Grid's championships (src/game/include/grid_ext.h): the drivers past the sixth of one that is left half way. GT4's
// block for it on the memory card holds six, so the rest go beside the card with what else goes with a save
// (hal/rygar/storage.h): [grid], with the series, a check value of the card's block, and a line for each driver.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "hal/game_abi.h"
#include "game/include/grid_ext.h"
#include "hal/rygar/storage.h"
#include "host/log.h"

namespace
{
constexpr const char* kSection = "grid";
// The card's block: the series' name at +8, in use +0x28, the round +0x29, the first race +0x2A, and from +0x30 the six drivers
// { car, paint, points }, 16 bytes each. The check value says that the drivers kept belong to this very block: the save may be
// another one, or have gone on without them (an earlier version of the port).
constexpr int kSeries = 8, kSeriesSize = 0x20, kRound = 0x29, kDrivers = 0x30, kDriversSize = 6 * 16;

std::string Series(const char* block) { return std::string(block + kSeries, strnlen(block + kSeries, kSeriesSize)); }
std::string Check(const char* block)
{
    uint32_t h = 2166136261u;
    const auto add = [&](const char* at, size_t n) {
        for (size_t i = 0; i < n; i++)
            h = (h ^ uint8_t(at[i])) * 16777619u;
    };
    const std::string series = Series(block);
    add(series.data(), series.size()), add(block + kRound, 2), add(block + kDrivers, kDriversSize);
    char text[12];
    snprintf(text, sizeof text, "%08X", h);
    return text;
}
std::string Key(size_t i) // driver07 is the seventh
{
    char text[16];
    snprintf(text, sizeof text, "driver%02zu", i + 1 + GT4_GRID_GAME);
    return text;
}
std::vector<Gt4ChampDriver> g_drivers; // (the game's thread alone asks)
}

extern "C" void GT4_GAME_ABI gt4_champ_keep(const void* block, const Gt4ChampDriver* driver)
{
    if (!driver)
        g_drivers.clear();
    else
        g_drivers.push_back(*driver);
    std::map<std::string, std::string> kept;
    if (block && !g_drivers.empty())
    {
        kept = { { "series", Series(static_cast<const char*>(block)) }, { "check", Check(static_cast<const char*>(block)) } };
        for (size_t i = 0; i < g_drivers.size(); i++)
        {
            char text[48];
            snprintf(text, sizeof text, "%016llX,%d,%d", static_cast<unsigned long long>(g_drivers[i].car), g_drivers[i].paint, g_drivers[i].points);
            kept[Key(i)] = text;
        }
    }
    if (!kept.empty() || !hal::rygar::KeptSection(kSection).empty())
        hal::rygar::KeepSection(kSection, kept);
}

extern "C" int GT4_GAME_ABI gt4_champ_kept(const void* block, int most)
{
    g_drivers.clear();
    const std::map<std::string, std::string> kept = hal::rygar::KeptSection(kSection);
    const auto check = kept.find("check");
    if (most <= 0 || check == kept.end())
        return 0;
    if (check->second != Check(static_cast<const char*>(block)))
    {
        Log("championship: the drivers kept for %s are another save's: six go on", Series(static_cast<const char*>(block)).c_str());
        return 0;
    }
    for (size_t i = 0; i < size_t(std::min(most, GT4_GRID_MAX - GT4_GRID_GAME)); i++)
    {
        const auto at = kept.find(Key(i));
        unsigned long long car = 0;
        Gt4ChampDriver d{};
        if (at == kept.end() || sscanf(at->second.c_str(), "%llx,%d,%d", &car, &d.paint, &d.points) != 3)
            break;
        d.car = static_cast<long long>(car);
        g_drivers.push_back(d);
    }
    return int(g_drivers.size());
}

extern "C" void GT4_GAME_ABI gt4_champ_driver(int i, Gt4ChampDriver* to)
{
    *to = i >= 0 && size_t(i) < g_drivers.size() ? g_drivers[size_t(i)] : Gt4ChampDriver{ -1, 0, 0 };
}
