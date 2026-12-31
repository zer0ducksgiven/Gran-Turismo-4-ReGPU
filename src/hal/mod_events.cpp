// Mod events: GT Mode races and championships of your own, one .ini each in the events folder beside gt4pc.exe. The keys
// are GT3 Revisited's (docs/MODDING.md "Adding events", github.com/matt-pulsipher/GT3-revisited, MIT), so a file made
// for it or GT4 Revisited reads here; what this port does not have is left out, with a line in the log.
//
//   [event]  title, description, league (beginner professional extreme japanese american european endurance rally dealer:<maker>),
//            championship, prizes (credits, 1st to 6th), bonus, base (a race of the disc whose rules fill the rest)
//   [entry]  license, drivetrain, aspiration, cars (stock, race), allowed (car labels), tires, years, min_power,
//            max_weight, max_length, country
//   [field]  opponents: car labels, or the disc's own opponents (gt4sample_megane_20_ide_00)
//   [race1] to [race10]  course, laps, time_limit, skill, and where it is no championship cars (opponents, 1 to 5) and opponents
//
// How the game gets them: a row in RACE for each race, a copy of the base's (Vspec's table edits, src/hal/vspec.cpp), and
// an entry in the script's list for the hall (src/hal/vspec_script.cpp). A code is <two letters of the base's>_zz<file>_
// and the two pairs of digits the scripts read: the races of a championship (00: single races), the race.
//
// What stays out of the save: GT4 keeps a race's results by its place in the table, so ours are kept here and written to
// modevents.ini beside the card's saves; the diary has the race as a run on its course, as GT4 notes races with no event.
#include "hal/campaign/runtime.h"
#include "hal/challenge.h"
#include "hal/run_play.h"
#include "hal/coop.h"
#include "hal/low_memory.h"
#include "hal/game_abi.h"
#include "hal/mod_events.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <mutex>

#include "hal/cheats.h"
#include "hal/data_mods.h"
#include "hal/ini_text.h"
#include "hal/rygar/circuit.h"
#include "hal/vspec.h"
#include "host/log.h"

namespace
{
using Section = std::map<std::string, std::string>;
using Names = std::map<std::string, uint32_t>;
using Rows = std::map<uint32_t, std::vector<uint8_t>>;

struct Series
{
    std::string name, title, about, base; // am_zzmy_cupx, its title and description, am_sunday
};

std::filesystem::path g_dir;
std::string g_edits;
std::vector<Series> g_series;
std::vector<hal::ModEventList> g_lists;
std::map<uint32_t, std::vector<uint32_t>> g_pools; // a race's key: its opponents (ENEMY_CARS rows)
std::mutex g_lock;
// (the nodes lie below 2 GB in the 64-bit build: the game reads and writes the words)
template <class T> struct LowNodes
{
    using value_type = T;
    LowNodes() = default;
    template <class U> LowNodes(const LowNodes<U>&) {}
    T* allocate(size_t n)
    {
#if defined(_M_X64)
        if (void* p = hal::LowAlloc(n * sizeof(T)))
            return static_cast<T*>(p);
        throw std::bad_alloc();
#else
        return std::allocator<T>().allocate(n);
#endif
    }
    void deallocate(T* p, size_t n)
    {
#if defined(_M_X64)
        hal::LowFree(p);
#else
        std::allocator<T>().deallocate(p, n);
#endif
    }
    template <class U> bool operator==(const LowNodes<U>&) const { return true; }
    template <class U> bool operator!=(const LowNodes<U>&) const { return false; }
};
using RecordMap = std::map<std::string, uint32_t, std::less<>, LowNodes<std::pair<const std::string, uint32_t>>>;
RecordMap g_records, g_saved; // by code: the game's record word (std::map: they stay where they are)
bool g_read = false;
constexpr uint32_t kNoResult = 0xFFF0; // func_00430958

std::map<std::string, Section> ParseIni(const std::string& text)
{
    std::map<std::string, Section> s;
    for (const hal::IniSection& i : hal::IniParse(text))
        {
        Section& to = s[i.name];
        for (const auto& k : i.keys)
            to[k.first] = k.second;
    }
    return s;
}

// The disc's tables, read only when there are events
struct Disc
{
    Names race, course, car, enemy, allow;
    Rows races, enemies;
    std::map<uint32_t, int> grid; // the most cars a race of the disc has on a course: 6, or 2 for the dirt and the snow
    std::map<uint32_t, uint32_t> drivers; // a car: the first opponent that drives it
    int Grid(const std::string& name) const
    {
        const auto c = course.find(name);
        const auto g = c == course.end() ? grid.end() : grid.find(c->second);
        return g == grid.end() ? 0 : g->second;
    }
};
uint32_t Get32(const std::vector<uint8_t>& r, size_t at)
{
    uint32_t v = 0;
    if (at + 4 <= r.size())
        memcpy(&v, &r[at], 4);
    return v;
}

struct Reader
{
    const Disc& disc;
    const hal::ModText& from;
    std::map<std::string, Section> ini;

    template <typename... A> void Say(const char* f, A... a) const
    {
        char b[256];
        snprintf(b, sizeof b, f, a...);
        Log("events: %s: %s", from.label.c_str(), b);
        hal::DataModSaid(from, b); // (the first is shown)
    }
    std::string Text(const std::string& section, const char* key) const
    {
        const auto s = ini.find(section);
        if (s == ini.end())
            return {};
        const auto k = s->second.find(key);
        return k == s->second.end() ? std::string() : k->second;
    }
    int Number(const std::string& section, const char* key, int low, int high, int none) const
    {
        const std::string t = Text(section, key);
        return t.empty() ? none : int(std::clamp(strtol(t.c_str(), nullptr, 10), long(low), long(high)));
    }
    std::vector<uint32_t> Pool(const std::string& text) const
    {
        std::vector<uint32_t> pool;
        for (std::string w : hal::IniList(text))
        {
            if (!w.compare(0, 5, "tune:"))
            {
                Say("opponent %s: tunes are not read, left out", w.c_str());
                continue;
            }
            w = w.substr(0, w.find(':')); // its colour is the game's choice here
            if (const auto e = disc.enemy.find(w); e != disc.enemy.end())
            {
                pool.push_back(e->second);
                continue;
            }
            const auto car = disc.car.find(w);
            if (const auto e = disc.enemy.find("gt4sample_" + w); e != disc.enemy.end())
                pool.push_back(e->second);
            else if (car != disc.car.end() && disc.drivers.count(car->second))
                pool.push_back(disc.drivers.at(car->second));
            else
                Say("opponent %s: no opponent of the disc has that car, left out", w.c_str());
        }
        if (pool.size() > 60)
            pool.resize(60);
        return pool;
    }
};

struct League
{
    const char *name, *list, *base;
};
constexpr League kLeagues[] = {
    { "beginner", "BeginnerHallEvents", "am_sunday_0001" },
    { "professional", "ProfessionalHallEvents", "pr_clubman_0001" },
    { "pro", "ProfessionalHallEvents", "pr_clubman_0001" },
    { "extreme", "ExtremeHallEvents", "pr_gtworld_1001" },
    { "japanese", "JapaneseRaceEvents", "am_sunday_0001" },
    { "american", "AmericanRaceEvents", "am_sunday_0001" },
    { "european", "EuropeanRaceEvents", "am_sunday_0001" },
    { "endurance", "EnduranceEvents", "en_grandvalley300_0001" },
    { "rally", "RallyEvents", "rh_capri_e_0001" },
};

void Add(const Disc& disc, const hal::ModText& from)
{
    Reader r{ disc, from, ParseIni(from.text) };
    if (!r.ini.count("event") || !r.ini.count("race1"))
        return r.Say("no [event] or no [race1], left out");

    std::string league = hal::IniLower(r.Text("event", "league")), list, base;
    if (const size_t slash = league.rfind('/'); slash != std::string::npos)
        league.erase(0, slash + 1);
    if (league.empty())
        league = "beginner";
    if (!league.compare(0, 7, "dealer:"))
        list = league.substr(7) + "Events", base = "am_sunday_0001";
    for (const League& l : kLeagues)
        if (league == l.name)
            list = l.list, base = l.base;
    if (list.empty())
        return r.Say("league %s is not known, left out", league.c_str());
    if (const std::string b = r.Text("event", "base"); !b.empty())
    {
        if (disc.race.count(b) && b.size() > 7)
            base = b;
        else
            r.Say("base %s is not a race of the disc, %s instead", b.c_str(), base.c_str());
    }
    const auto baseRow = disc.race.find(base);
    if (baseRow == disc.race.end() || !disc.races.count(baseRow->second))
        return r.Say("the disc has no race %s, left out", base.c_str());

    std::string id;
    for (const char c : hal::IniLower(from.stem))
        id += isalnum(uint8_t(c)) ? c : '_';
    id.resize(std::min<size_t>(id.size(), 20));
    const std::string series = base.substr(0, 2) + "_zz" + id + "x"; // (the scripts take _e, _n and _h off a name's end)
    for (const Series& s : g_series)
        if (s.name == series)
            return r.Say("another event has that file name, left out");

    const std::string yes = hal::IniLower(r.Text("event", "championship"));
    const bool series6 = yes == "yes" || yes == "true" || yes == "on" || yes == "1"; // (six drivers, each race)
    std::vector<int> races;
    for (int i = 1; i <= 10; i++)
    {
        const std::string s = "race" + std::to_string(i);
        if (!r.ini.count(s))
            continue;
        const std::string name = r.Text(s, "course");
        const int grid = disc.Grid(name);
        if (grid >= (series6 ? 6 : 2))
            races.push_back(i);
        else
            r.Say("[%s] course \"%s\" %s, the race is left out", s.c_str(), name.c_str(),
                grid == 2 ? "is for two cars, not for a championship" : disc.course.count(name) ? "has no races" : "is not on the disc");
    }
    if (races.empty())
        return r.Say("no races, left out");
    const bool champ = series6 && races.size() > 1;

    // what every race of the event has
    std::string rules;
    const auto set = [](std::string& to, int at, const char* type, long v) {
        char b[48];
        snprintf(b, sizeof b, " @%d:%s=%ld", at, type, v);
        to += b;
    };
    const std::vector<std::string> prizes = hal::IniList(r.Text("event", "prizes"));
    for (size_t i = 0; i < 6 && !prizes.empty(); i++)
        set(rules, 0x20 + 2 * int(i), "u16", i < prizes.size() ? std::clamp(atol(prizes[i].c_str()) / 100, 0l, 65535l) : 0);
    if (const int v = r.Number("event", "bonus", 0, 3276700, -1); v >= 0)
        set(rules, 0x2C, "s16", v / 100);
    int tires = -1;
    for (const hal::EventWord& w : hal::EventWords())
    {
        const std::string word = r.Text("entry", w.key);
        const int v = hal::IniWord(word, w.words);
        if (v < 0 && !word.empty())
            r.Say("[entry] %s = %s is not known, left out", w.key, word.c_str());
        else if (v >= 0 && w.at == 0x4A)
            tires = v;
        else if (v >= 0)
            set(rules, w.at, "u8", v);
    }
    if (const std::string y = r.Text("entry", "years"); !y.empty())
    {
        const size_t dash = y.find('-');
        set(rules, 0x38, "s16", atol(y.c_str()) > 0 ? atol(y.c_str()) : 0);
        set(rules, 0x3A, "s16", dash == std::string::npos ? std::max(0l, atol(y.c_str())) : atol(y.c_str() + dash + 1));
    }
    if (const int v = r.Number("entry", "min_power", 0, 2550, -1); v >= 0)
        set(rules, 0x92, "u8", v / 10);
    if (const int v = r.Number("entry", "max_weight", 0, 2550, -1); v >= 0)
        set(rules, 0x94, "u8", v / 10);
    if (const int v = r.Number("entry", "max_length", 0, 25500, -1); v >= 0)
        set(rules, 0x95, "u8", v / 100);
    if (const std::vector<std::string> allowed = hal::IniList(r.Text("entry", "allowed")); !allowed.empty())
    {
        std::string edit;
        int n = 0;
        for (const std::string& a : allowed)
        {
            const auto car = disc.car.find(a);
            if (car == disc.car.end())
                r.Say("[entry] allowed: the disc has no car %s", a.c_str());
            else if (n < 60)
                set(edit, 8 * n, "s32", long(car->second)), set(edit, 8 * n + 4, "s32", 0), n++;
        }
        for (int i = n; i < 60; i++)
            set(edit, 8 * i, "s32", -1), set(edit, 8 * i + 4, "s32", -1);
        if (n && !disc.allow.empty())
        {
            g_edits += "ALLOW_ENTRY +" + series + " from " + disc.allow.begin()->first + edit + "\n";
            set(rules, 8, "u32", long(hal::VspecNewKey(series)));
            set(rules, 12, "u32", 0x2D);
        }
    }

    const std::vector<uint32_t> field = r.Pool(r.Text("field", "opponents"));
    const int rounds = champ ? int(races.size()) : 0;
    const auto code = [&](int race) {
        char b[8];
        snprintf(b, sizeof b, "_%02d%02d", rounds, race);
        return series + b;
    };
    const auto row = [&](int number, const std::string& section) {
        std::string e = "RACE +" + code(number) + " from " + base + rules;
        const uint32_t course = disc.course.at(r.Text(section, "course"));
        set(e, 0, "u32", long(course)), set(e, 4, "u32", 34);
        int tire = tires;
        for (const auto& other : disc.races) // the disc's own races there ask for dirt or snow tyres: so does this one
            if (tires < 0 && Get32(other.second, 0) == course && (other.second[0x4A] == 3 || other.second[0x4A] == 4))
                tire = other.second[0x4A];
        if (tire >= 0)
            set(e, 0x4A, "u8", tire);
        const int minutes = r.Number(section, "time_limit", 1, 1440, 0);
        set(e, 0x18, "u16", minutes);
        set(e, 0x43, "u8", minutes ? 0 : r.Number(section, "laps", 1, 255, 2));
        set(e, 0x3E, "u8", champ ? 6 : r.Number(section, "cars", 1, 5, 5) + 1); // (a championship has its six)
        const std::string skill = hal::IniLower(r.Text(section, "skill"));
        const int s = hal::IniWord(skill, { "easy", "normal", "hard", "professional" }); // the drivers' speed and braking, percent
        for (int i = 0; s >= 0 && i < 8; i++)
            set(e, 0x57 + i, "u8", s == 0 ? 85 : s == 1 ? i < 4 ? 95 : 90 : 100);
        g_edits += e + "\n";
        std::vector<uint32_t> pool = champ ? field : r.Pool(r.Text(section, "opponents"));
        if (pool.empty())
            pool = field;
        if (!pool.empty())
            g_pools[hal::VspecNewKey(code(number))] = pool;
    };
    if (champ)
        row(0, "race" + std::to_string(races[0]));
    for (size_t i = 0; i < races.size(); i++)
        row(int(i) + 1, "race" + std::to_string(races[i]));

    std::string title = r.Text("event", "title");
    if (title.empty())
        title = from.stem;
    g_series.push_back({ series, title, r.Text("event", "description"), base.substr(0, base.size() - 5) });
    auto at = std::find_if(g_lists.begin(), g_lists.end(), [&](const hal::ModEventList& l) { return l.list == list; });
    if (at == g_lists.end())
        at = g_lists.insert(at, { list, {} });
    at->codes.push_back(code(0));
    Log("events: %s: \"%s\", %zu race%s%s, in %s (%s, from %s)", from.label.c_str(), title.c_str(), races.size(), races.size() == 1 ? "" : "s",
        champ ? ", a championship" : "", list.c_str(), code(0).c_str(), base.c_str());
}

// the event of ours a race code, or a name with one in it, belongs to
const Series* Find(const char* code)
{
    const char* at = code && !g_series.empty() ? strstr(code, "_zz") : nullptr;
    if (!at || at - code < 2)
        return nullptr;
    for (const Series& s : g_series)
        if (!strncmp(at - 2, s.name.c_str(), s.name.size()))
            return &s;
    return nullptr;
}

// names.txt in the folder: what the disc calls its courses, cars and races, for writing events. Made once
void WriteNames(const Disc& d)
{
    std::string text = "The names for events (README.md, \"Your own events\"), from your disc. Delete this file to have it made again.\r\n";
    const auto list = [&](const char* title, const Names& names, const auto& keep) {
        text += std::string("\r\n") + title + "\r\n";
        for (const auto& n : names)
            if (keep(n.first))
                text += n.first + "\r\n";
    };
    const auto all = [](const std::string&) { return true; };
    list("COURSES (course)", d.course, [&](const std::string& n) { return d.Grid(n) > 2; });
    list("COURSES for two cars (course), not in a championship", d.course, [&](const std::string& n) { return d.Grid(n) == 2; });
    list("CARS (opponents, allowed)", d.car, [&](const std::string& n) { return d.drivers.count(d.car.at(n)) != 0; });
    list("CARS no opponent has (allowed)", d.car, [&](const std::string& n) { return d.drivers.count(d.car.at(n)) == 0; });
    list("RACES (base)", d.race, all);
    hal::IniWrite(g_dir / "names.txt", text, CREATE_NEW);
}

std::filesystem::path RecordFile() { return hal::CardRoot() / hal::kModEventsFile; }
}

void hal::ModEventsFolder(const std::filesystem::path& dir) { g_dir = dir; }
void hal::ModEventsStart()
{
    static std::once_flag once; // (once: the disc's files ask for it first when Spec II's need the tables, disc_volume.cpp)
    std::call_once(once, [] { ModEventsStartOnce(); });
}
void hal::ModEventsStartOnce()
{
    SynthStart(); // (Vspec's own events, with or without files)
    ChampStart();
    RunStart();
    for (const SpecIIEvent& e : SpecIIEvents()) // Spec II's, from the user's own image: Spec II's rows (vspec.cpp), its flyers
    {
        ModEventsOwn(e.series, e.title, e.about, e.series + "_0000", e.list, "", e.entry);
        for (const auto& [code, pool] : e.pools)
            if (!pool.empty())
                g_pools[VspecNewKey(code)] = pool;
    }
    for (const auto& [key, pool] : SpecIIChangedPools()) // (the disc's races Spec II gave other opponents)
        g_pools[key] = pool;
#if !GT4_SPECII
    if (campaign::Active()) // its rows, after Vspec's; the player's loose events and other mods' stay out
    {
        g_edits += campaign::TableEdits();
        return;
    }
#endif
    std::vector<ModText> files; // the player's own first: of two events with one file name the first is used
    for (const auto& f : hal::IniFiles(g_dir))
        files.push_back({ "", "", f.filename().string(), f.stem().string(), IniRead(f) });
    const bool own = !files.empty();
    files.insert(files.end(), DataModEvents().begin(), DataModEvents().end()); // and the installed mods' (data_mods.h)
    if (files.empty())
        return;
    Disc d;
    const bool ok = VspecNames("RACE", d.race) && VspecNames("COURSE", d.course) && VspecNames("GENERIC_CAR", d.car) && VspecNames("ENEMY_CARS", d.enemy) &&
        VspecNames("ALLOW_ENTRY", d.allow) && VspecRows("RACE", d.races) && VspecRows("ENEMY_CARS", d.enemies);
    if (!ok)
        return Log("events: the disc's tables did not read, no mod events");
    for (const auto& row : d.races)
        if (row.second.size() > 0x3E)
            d.grid[Get32(row.second, 0)] = std::max<int>(d.grid[Get32(row.second, 0)], row.second[0x3E]);
    for (const auto& row : d.enemies)
        d.drivers.try_emplace(Get32(row.second, 0), row.first);
    if (own)
        WriteNames(d);
    for (const auto& f : files)
        Add(d, f);
}
void hal::ModEventsOwn(const std::string& series, const std::string& title, const std::string& about, const std::string& base, const std::string& list,
    const std::string& edits, const std::string& entry)
{
    g_edits += edits;
    g_series.push_back({ series, title, about, base.substr(0, base.size() - 5) });
    if (list.empty()) // an event shown by a page of ours, in no hall
        return Log("events: %s, in no hall (%s_0000, from %s)", title.c_str(), series.c_str(), base.c_str());
    auto at = std::find_if(g_lists.begin(), g_lists.end(), [&](const hal::ModEventList& l) { return l.list == list; });
    if (at == g_lists.end())
        at = g_lists.insert(at, { list, {} });
    at->codes.push_back(series + entry);
    Log("events: %s, in %s (%s%s, from %s)", title.c_str(), list.c_str(), series.c_str(), entry.c_str(), base.c_str());
}
bool hal::ModEventsAny() { return !g_series.empty(); }
static void ReadRecords() // (under g_lock)
{
    if (g_read)
        return;
    g_read = true;
    const std::map<std::string, Section> file = ParseIni(hal::IniRead(RecordFile()));
    if (const auto results = file.find("results"); results != file.end())
        for (const auto& k : results->second)
            g_records[k.first] = uint32_t(strtoul(k.second.c_str(), nullptr, 16));
    g_saved = g_records;
    // Results from before Spec II's events gave their cars (0.9.11): an event of single races that is won gets its last race's
    // win put back as new, so that the script gives the car. (A championship's is still new.)
    if (const auto done = file.find("prizes"); done != file.end() && done->second.count("specii"))
        return;
    for (const hal::SpecIIEvent& e : hal::SpecIIEvents())
    {
        uint32_t* last = nullptr;
        for (const auto& pool : e.pools)
        {
            const std::string& code = pool.first;
            const auto r = g_records.find(code);
            if (code.compare(code.size() - 5, 3, "_00") || r == g_records.end() || (r->second >> 12 & 15) || !hal::SpecIIGivesCar(code))
            {
                last = nullptr;
                break;
            }
            last = &r->second;
        }
        if (last)
            *last = (*last & ~0xFF00u) | 0xF000, Log("events: %s is won, its car is due", e.title.c_str());
    }
}
std::vector<std::pair<std::string, uint32_t>> hal::ModEventsTake(const std::string& series)
{
    std::lock_guard guard(g_lock);
    ReadRecords();
    std::vector<std::pair<std::string, uint32_t>> out;
    for (const auto& r : g_records)
        if (!r.first.compare(0, series.size(), series) && r.second != kNoResult)
            out.push_back(r);
    return out;
}
void hal::ModEventsPut(const std::string& code, uint32_t word)
{
    std::lock_guard guard(g_lock);
    ReadRecords();
    g_records[code] = word;
}
void hal::ModEventsForget(const std::string& series)
{
    std::lock_guard guard(g_lock);
    ReadRecords();
    for (auto r = g_records.begin(); r != g_records.end();)
        r = !r->first.compare(0, series.size(), series) ? g_records.erase(r) : std::next(r);
}
const std::string& hal::ModEventsEdits() { return g_edits; }
const std::vector<hal::ModEventList>& hal::ModEventsLists() { return g_lists; }

void hal::ModEventsCard(bool aside)
{
    static RecordMap own, ownSaved;
    static bool read = false;
    std::lock_guard guard(g_lock);
    if (aside)
        own = g_records, ownSaved = g_saved, read = g_read;
    for (auto& [code, word] : g_records) // (the game may hold a place in it: they stay)
        word = kNoResult;
    g_saved = aside ? g_records : ownSaved;
    g_read = aside ? false : read;
    if (!aside)
        for (const auto& [code, word] : own)
            g_records[code] = word;
}
void hal::ModEventsSave()
{
    if (g_series.empty())
        return;
    std::lock_guard guard(g_lock);
    if (!g_read || g_records == g_saved)
        return;
    std::string text = "; Results of the mod events (the events folder), by race. Written with the game's saves.\r\n[results]\r\n";
    for (const auto& r : g_records)
        if (r.second != kNoResult)
        {
            char b[96];
            snprintf(b, sizeof b, "%s=%08X\r\n", r.first.c_str(), r.second);
            text += b;
        }
    text += "[prizes]\r\nspecii=1\r\n"; // (ReadRecords)
    if (hal::IniWrite(RecordFile(), text, CREATE_ALWAYS))
        g_saved = g_records;
    else
        Log("events: the results were not written (error %lu)", GetLastError());
}

// ---- the game's side (src/game/include/mod_events.h)

// Spec II's missions 35 to 40 (usl0m0035 to usl0m0040): no races of Z-tune's, but a save converted from Spec II keeps their
// results in [results], and the A-spec total counts their points (vspec_script.cpp). By the whole code only: GT Mode's loop
// over the missions asks for "l0m0035" and must go on finding none, or they would count as missions of the game's
static bool SpecIIMission(const char* code)
{
    if (!code || strlen(code) != 9 || strncmp(code, "usl0m00", 7))
        return false;
    const int n = atoi(code + 7);
    return n >= 35 && n <= 40 && !hal::SpecIIEvents().empty();
}

// A race's record word (func_00430D20), or null for a race of the game's
extern "C" unsigned* GT4_GAME_ABI gt4_modevent_record(const char* code)
{
#if !GT4_SPECII
    if (uint32_t* word = hal::campaign::RecordWord(code)) // (a campaign's race: its own file)
        return word;
#endif
    if (!Find(code) && !SpecIIMission(code))
        return nullptr;
    std::lock_guard guard(g_lock);
    ReadRecords();
    uint32_t& word = g_records.try_emplace(code, kNoResult).first->second;
    // A single race's place waits at bit 8, and the event's page shows the best at bit 12 (15: none). The script carries it
    // over as it looks for the event's prize car (the function "win"), which ours do not have (Spec II's may: then it is the script's)
    const uint32_t place = word >> 8 & 15;
    const size_t n = strlen(code);
    if (n > 5 && !memcmp(code + n - 5, "_00", 3) && place != 15 && !hal::SpecIIGivesCar(code))
        word = (word & ~0xFF00u) | std::min(word >> 12 & 15, place) << 12 | 0xF00;
    return &word;
}
extern "C" int GT4_GAME_ABI gt4_modevent_is(const char* code)
{
#if !GT4_SPECII
    if (hal::campaign::Generated(code))
        return 1;
#endif
    return Find(code) != nullptr;
}
// The cars a race of ours has: full, what its course and the grid option give, unless its row asks for fewer. A row of six is
// a full grid (all GT4 has), but the Event Synthesizer's says how many the player picked
extern "C" int GT4_GAME_ABI gt4_run_cars(const char* label); // run_play.cpp
extern "C" int GT4_GAME_ABI gt4_modevent_cars(const char* code, int row, int full)
{
    if (const int run = gt4_run_cars(code)) // (as many as it says, whatever the grid option)
        return std::min(run, full);
    return !Find(code) || row < 2 || row >= full || (row >= 6 && strncmp(code, "am_zzsynth", 10)) ? full : row;
}

// A race's end wrote a place to a record (func_00430A58: mode 2 or 3, place from 0). A race of the Event Synthesizer's or the
// Championship Builder's gives driver XP (src/hal/vspec_xp.cpp)
extern "C" void GT4_GAME_ABI gt4_vspec_xp_place(const unsigned* word, int mode, int place)
{
    if (mode != 2 && mode != 3)
        return;
    hal::RunPlace(place + 1);
    std::string code;
    {
        std::lock_guard guard(g_lock);
        for (const auto& [c, w] : g_records)
            if (&w == word)
                code = c;
    }
    if (code.size() < 6 || code.compare(2, 3, "_zz"))
        return;
    double km = 0;
    int level = 0, cars = 0;
    std::string car;
    const bool synth = !code.compare(0, 10, "am_zzsynth"), champ = !code.compare(0, 7, "am_zzcb");
    if ((synth || champ) && CoopRaced(km, level, cars)) // (a friend's race, not the one chosen here)
        Log("events: a friend's race");
    else if (!(synth ? hal::SynthRaced(km, level, cars, car) : champ ? hal::ChampRaced(km, level, cars, car) : false))
        return;
    Log("events: %s finished in place %d", code.c_str(), place + 1);
    hal::XpRace(place + 1, km, level, cars, champ, car);
}
extern "C" int GT4_GAME_ABI gt4_modevent_gone(const char* code)
{
    if (!code || strnlen(code, 6) < 6 || memcmp(code + 2, "_zz", 3))
        return 0;
    if (hal::ChampCanResume(code))
        return 0;
    for (const hal::ModEventList& l : g_lists)
        for (const std::string& c : l.codes)
            if (c == code)
                return 0;
    Log("events: the save has a championship begun, %.32s, whose event is not there: given up", code);
    return 1;
}

// A text the game's language files do not have: an event's title ("EventName", its series) or description ("EventInfo"), or null
static const char* impl_gt4_modevent_text(const char* section, const char* key);
extern "C" const char* GT4_GAME_ABI gt4_modevent_text(const char* section, const char* key)
{
    return hal::GameString(impl_gt4_modevent_text(section, key));
}
static const char* impl_gt4_modevent_text(const char* section, const char* key)
{
#if !GT4_SPECII
    if (const char* text = hal::campaign::Text(section, key))
        return text;
#endif
    const Series* s = section ? Find(key) : nullptr;
    return !s ? nullptr : !strcmp(section, "EventName") ? s->title.c_str() : !strcmp(section, "EventInfo") ? s->about.c_str() : nullptr;
}

// A file named after an event of ours (its flyer): the base event's
static const char* impl_gt4_modevent_path(const char* path);
extern "C" const char* GT4_GAME_ABI gt4_modevent_path(const char* path)
{
    return hal::GameString(impl_gt4_modevent_path(path));
}
static const char* impl_gt4_modevent_path(const char* path)
{
    static std::map<std::string, std::string> paths; // (kept: the game may hold on to one)
#if !GT4_SPECII
    if (hal::campaign::Active() && path)
        if (const std::string to = hal::campaign::Path(path); to != path)
            return hal::GameString(to.c_str());
#endif
    const Series* s = Find(path);
    if (!s)
        return path;
    std::lock_guard guard(g_lock);
    std::string& to = paths[path];
    if (to.empty())
        to = path, to.replace(to.find(s->name), s->name.size(), s->base);
    return hal::GameString(to.c_str());
}

// The opponents of race key: the size of its RACES file made here (0: the base race's), and the file
extern "C" int GT4_GAME_ABI gt4_modevent_pool(unsigned key, void* to)
{
    if (const int n = CoopRacePool(key, to)) // (a friend's event: its own opponents)
        return n;
    if (const int n = hal::SynthPool(key, to))
        return n;
    if (const int n = hal::ChampPool(key, to))
        return n;
    if (const int n = hal::RunPool(key, to))
        return n;
    if (const int n = hal::rygar::CircuitPool(key, to))
        return n;
#if !GT4_SPECII
    if (const int n = hal::campaign::Pool(key, to))
        return n;
#endif
    const auto p = g_pools.find(key);
    if (p == g_pools.end())
        return 0;
    if (uint32_t* w = static_cast<uint32_t*>(to))
    {
        *w++ = uint32_t(p->second.size()), *w++ = 0;
        for (const uint32_t row : p->second)
            *w++ = row, *w++ = 38, *w++ = ~0u, *w++ = ~0u;
    }
    return int(8 + 16 * p->second.size());
}
