#include "hal/game_abi.h"
#include "hal/low_memory.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "hal/disc_volume.h"
#include "hal/modules.h"
#include "hal/rygar/circuit.h"
#include "hal/rygar/circuit_data.h"
#include "hal/rygar/circuit_gates.h"
#include "hal/rygar/features.h"
#include "hal/rygar/gadgets.h"
#include "hal/rygar/storage.h"
#include "hal/rygar/texts.h"
#include "hal/vspec.h"
#include "host/log.h"

namespace
{
using namespace hal;
using rygar::Circuit;
using rygar::Gadgets;
using rygar::GadgetMerge;
using rygar::Gate;
using rygar::GateCourse;
using rygar::GateSet;
using rygar::kGateCourses;
using rygar::kGates;
using rygar::kGateSets;
using rygar::kCircuits;
using rygar::kTrials;
using rygar::Trial;
constexpr int kCount = int(std::size(kTrials));
enum { kPlatinum, kGold, kSilver, kBronze }; // Trial::times

std::string Code(const Trial& t)
{
    char c[16];
    snprintf(c, sizeof c, "l0e%04d", t.code);
    return c;
}
std::string RowName(const Circuit& c) { return std::string("ce_") + c.course; }

// The trial a race's code names ("usl0e0301", or as the licence functions have it "l0e0301"); -1: another race
int TrialOf(const char* code)
{
    if (!code || !rygar::CircuitOn() || !strchr(code, 'e'))
        return -1;
    std::string_view s(code, strnlen(code, 32));
    if (s.size() == 9 && s.substr(0, 2) == "us")
        s.remove_prefix(2);
    if (s.size() != 7 || s.substr(0, 3) != "l0e" || s.find_first_not_of("0123456789", 3) != s.npos)
        return -1;
    const int number = atoi(s.data() + 3);
    const auto at = std::find_if(std::begin(kTrials), std::end(kTrials), [&](const Trial& t) { return t.code == number; });
    return at == std::end(kTrials) ? -1 : int(at - kTrials);
}

const Circuit& CircuitOf(const Trial& t) { return kCircuits[t.circuit]; }

// ---- what GT4 keeps of a licence test: the race's record word (func_00430A58: how it was made, the best cup, the last one)
// and the ten best runs (func_004320B8). A trial's are here instead, where the game's own code writes them as in its save
constexpr uint32_t kNoResult = 0xFFF0, kNoTime = 0x157529FF; // (the game's own "none")
enum : uint8_t { kCupGold = 9, kCupSilver = 10, kCupBronze = 11, kCupNone = 15 }; // (the game's own grades)
struct Run
{
    uint32_t time; // ms
    uint16_t year;
    uint8_t month, day, cup;
    uint8_t rest[35]; // the car and its settings, for the ranking's passcode
};
struct Unit
{
    Run runs[10]; // best first
    uint32_t splits[16];
};
static_assert(sizeof(Unit) == 0x1F8);
struct Record
{
    alignas(16) Unit unit;
    uint32_t record;
    int paid; // the best cup paid for: 0 none, 1 bronze, 2 silver, 3 gold, 4 the platinum's car too
};
std::mutex g_lock;
Record* g_kept; // one a trial, where the game can point at them; read as they are first asked for
bool g_read;
int g_now = -1; // the trial of the race now set up
int g_driven = -1; // the last one there was
rygar::TrialRun g_run;
bool g_unsaved;

void Clear(Record& k)
{
    memset(&k, 0, sizeof k);
    for (Run& r : k.unit.runs)
        r.time = kNoTime, r.cup = kCupNone;
    std::fill(std::begin(k.unit.splits), std::end(k.unit.splits), kNoTime);
    k.record = kNoResult;
}
std::string Hex(const void* from, size_t n)
{
    std::string text;
    char b[4];
    for (size_t i = 0; i < n; i++)
        snprintf(b, sizeof b, "%02X", static_cast<const uint8_t*>(from)[i]), text += b;
    return text;
}
bool UnHex(std::string_view text, void* to, size_t n)
{
    if (text.size() != 2 * n)
        return false;
    for (size_t i = 0; i < n; i++)
    {
        const char b[3] = { text[2 * i], text[2 * i + 1], 0 };
        char* end;
        static_cast<uint8_t*>(to)[i] = uint8_t(strtoul(b, &end, 16));
        if (*end)
            return false;
    }
    return true;
}
// rygar.ini [circuit]: <trial> = <cup paid>,<record word>,<the best run's splits>,<run>,<run>...
std::string Written(const Record& k)
{
    if (k.record == kNoResult && !k.paid)
        return {};
    char b[24];
    snprintf(b, sizeof b, "%d,%04X,", k.paid, k.record);
    std::string text = b;
    const auto last = std::find_if(std::rbegin(k.unit.splits), std::rend(k.unit.splits), [](uint32_t v) { return v != kNoTime; });
    text += Hex(k.unit.splits, size_t(std::rend(k.unit.splits) - last) * 4);
    for (const Run& r : k.unit.runs)
        if (r.time != kNoTime)
            text += "," + Hex(&r, sizeof r);
    return text;
}
bool Understood(const std::string& text, const Trial& t, Record& k)
{
    std::vector<std::string> parts;
    for (size_t at = 0; at <= text.size();)
    {
        const size_t e = std::min(text.find(',', at), text.size());
        parts.push_back(text.substr(at, e - at));
        at = e + 1;
    }
    if (parts.size() < 3 || parts.size() > 13 || parts[2].size() % 8 || parts[2].size() > 128)
        return false;
    k.paid = atoi(parts[0].c_str());
    k.record = uint32_t(strtoul(parts[1].c_str(), nullptr, 16));
    if (k.paid < 0 || k.paid > (t.full ? 4 : 3) || !UnHex(parts[2], k.unit.splits, parts[2].size() / 2))
        return false;
    for (size_t i = 3; i < parts.size(); i++)
        if (!UnHex(parts[i], &k.unit.runs[i - 3], sizeof(Run)) || (i > 3 && k.unit.runs[i - 3].time < k.unit.runs[i - 4].time))
            return false;
    return true;
}
Record& Of(int trial) // (under g_lock)
{
    if (!g_kept)
        g_kept = static_cast<Record*>(LowAlloc(sizeof(Record) * kCount));
    if (!g_read)
    {
        g_read = true;
        const std::map<std::string, std::string> kept = rygar::KeptSection("circuit");
        for (int i = 0; i < kCount; i++)
        {
            Clear(g_kept[i]);
            const auto at = kept.find(std::to_string(kTrials[i].code));
            if (at != kept.end() && !Understood(at->second, kTrials[i], g_kept[i]))
            {
                Log("rygar: circuit: the record of trial %d in rygar.ini is damaged, left out", kTrials[i].code);
                Clear(g_kept[i]);
            }
        }
    }
    return g_kept[trial];
}
// Paid in all for a trial's cups up to this one (1 bronze, 2 silver, 3 gold)
int PrizeOf(const Trial& t, int cup)
{
    const int gold = (t.full ? rygar::kLapPrize : rygar::kSectorPrize)[CircuitOf(t).licence];
    return (cup >= 1 ? gold / 4 : 0) + (cup >= 2 ? gold / 2 : 0) + (cup >= 3 ? gold : 0);
}
std::string PartName(int trial)
{
    const Trial& t = kTrials[trial];
    char b[64];
    snprintf(b, sizeof b, rygar::Say(t.full ? "circuit_full" : "circuit_sector"), t.code % 100);
    return b;
}
int CupOf(const Record& k) { const int c = int(k.record >> 4 & 15); return k.record != kNoResult && c >= kCupGold && c <= kCupBronze ? 12 - c : 0; } // 3 gold .. 1 bronze, 0
bool Platinum(int trial, const Record& k) { return kTrials[trial].full && kTrials[trial].times[kPlatinum] && k.unit.runs[0].time < kTrials[trial].times[kPlatinum]; }
}

bool hal::rygar::CircuitOn()
{
    static const bool on = ModuleFeatureOn(kId, "circuit");
    return on;
}
void hal::rygar::CircuitKeep()
{
    std::lock_guard guard(g_lock);
    if (!g_read)
        return;
    for (int i = 0; i < kCount; i++)
        Keep("circuit", std::to_string(kTrials[i].code), Written(g_kept[i]));
}
void hal::rygar::CircuitForget()
{
    std::lock_guard guard(g_lock);
    g_read = false;
}

// The rows a trial needs, copied from an S licence test's (one car, a rolling start): 215 races, and a car a circuit on its
// own tyres, without driving aids. Numbers: the RACE, DEFAULT_PARTS and ENEMY_CARS rows' places (tools/specdb.py)
std::string hal::rygar::CircuitEdits()
{
    std::string text;
    if (!CircuitOn())
        return text;
    std::map<std::string, uint32_t> courses, cars, front, rear, stability, traction, drivers;
    if (!VspecNames("COURSE", courses) || !VspecNames("GENERIC_CAR", cars) || !VspecNames("FRONTTIRE", front) || !VspecNames("REARTIRE", rear) ||
        !VspecNames("ASCC", stability) || !VspecNames("TCSC", traction) || !VspecNames("ENEMY_CARS", drivers) || drivers.empty())
    {
        ModuleNotApplied(kId, "circuit", "The game's tables did not read.");
        return text;
    }
    char b[512];
    for (const Circuit& c : kCircuits)
    {
        const std::string row = RowName(c), tyres = std::string("t_") + c.car + "_" + c.tyres;
        const auto key = [&](const auto& names, const std::string& name) { const auto at = names.find(name); return at == names.end() ? 0u : at->second; };
        snprintf(b, sizeof b, "DEFAULT_PARTS +%s from %s @0x18:u32=%u @0x20:u32=%u @0xC0:u32=%u @0xC8:u32=%u\n", row.c_str(), c.parts, key(stability, "off"),
            key(traction, "off"), key(front, "f" + tyres), key(rear, "r" + tyres));
        text += b;
        snprintf(b, sizeof b, "ENEMY_CARS +%s from %s @0:u32=%u @8:u32=%u @0x10:u32=0xFFFFFFFF @0x14:u32=0xFFFFFFFF\n", row.c_str(), drivers.begin()->first.c_str(),
            key(cars, c.car), VspecNewKey(row));
        text += b;
        for (int i = c.first; i <= c.first + c.sectors; i++)
        {
            const Trial& t = kTrials[i];
            const auto split = [](uint32_t ms) { return std::array<uint32_t, 3>{ ms % 1000, ms / 60000, ms / 1000 % 60 }; };
            const auto gold = split(t.times[kGold]), silver = split(t.times[kSilver]), bronze = split(t.times[kBronze]);
            // +0x14 the grid before the start line, +0x3E cars, +0x40 a rolling start, +0x42 its speed, +0x43 laps, +0x44 what fails
            // it (2 a sector's, 3 a lap's), +0x89 the section of the course (255: all of it; a sector's is added as the course loads)
            snprintf(b, sizeof b, "RACE +us%s from usl0s0012 @0:u32=%u @0x14:s32=%d @0x1A:u16=%u @0x1C:u16=%u @0x1E:u16=%u @0x3E:u8=1 @0x40:u8=3 @0x42:u8=%d @0x43:u8=1 "
                "@0x44:u8=%d @0x76:u8=%u @0x77:u8=%u @0x78:u8=%u @0x79:u8=%u @0x7A:u8=%u @0x7B:u8=%u @0x89:u8=%d\n", Code(t).c_str(), key(courses, c.course), -kRunUp, gold[0],
                silver[0], bronze[0], kRunUpKmh, t.full ? 3 : 2, gold[1], gold[2], silver[1], silver[2], bronze[1], bronze[2], t.full ? 255 : c.own);
            text += b;
        }
    }
    Log("rygar: circuit: %d trials on %zu circuits", kCount, std::size(kCircuits));
    return text;
}
int hal::rygar::CircuitPool(uint32_t race, void* to)
{
    static const std::map<uint32_t, uint32_t> cars = [] { // the race's key: its driver's
        std::map<uint32_t, uint32_t> m;
        if (CircuitOn())
            for (const Trial& t : kTrials)
                m[VspecNewKey("us" + Code(t))] = VspecNewKey(RowName(CircuitOf(t)));
        return m;
    }();
    const auto at = cars.find(race);
    if (at == cars.end())
        return 0;
    const uint32_t file[6] = { 1, 0, at->second, 38, ~0u, ~0u };
    if (to)
        memcpy(to, file, sizeof file);
    return sizeof file;
}

// ---- the game's side (src/game/include/rygar.h)

// How GT4 is to run a race's code: 0 as it is, 1 a trial of a sector, 2 a full lap's
extern "C" int GT4_GAME_ABI gt4_rygar_ce_kind(const char* code)
{
    const int i = TrialOf(code);
    return i < 0 ? 0 : kTrials[i].full ? 2 : 1;
}
extern "C" void* GT4_GAME_ABI gt4_rygar_ce_unit(const char* code)
{
    const int i = TrialOf(code);
    if (i < 0)
        return nullptr;
    std::lock_guard guard(g_lock);
    return &Of(i).unit;
}
extern "C" unsigned* GT4_GAME_ABI gt4_rygar_ce_record(const char* code)
{
    const int i = TrialOf(code);
    if (i < 0)
        return nullptr;
    std::lock_guard guard(g_lock);
    return &Of(i).record;
}
extern "C" int GT4_GAME_ABI gt4_rygar_ce_next(const char* code, char* to)
{
    const int i = TrialOf(code);
    if (i < 0)
        return -1;
    if (kTrials[i].full)
        return 0;
    strcpy_s(to, 16, ("us" + Code(kTrials[i + 1])).c_str());
    return 1;
}
// A race is set up: which trial it is
extern "C" void GT4_GAME_ABI gt4_rygar_ce_race(const char* code)
{
    const int before = std::exchange(g_now, TrialOf(code)); // (asked every frame of it)
    if (g_now >= 0)
        g_driven = g_now;
    if (g_now >= 0 && g_now != before)
        Log("rygar: circuit: %s, %s of %s", code, kTrials[g_now].full ? "the full lap" : "a sector", CircuitOf(kTrials[g_now]).name);
}
extern "C" const char* GT4_GAME_ABI gt4_rygar_ce_title()
{
    if (g_now < 0)
        return nullptr;
    return GameString(PartName(g_now).c_str()); // (as short as a test's "B-1": the result page's line ends at the screen's edge)
}
extern "C" int GT4_GAME_ABI gt4_rygar_ce_azure(unsigned time)
{
    return g_now >= 0 && kTrials[g_now].full && time && time < kTrials[g_now].times[kPlatinum];
}
extern "C" int GT4_GAME_ABI gt4_rygar_ce_paid(const char* code, unsigned time, int cup)
{
    const int i = TrialOf(code);
    if (i < 0 || cup < kCupGold || cup > kCupBronze)
        return 0;
    std::lock_guard guard(g_lock);
    Record& k = Of(i);
    const int before = k.paid, now = std::max(k.paid, 12 - cup);
    k.paid = now;
    const int credits = PrizeOf(kTrials[i], now) - PrizeOf(kTrials[i], before);
    g_unsaved = true;
    g_run = { i, 12 - cup, credits, time, Platinum(i, k) && k.paid < 4 };
    Log("rygar: circuit: %s in %u.%03u s, cup %d, best %d, %d credits%s", code, time / 1000, time % 1000, 12 - cup, now, credits, Platinum(i, k) ? ", platinum" : "");
    return credits;
}
extern "C" void GT4_GAME_ABI gt4_rygar_loaded(int career)
{
    if (career)
        rygar::LoadKept();
}
// The course of it has loaded: where the sector starts and ends, and where the car is put. 0: not a trial, or another course
extern "C" int GT4_GAME_ABI gt4_rygar_ce_section(float length, int sections, float ends[2], float grid[4])
{
    if (g_now < 0)
        return 0;
    const Trial& t = kTrials[g_now];
    if (std::abs(length - CircuitOf(t).length) > 1 || sections != CircuitOf(t).own)
    {
        Log("rygar: circuit: the course is %.1f m long with %d sections, not %.1f with %d: no trial on it", length, sections, CircuitOf(t).length, CircuitOf(t).own);
        return 0;
    }
    ends[0] = t.start, ends[1] = t.goal >= CircuitOf(t).length ? t.goal - 8 : t.goal; // (a goal on the lap's own line is never crossed as a section's)
    memcpy(grid, t.grid, sizeof t.grid);
    return t.full ? 2 : 1;
}
// The START and FINISH gates of the sector: `own` are the loaded course's objects. Where their pieces stand, up to `room` in
// GT4's 32 bytes each, and how many; returns the bytes of the course's objects with those of other courses added
// (gt4_rygar_ce_objects gives them, as a file has them), or 0 if its own do
namespace
{
std::vector<uint8_t> g_objects;
struct Stand { uint32_t object, zero; float x, y, z, zero2, heading, roll; };
static_assert(sizeof(Stand) == 32);
}
extern "C" int GT4_GAME_ABI gt4_rygar_ce_gates(const void* own, Stand* stands, int room, int* count)
{
    *count = 0;
    if (g_now < 0 || !own)
        return 0;
    const auto set = std::find_if(std::begin(kGateSets), std::end(kGateSets), [](const GateSet& s) { return s.code == kTrials[g_now].code; });
    const char* const name = CircuitOf(kTrials[g_now]).course;
    const auto course = std::find_if(std::begin(kGateCourses), std::end(kGateCourses), [&](const GateCourse& c) { return !strcmp(c.course, name); });
    if (set == std::end(kGateSets) || course == std::end(kGateCourses) || set->count > room)
        return 0;
    uint32_t objects;
    memcpy(&objects, static_cast<const uint8_t*>(own) + 0x1C, 4);
    if (objects != course->own)
    {
        Log("rygar: circuit: no gates: %s has %u objects, not %u", name, objects, course->own);
        return 0;
    }
    g_objects.clear();
    if (course->more)
    {
        const auto read = [](const char* c) { return std::make_unique<Gadgets>(hal::DiscVolumeFile((std::string("crs/") + c).c_str())); };
        std::map<std::string, std::unique_ptr<Gadgets>> from;
        std::vector<GadgetMerge::More> more;
        for (int i = 0; i < course->more; i++)
        {
            auto& f = from[course->from[i].course];
            if (!f)
                f = read(course->from[i].course);
            more.push_back({ f.get(), course->from[i].object });
        }
        GadgetMerge merge;
        g_objects = merge.Make(*read(name), more, course->night);
        if (g_objects.empty())
        {
            Log("rygar: circuit: no gates on %s: %s", name, merge.what());
            return 0;
        }
    }
    for (int i = 0; i < set->count; i++)
    {
        const Gate& g = kGates[set->first + i];
        stands[i] = { g.object, 0, g.x, g.y, g.z, 0, g.heading, g.roll };
    }
    *count = set->count;
    return int(g_objects.size());
}
extern "C" void GT4_GAME_ABI gt4_rygar_ce_objects(void* to)
{
    memcpy(to, g_objects.data(), g_objects.size());
    g_objects = {};
}
hal::rygar::TrialNow hal::rygar::CircuitTrial(int trial)
{
    std::lock_guard guard(g_lock);
    const Record& k = Of(trial);
    TrialNow t{ std::max(CupOf(k), std::min(k.paid, 3)), k.paid == 4 || Platinum(trial, k), true, k.unit.runs[0].time == kNoTime ? 0 : k.unit.runs[0].time };
    if (kTrials[trial].full)
        for (int i = CircuitOf(kTrials[trial]).first; i < trial; i++)
            t.open = t.open && (CupOf(Of(i)) || Of(i).paid);
    return t;
}
hal::rygar::TrialRun hal::rygar::CircuitRun(bool forget)
{
    std::lock_guard guard(g_lock);
    return forget ? std::exchange(g_run, {}) : g_run;
}
bool hal::rygar::CircuitUnsaved()
{
    std::lock_guard guard(g_lock);
    return std::exchange(g_unsaved, false);
}
int hal::rygar::CircuitDue(int circuit)
{
    std::lock_guard guard(g_lock);
    for (int i = 0; i < kCount; i++)
        if (kTrials[i].full && (circuit < 0 || kTrials[i].circuit == circuit) && Of(i).paid == 3 && Platinum(i, Of(i)))
            return i;
    return -1;
}
void hal::rygar::CircuitGiven(int trial)
{
    std::lock_guard guard(g_lock);
    Of(trial).paid = 4;
    g_unsaved = true;
}
int hal::rygar::CircuitTrialOf(const char* code) { return TrialOf(code); }
std::string hal::rygar::CircuitCode(int trial) { return Code(kTrials[trial]); }
int hal::rygar::CircuitDriven() { return g_driven; }
int hal::rygar::CircuitPrize(int trial, int cup) { return PrizeOf(kTrials[trial], cup); }

