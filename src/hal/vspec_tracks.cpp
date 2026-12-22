// The randomizer's tracks (docs/VSPEC-PLAN.md 35, hal::VspecSeed): the tracks of GT Mode's events dealt out again by the
// seed. The same seed always gives the same tracks, and every race stays about as long as it was.
// Each time the game has copied a race's row (SPEC_DATABASE__DatabaseStorage__getRow_2) its track and laps are changed
// there, so the event pages and the race follow a change in the Options at once.
// Events that are named after their track or made for it keep it: the endurance races, the special conditions, "Like the
// Wind" (the test course). So do the licences, the missions and everything that is not an event.
#include "hal/coop.h"
#include "hal/low_memory.h"
#include "hal/game_abi.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "hal/vspec.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
constexpr uint32_t kLaps = 0x43; // the row's u8 of laps (the track's key is its first word)
constexpr uint32_t kMostLaps = 99;

// GT4's tarmac circuits for six cars: the metres of a lap (the runway files' own, +0x14) and the place they are at, since
// an event goes to no place twice. Not here: second names of a track already in the list (sarthe24, suzuka_west)
struct Track
{
    const char* name;
    uint32_t metres;
    const char* place;
    bool real = false;
};
constexpr Track kTracks[] = {
    { "20r60r", 731, "20r60r" }, { "r_20r60r", 731, "20r60r" },
    { "mini", 1338, "mini" }, { "r_mini", 1338, "mini" },
    { "kashiwa", 1344, "kashiwa" }, { "r_kashiwa", 1344, "kashiwa" },
    { "motegi_west", 1558, "motegi", true }, { "motegi_east", 3541, "motegi", true }, { "motegi", 5012, "motegi", true },
    { "tsukuba", 2115, "tsukuba", true },
    { "suzuka_east", 2312, "suzuka", true }, { "suzuka", 5906, "suzuka", true },
    { "oval", 2425, "oval" },
    { "route5_club", 2445, "route5" }, { "r_route5_club", 2445, "route5" }, { "route5", 3773, "route5" }, { "r_route5", 3773, "route5" },
    { "hongkong", 2870, "hongkong" }, { "r_hongkong", 2870, "hongkong" },
    { "paris_tarmac", 2907, "paris" }, { "r_paris_tarmac", 2907, "paris" },
    { "seoul", 2987, "seoul" }, { "r_seoul", 2987, "seoul" },
    { "grandvalley_east", 3009, "grandvalley" }, { "r_grandvalley_east", 3009, "grandvalley" },
    { "grandvalley", 4963, "grandvalley" }, { "r_grandvalley", 4963, "grandvalley" },
    { "autumn", 3036, "autumn" }, { "r_autumn", 3036, "autumn" },
    { "infineon_nascar", 3189, "infineon", true }, { "infineon", 4112, "infineon", true },
    { "montecarlo", 3363, "montecarlo" },
    { "deepforest", 3577, "deepforest" }, { "r_deepforest", 3577, "deepforest" },
    { "midfield", 3598, "midfield" }, { "r_midfield", 3598, "midfield" },
    { "laguna", 3767, "laguna", true },
    { "seattle", 3863, "seattle" }, { "r_seattle", 3863, "seattle" },
    { "apricot", 3865, "apricot" }, { "r_apricot", 3865, "apricot" },
    { "trialmt", 3922, "trialmt" }, { "r_trialmt", 3922, "trialmt" },
    { "highspeedring", 3996, "highspeedring" }, { "r_highspeedring", 3996, "highspeedring" },
    { "newyork", 4112, "newyork" }, { "r_newyork", 4112, "newyork" },
    { "fisco_old", 4448, "fisco", true }, { "fisco", 4459, "fisco", true }, { "new_fisco", 4945, "fisco", true }, { "new_fisco_gt", 4945, "fisco", true },
    { "yosemite", 4873, "yosemite" }, { "r_yosemite", 4873, "yosemite" },
    { "akasaka", 5121, "akasaka" }, { "r_akasaka", 5121, "akasaka" },
    { "testcourse", 10342, "testcourse" },
    { "sarthe", 13634, "sarthe", true }, { "sarthe_old", 13634, "sarthe", true },
    { "nurburgring", 20750, "nurburgring", true },
};

// GT Mode's events by the start of their names; each race's ends in four digits, the event's own number and the race's
// (00: the championship as a whole, whose row is a copy of its first race's)
constexpr const char* kEvents[] = { "am_", "pr_", "ex_", "eur", "jpr", "usr", "de_", "fr_", "it_", "jp_", "kr_", "uk_", "us_" };
bool IsEvent(const std::string& race)
{
    const size_t n = race.size();
    return n > 8 && race[n - 5] == '_' && race.find_first_not_of("0123456789", n - 4) == std::string::npos && race.compare(0, 8, "ex_wind_") &&
        std::any_of(std::begin(kEvents), std::end(kEvents), [&](const char* p) { return !race.compare(0, strlen(p), p); });
}

struct Race
{
    uint32_t track;
    uint8_t laps;
};
std::mutex g_lock;

std::map<uint32_t, Race> Deal(uint64_t state)
{
    std::map<uint32_t, Race> dealt;
    std::map<std::string, uint32_t> races, tracks;
    std::map<uint32_t, std::vector<uint8_t>> rows, trackRows;
    if (!hal::VspecTable("RACE", races, rows) || !hal::VspecTable("COURSE", tracks, trackRows))
    {
        Log("vspec: the tracks stay: no race table");
        return dealt;
    }
    const auto below = [&](size_t n) {
        uint64_t z = state += 0x9E3779B97F4A7C15;
        z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9;
        z = (z ^ z >> 27) * 0x94D049BB133111EB;
        return size_t((z ^ z >> 31) % n);
    };
    std::vector<const Track*> deck; // all the tracks, shuffled; another pack goes under it when it has none that fits
    const auto refill = [&] {
        const size_t had = deck.size();
        for (const Track& t : kTracks)
            if (tracks.count(t.name))
                deck.push_back(&t);
        for (size_t i = deck.size() - had; i-- > 1;)
            std::swap(deck[had + i], deck[had + below(i + 1)]);
    };
    std::string event;
    std::vector<std::string> places; // where the event has been
    for (const auto& [race, key] : races) // (by name: an event's races come together and in order)
    {
        const auto row = rows.find(key);
        if (!IsEvent(race) || row == rows.end() || row->second.size() <= kLaps || !row->second[kLaps] || !race.compare(race.size() - 2, 2, "00"))
            continue;
        uint32_t own;
        memcpy(&own, row->second.data(), 4);
        const auto from = std::find_if(std::begin(kTracks), std::end(kTracks), [&](const Track& t) {
            const auto k = tracks.find(t.name);
            return k != tracks.end() && k->second == own;
        });
        if (from == std::end(kTracks))
            continue;
        if (race.substr(0, race.size() - 2) != event)
            event = race.substr(0, race.size() - 2), places.clear();
        const double metres = double(from->metres) * row->second[kLaps];
        const auto laps = [&](const Track& t) { return uint32_t(std::max(1l, std::lround(metres / t.metres))); };
        const bool real = !event.compare(0, 15, "ex_real_circuit"); // real circuits only
        const Track* to = nullptr;
        for (int pack = 0; !to && pack < 2; pack++)
        {
            const auto at = std::find_if(deck.begin(), deck.end(), [&](const Track* t) {
                return t != from && (!real || t->real) && t->metres <= 1.6 * metres && laps(*t) <= kMostLaps &&
                    std::find(places.begin(), places.end(), t->place) == places.end();
            });
            if (at != deck.end())
                to = *at, deck.erase(at);
            else if (!pack)
                refill();
        }
        if (!to)
            to = from;
        places.push_back(to->place);
        const Race now{ tracks[to->name], uint8_t(to == from ? row->second[kLaps] : laps(*to)) };
        dealt[key] = now;
        Log("vspec: track %s: %s x%u, was %s x%u", race.c_str(), to->name, now.laps, from->name, row->second[kLaps]);
        if (!race.compare(race.size() - 2, 2, "01"))
            if (const auto whole = races.find(event + "00"); whole != races.end())
                dealt[whole->second] = now;
    }
    Log("vspec: tracks dealt out by the seed: %zu races", dealt.size());
    return dealt;
}
}

uint32_t hal::VspecLapMetres(const char* course)
{
    for (const Track& t : kTracks)
        if (!strcmp(t.name, course))
            return t.metres;
    return 0;
}

static void OwnRow(unsigned key, void* row)
{
    const bool champ = hal::ChampRow(key, row); // a Championship Builder's race (src/hal/vspec_champ.cpp)
    if (hal::SynthRow(key, row) || champ) // the Event Synthesizer's race (src/hal/vspec_synth.cpp)
        return;
    uint64_t number;
    if (!hal::VspecSeed("tracks", number))
        return;
    std::lock_guard guard(g_lock); // (the seed is the same until the game closes)
    static const std::map<uint32_t, Race> dealt = Deal(number);
    if (const auto r = dealt.find(key); r != dealt.end())
    {
        memcpy(row, &r->second.track, 4);
        static_cast<uint8_t*>(row)[kLaps] = r->second.laps;
    }
}
// A race's row as the game has just copied it from its table
extern "C" void GT4_GAME_ABI gt4_vspec_race_row(unsigned key, void* row)
{
    OwnRow(key, row);
    CoopRaceRow(key, row); // (a friend's event is raced as it is in the friend's game: hal/coop_net.cpp)
}
