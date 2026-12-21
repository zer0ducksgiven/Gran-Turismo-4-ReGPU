// Rygar Edition, the host's side for the game's code (src/game/include/rygar.h): which rules a race gets, what it pays, its
// rows in the RACE table, and the maps of the road its track limits are judged by.
#include "hal/game_abi.h"
#include "hal/low_memory.h"

#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "game/include/rygar_rules.h"
#include "hal/modules.h"
#include "hal/rygar/features.h"
#include "hal/rygar/road_data.h"
#include "hal/rygar/road_map.h"
#include "hal/rygar/scope.h"
#include "hal/rygar/storage.h"
#include "hal/vspec.h"
#include "host/log.h"

namespace
{
using namespace hal;
bool On(const char* key) { return ModuleFeatureOn(rygar::kId, key); }
double Option(const char* key) { return ModuleOptionValue(rygar::kId, key); }

// What the switches and sliders say now, whatever race it is
struct Rules
{
    bool qualifying, starts, payouts;
    int penalty, dq, payout; // seconds, tenths of a g, tenths
};
Rules Now()
{
    return { On("qualifying"), On("start_types"), On("payouts"), On("penalties") ? int(Option("penalty_s")) : 0,
        On("disqualification") ? int(std::lround(Option("dq_g") * 10)) : 0, int(std::lround(Option("payout") * 10)) };
}
std::mutex g_lock;
std::optional<Rules> g_season; // a championship's, as they were when it began
Rules Current()
{
    std::lock_guard guard(g_lock);
    return g_season ? *g_season : Now();
}
EventInfo Of(const char* race) { return race ? EventOf(std::string_view(race, strnlen(race, 64))) : EventInfo(); }

// The rows of the Beginner hall's races, by key
const std::set<uint32_t>& BeginnerRows()
{
    static const std::set<uint32_t> rows = [] {
        std::set<uint32_t> keys;
        std::map<std::string, uint32_t> names;
        VspecNames("RACE", names);
        for (const auto& [name, key] : names)
            if (rygar::WearOffFor(EventOf(name)))
                keys.insert(key);
        for (const SpecIIEvent& e : SpecIIEvents()) // (Spec II's come under codes of ours)
            for (int round = 1; round <= int(e.pools.size()); round++)
            {
                char number[8];
                snprintf(number, sizeof number, "_%04d", round);
                if (const std::string name = e.series + number; rygar::WearOffFor(EventOf(name)))
                    keys.insert(VspecNewKey(name));
            }
        Log("rygar: no fuel or tyre wear in %zu Beginner races", keys.size());
        return keys;
    }();
    return rows;
}

template <class T> T At(const void* p, int offset)
{
    T v;
    memcpy(&v, static_cast<const uint8_t*>(p) + offset, sizeof v);
    return v;
}
const uint8_t* Pointer(const void* p, int offset) { return reinterpret_cast<const uint8_t*>(uintptr_t(At<uint32_t>(p, offset))); }
}

extern "C" int GT4_GAME_ABI gt4_rygar_feature(const char* key) { return On(key); }

// A championship's rules are those it began with, also when it goes on from a save another day (rygar.ini, [season])
extern "C" void GT4_GAME_ABI gt4_rygar_championship(int on, const char* race)
{
    std::optional<Rules> season;
    if (on)
    {
        season = Now();
        const std::string series = Of(race).series;
        const std::vector<std::pair<const char*, int>> all = { { "qualifying", season->qualifying }, { "start_types", season->starts }, { "payouts", season->payouts },
            { "penalty_s", season->penalty }, { "dq_tenths", season->dq }, { "payout_tenths", season->payout } };
        std::map<std::string, std::string> kept = rygar::KeptSection("season");
        if (on == 2 && ModuleOn(rygar::kId) && kept["series"] == series)
        {
            const auto number = [&](const char* key, int normal) { const auto at = kept.find(key); return at == kept.end() ? normal : atoi(at->second.c_str()); };
            *season = { number("qualifying", 0) != 0, number("start_types", 0) != 0, number("payouts", 0) != 0, number("penalty_s", 0), number("dq_tenths", 0), number("payout_tenths", 10) };
            Log("rygar: championship %s goes on with the rules it began with", series.c_str());
        }
        else if (ModuleOn(rygar::kId))
        {
            kept = { { "series", series } };
            for (const auto& [key, value] : all)
                kept[key] = std::to_string(value);
            rygar::KeepSection("season", kept);
        }
    }
    std::lock_guard guard(g_lock);
    g_season = season;
}

extern "C" void GT4_GAME_ABI gt4_rygar_rules(const char* race, Gt4RygarRules* to)
{
    const EventInfo e = Of(race);
    const Rules r = Current();
    const bool judged = rygar::PenaltiesFor(e);
    to->penalties = judged ? r.penalty : 0;
    to->dq = judged ? r.dq : 0;
    to->start = r.starts ? rygar::StartFor(e) : 0;
    to->qualifying = r.qualifying && rygar::QualifyingFor(e);
    static const int start = [] { char v[4]; return GetEnvironmentVariableA("GT4_RYGAR_START", v, sizeof v) ? atoi(v) : 0; }(); // tests: every race's
    if (start)
        to->start = start;
    static const bool judge = [] { char v[4]; return GetEnvironmentVariableA("GT4_RYGAR_JUDGE", v, sizeof v) && v[0] == '1'; }();
    to->judge = judge;
    static std::string said;
    char text[160];
    snprintf(text, sizeof text, "rygar: %.32s: penalties %d s, disqualification %d.%d g, start %s, qualifying %s", race ? race : "?", to->penalties, to->dq / 10,
        to->dq % 10, to->start == 1 ? "rolling" : to->start == 2 ? "standing" : "the course's", to->qualifying ? "on" : "off");
    std::lock_guard guard(g_lock);
    if (said != text && ModuleOn(rygar::kId))
        Log("%s", (said = text).c_str());
}

extern "C" int GT4_GAME_ABI gt4_rygar_prize(const char* race, int credits, unsigned place)
{
    const Rules r = Current();
    return r.payouts && rygar::PayoutFor(Of(race)) ? int(rygar_prize(credits, place, r.payout)) : credits;
}
extern "C" int GT4_GAME_ABI gt4_rygar_bonus(const char* race, int credits)
{
    const Rules r = Current();
    return r.payouts && rygar::PayoutFor(Of(race)) ? int(rygar_times(credits, r.payout)) : credits;
}

// RACE +0x6B: tyre wear in three bytes, +0x6E: fuel use in five (0: none)
extern "C" void GT4_GAME_ABI gt4_rygar_race_row(unsigned key, void* row)
{
    if (On("beginner_wear") && BeginnerRows().count(key))
        memset(static_cast<uint8_t*>(row) + 0x6B, 0, 8);
}

extern "C" void GT4_GAME_ABI gt4_rygar_log(const char* what, const char* reason, float number, float limit)
{
    Log("rygar: %s: %s (%.2f, limit %.2f)", what, reason, number, limit);
}

// The map of the course the race is on. The author's drawn limits where there are some of this very mesh, else the map made
// from the mesh (road_map.h). Kept by the mesh's check value: a course is loaded again for every race on it.
extern "C" const unsigned char* GT4_GAME_ABI gt4_rygar_road(const void* runway, int* triangles)
{
    *triangles = 0;
    if (!runway || memcmp(runway, "RNW4", 4))
        return nullptr;
    rygar::RoadMesh m;
    m.checkpoints = Pointer(runway, 0x60), m.checkpointCount = At<uint16_t>(runway, 0x3C);
    m.vertices = reinterpret_cast<const float*>(Pointer(runway, 0x74)), m.vertexCount = At<uint16_t>(runway, 0x46);
    m.triangles = Pointer(runway, 0x78), m.triangleCount = At<uint16_t>(runway, 0x48);
    m.boxes = reinterpret_cast<const float*>(m.checkpoints - 96);
    if (!m.triangles || !m.triangleCount)
        return nullptr;
    const uint32_t hash = rygar::RoadMeshHash(m.triangles, m.triangleCount);
    static std::map<std::pair<uint32_t, int>, rygar::RoadMap> maps;
    const auto [at, fresh] = maps.try_emplace({ hash, m.triangleCount });
    rygar::RoadMap& map = at->second;
    if (fresh)
    {
        for (const rygar::DrawnRoad& d : rygar::kDrawnRoads)
            if (d.mesh == hash && d.triangles == m.triangleCount)
            {
                map.drawn = true;
                map.legal.assign(size_t(d.triangles), 0);
                for (int i = d.first; i < d.first + d.count; i++)
                    for (int t = rygar::kDrawnRuns[i][0]; t <= rygar::kDrawnRuns[i][1]; t++)
                        map.legal[t] = 1;
                Log("rygar: track limits: %s, drawn by hand", d.layout);
                break;
            }
        if (!map.drawn && (map = rygar::MakeRoadMap(m), map.legal.empty()))
            Log("rygar: track limits: mesh %08x has no map (%s): only leaving the paved surface counts", hash, map.why.c_str());
        else if (!map.drawn)
            Log("rygar: track limits: mesh %08x, a map made from it", hash);
    }
    if (map.legal.empty())
        return nullptr;
#if GT4_X64
    static uint8_t* low = nullptr; // (the game's pointers are 4 bytes: a copy of the race's below 2 GB)
    static uint32_t held = 0;
    if (!low)
        low = static_cast<uint8_t*>(LowAlloc(65536));
    if (!low)
        return nullptr;
    if (held != hash)
        memcpy(low, map.legal.data(), map.legal.size()), held = hash;
    *triangles = m.triangleCount;
    return low;
#else
    *triangles = m.triangleCount;
    return map.legal.data();
#endif
}
