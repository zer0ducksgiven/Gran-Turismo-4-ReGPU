// A campaign being played (runtime.h): loading it, its race rows and opponents, its codes (records, texts, art) and the
// race's own numbers. What a campaign's files set wins; what they leave follows the disc's row, with the player's Z-tune
// changes on it (the new rows are copied from the disc's after those), and the player's options.
#include "hal/campaign/runtime.h"

#include "hal/campaign/core/event_db.h"
#include "hal/campaign/core/fuel_usage.h"
#include "hal/campaign/core/mod_event_format.h"
#include "hal/campaign/core/tire_wear.h"
#include "hal/cheats.h"
#include "hal/low_memory.h"
#include "hal/mod_events.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>

#include "hal/campaign/catalog.h"
#include "hal/campaign/core/event_paints.h"
#include "hal/campaign/core/mods.h"
#include "hal/campaign/records.h"
#include "hal/disc_volume.h"
#include "hal/game_abi.h"
#include "hal/vspec.h"
#include "host/log.h"
#include "host/settings.h"

bool hal::campaign::g_active = false;
int hal::campaign::g_playerGrid = 6;

namespace
{
namespace camp4 = camp::gt4r::campaign;
namespace data = camp::gt3r::data;
using camp::gt4r::campaign::Event;

std::shared_ptr<const camp4::Resolved> g_career;
std::string g_id;

// What is known of a generated series
struct Series
{
    std::string title, about; // the campaign's own ("": the disc's, by alias)
    std::string original;     // the disc's series it came from ("": a new event)
    std::string hall;         // a series of the disc in its hall, for art it has none of
    bool scripted = false;    // the menus' script moves a single race's place on
};
std::map<std::string, Series> g_series; // generated series (am_x_c_0123456789abcd)
std::set<std::string> g_codes;          // generated codes
struct Race
{
    int cars = 0;      // on the grid, the player's included; 0: not said
    bool laps = false; // laps or minutes said
    int start = -1;    // 0 standing, 1 rolling
    int place = 0;     // the player's place on the grid, 1 pole
};
std::map<std::string, Race> g_races; // by code (the disc's too, when changed)
std::map<uint32_t, std::vector<uint8_t>> g_pools;
std::map<uint32_t, uint32_t> g_sources; // a new row's key: the disc row whose opponents it has
std::string g_edits;
bool g_built = false;

std::string Lower(std::string s)
{
    for (char& c : s)
        c = char(tolower(uint8_t(c)));
    return s;
}
std::string SeriesOf(const std::string& code) { return code.size() > 5 ? code.substr(0, code.size() - 5) : code; }

// ---- the disc's tables, as the game has them (the enabled mods' cars in)
using Names = std::map<std::string, uint32_t>;
using Rows = std::map<uint32_t, std::vector<uint8_t>>;
struct Tables
{
    Names race, course, car, enemy, allow, parts, arcade;
    Rows races, courses, cars, enemies, partsRows, arcadeRows;
    std::map<uint32_t, uint32_t> drivers; // a car: the first opponent that drives it
    std::string first_enemy;
    std::vector<uint8_t> skill[3], rolling, standing, wear;
};
uint32_t Get32(const std::vector<uint8_t>& r, size_t at)
{
    uint32_t v = 0;
    if (at + 4 <= r.size())
        memcpy(&v, &r[at], 4);
    return v;
}
std::string CarName(const Tables& t, uint32_t key)
{
    for (const auto& [name, k] : t.car)
        if (k == key)
            return name;
    return {};
}

// ---- one row's fields
struct Field
{
    int at;
    const char* type;
    long long value;
};
std::string Set(const Field& f)
{
    char b[48];
    snprintf(b, sizeof b, " @%d:%s=%lld", f.at, f.type, f.value);
    return b;
}
void Put32(std::vector<uint8_t>& b, size_t at, uint32_t v)
{
    if (at + 4 <= b.size())
        memcpy(&b[at], &v, 4);
}

// The whole of a row's `size` bytes set to `b`, as an edit of a copy of `from`
std::string Whole(const std::string& table, const std::string& name, const std::string& from, const std::vector<uint8_t>& b)
{
    std::string e = table + " +" + name + " from " + from;
    size_t o = 0;
    for (; o + 4 <= b.size(); o += 4)
        e += Set({ int(o), "u32", Get32(b, o) });
    for (; o < b.size(); o++)
        e += Set({ int(o), "u8", b[o] });
    return e + "\n";
}

struct Builder
{
    const camp4::Resolved& c;
    Tables& t;
    std::map<std::string, std::string> enemies; // a car or tune of ours: its ENEMY_CARS name
    int made = 0;

    // an ENEMY_CARS row of ours: the car with those parts
    std::string NewEnemy(const std::string& name, uint32_t car, const std::string& setName, uint32_t set)
    {
        std::vector<uint8_t> row(t.enemies.begin()->second.size(), 0xFF);
        Put32(row, 0, car), Put32(row, 4, 0), Put32(row, 8, set), Put32(row, 12, 0x24);
        g_edits += Whole("ENEMY_CARS", name, t.first_enemy, row);
        t.enemy[name] = hal::VspecNewKey(name);
        (void)setName;
        return name;
    }
    bool CarSet(uint32_t car, uint32_t& set) const
    {
        const auto r = t.cars.find(car);
        if (r == t.cars.end() || r->second.size() < 8 || Get32(r->second, 4) != 0x24)
            return false;
        set = Get32(r->second, 0);
        return true;
    }
    std::string Sold(const std::string& label) // a car as the dealers sell it
    {
        const std::string name = "zzk_" + label;
        if (t.enemy.count(name))
            return name;
        const auto car = t.car.find(label);
        uint32_t set = 0;
        if (car == t.car.end() || !CarSet(car->second, set))
            return {};
        return NewEnemy(name, car->second, {}, set);
    }
    // A tuned opponent: a parts set of its car's own with the named shop parts
    std::string Tuned(const Event& e, const data::ModEventTune& tune)
    {
        const std::string name = "zzk_" + e.series + "_" + std::to_string(g_codes.size()) + "_" + tune.name;
        const auto car = t.car.find(tune.car);
        uint32_t set = 0;
        if (car == t.car.end() || !CarSet(car->second, set) || !t.partsRows.count(set))
            return Log("campaign: %s: tune %s: no car %s", e.id.c_str(), tune.name.c_str(), tune.car.c_str()), std::string();
        std::string from;
        for (const auto& [n, k] : t.parts)
            if (k == set)
                from = n;
        std::vector<uint8_t> row = t.partsRows.at(set);
        char path[64];
        snprintf(path, sizeof path, "specdb/GT4_US2560/CARS/%016llX", static_cast<unsigned long long>(car->second));
        const std::vector<uint8_t> fits = hal::DiscVolumeFile(path);
        for (const std::string& item : tune.parts)
        {
            int type = 0, category = 0;
            if (!camp::gt4r::db::mod_tune_item_kind(item, type, category))
            {
                Log("campaign: %s: tune %s: no part %s", e.id.c_str(), tune.name.c_str(), item.c_str());
                continue;
            }
            for (int ty = type; ty <= (type == 25 ? 26 : type); ty++)
            {
                const uint32_t n = Get32(fits, 0);
                uint32_t part = 0;
                bool found = false;
                for (uint32_t i = 0; i < n && !found && 8 + (i + 1) * size_t(16) <= fits.size(); i++)
                    if (const size_t o = 8 + i * size_t(16); int(Get32(fits, o + 4)) == ty && fits[o + 8] == category)
                        part = Get32(fits, o), found = true;
                if (!found)
                {
                    Log("campaign: %s: tune %s: %s does not fit %s", e.id.c_str(), tune.name.c_str(), item.c_str(), tune.car.c_str());
                    break;
                }
                Put32(row, 8 * size_t(ty - 1), part), Put32(row, 8 * size_t(ty - 1) + 4, uint32_t(ty));
            }
        }
        if (from.empty())
            return {};
        g_edits += Whole("DEFAULT_PARTS", "df_pt_" + name, from, row);
        t.parts["df_pt_" + name] = hal::VspecNewKey("df_pt_" + name);
        return NewEnemy(name, car->second, "df_pt_" + name, hal::VspecNewKey("df_pt_" + name));
    }
    // A lineup as a RACES file ({count, 0}, then {ENEMY_CARS row, table 38, paint + 1, -1}); empty: none of its cars
    std::vector<uint8_t> PoolOf(const Event& e, const std::vector<data::ModEventCar>& lineup)
    {
        std::vector<std::pair<uint32_t, uint32_t>> entries;
        for (const data::ModEventCar& car : lineup)
        {
            if (entries.size() >= 32)
                break;
            std::string name;
            if (!car.label.compare(0, 5, "tune:"))
            {
                for (const data::ModEventTune& tune : e.def.tunes)
                    if (tune.name == car.label.substr(5))
                        name = Tuned(e, tune);
            }
            else if (t.enemy.count(car.label))
                name = car.label;
            else
                name = Sold(car.label);
            if (name.empty())
            {
                Log("campaign: %s: opponent %s is not there, left out", e.id.c_str(), car.label.c_str());
                continue;
            }
            const camp::gt4r::db::EventPaint* ref = e.def.paint(car.color);
            const uint32_t color = ref ? uint32_t(ref->finish) : car.color;
            entries.emplace_back(t.enemy.at(name), color == 0xFFFFFFFFu ? 0xFFFFFFFFu : color + 1);
        }
        std::vector<uint8_t> pool;
        if (entries.empty())
            return pool;
        pool.assign(8 + 16 * entries.size(), 0);
        Put32(pool, 0, uint32_t(entries.size()));
        for (size_t i = 0; i < entries.size(); i++)
        {
            Put32(pool, 8 + 16 * i, entries[i].first), Put32(pool, 12 + 16 * i, 38);
            Put32(pool, 16 + 16 * i, entries[i].second), Put32(pool, 20 + 16 * i, 0xFFFFFFFFu);
        }
        return pool;
    }

    // Every field a definition gives a race (round `i`); `base` the disc row it starts from
    std::vector<Field> Fields(const Event& e, size_t i, const std::string& allowName, std::vector<Field>& start)
    {
        const camp::gt4r::db::EventDefinition& d = e.def;
        const data::ModEventRace& r = d.races[i];
        const data::ModEventLimits& l = d.limits;
        std::vector<Field> f;
        const auto course = t.course.find(r.course);
        const uint32_t courseKey = course == t.course.end() ? 0 : course->second;
        f.push_back({ 0, "u32", courseKey }), f.push_back({ 4, "u32", 34 });
        f.push_back({ 8, "u32", allowName.empty() ? 0xFFFFFFFFll : hal::VspecNewKey(allowName) });
        f.push_back({ 12, "u32", allowName.empty() ? 0xFFFFFFFFll : 0 });
        for (int k = 0; k < 6; k++)
            f.push_back({ 0x20 + 2 * k, "u16", std::min<uint32_t>(d.prizes[size_t(k)] / 100, 0xFFFF) });
        f.push_back({ 0x2C, "u16", d.championship ? std::min<uint32_t>(d.bonus / 100, 0x7FFF) : 0 });
        f.push_back({ 0x38, "u16", uint16_t(l.year_from) }), f.push_back({ 0x3A, "u16", uint16_t(l.year_to) });
        f.push_back({ 0x3E, "u8", camp::gt4r::db::mod_race_opponent_count(r, d.championship) + 1 });
        const int minutes = l.time_limit(i);
        f.push_back({ 0x18, "u16", minutes });
        f.push_back({ 0x43, "u8", minutes ? 0 : std::clamp(r.laps, 1, 99) });
        f.push_back({ 0x45, "u8", std::clamp(d.license, 0, 5) });
        static constexpr int kDrive[6] = { 0, 2, 1, 3, 4, 5 }; // any, FF, FR, 4WD, MR, RR
        f.push_back({ 0x46, "u8", d.drivetrain >= 0 && d.drivetrain < 6 ? kDrive[d.drivetrain] : 0 });
        f.push_back({ 0x48, "u8", std::clamp(d.aspiration, 0, 2) });
        f.push_back({ 0x49, "u8", d.car_class == 3 ? 1 : d.car_class == 1 ? 2 : 0 });
        int tires = l.tires;
        if (tires < 0)
        {
            const auto row = t.courses.find(courseKey);
            const int surface = row != t.courses.end() && row->second.size() > 0x10 ? row->second[0x10] : 0;
            tires = surface == 2 ? 3 : surface == 3 ? 4 : 0;
        }
        f.push_back({ 0x4A, "u8", tires });
        f.push_back({ 0x92, "u8", l.min_power / 10 }), f.push_back({ 0x94, "u8", l.max_weight / 10 });
        f.push_back({ 0x95, "u8", l.max_length / 100 }), f.push_back({ 0x96, "u8", l.country });
        if (r.skill >= 0 && !t.skill[0].empty())
        {
            const std::vector<uint8_t>& from = t.skill[std::min(r.skill, 2)];
            for (int at = 0x57; at < 0x63; at++)
                f.push_back({ at, "u8", from[size_t(at)] });
        }
        const bool scaled = camp::gt4r::tire_wear_forced(d.race_tire_wear(i));
        if (r.wear == 1 || scaled)
        {
            if (!t.wear.empty())
            {
                f.push_back({ 0x4F, "u8", t.wear[0x4F] });
                for (int at = 0x6B; at < 0x74; at++)
                    f.push_back({ at, "u8", t.wear[size_t(at)] });
            }
            if (scaled && camp::gt4r::tire_wear_multiplier(d.race_tire_wear(i)) > 1)
                Log("campaign: %s: tire_wear_scale past 1x is not in this game: wear is at its usual rate", e.id.c_str());
        }
        else if (r.wear == 0)
        {
            f.push_back({ 0x4F, "u8", 0 });
            for (int at = 0x6B; at < 0x74; at++)
                f.push_back({ at, "u8", 0 });
        }
        if (r.catch_up == 0)
            for (int at = 0x65; at < 0x6B; at++)
                f.push_back({ at, "u8", 0 });
        if (camp::gt4r::fuel_usage_forced(d.race_fuel_usage(i)))
            Log("campaign: %s: fuel_usage_scale is not in this game", e.id.c_str());
        if (r.grid)
            Log("campaign: %s: the listed grid order is not in this game", e.id.c_str());
        const std::vector<uint8_t>& s = r.start == 1 ? t.rolling : t.standing;
        if (r.start >= 0 && s.size() > 0x41)
            start = { { 0x40, "u8", s[0x40] }, { 0x41, "u8", s[0x41] } };
        return f;
    }

    // The offsets a disc reference's placement or the campaign's race settings changed (GT4R's overlay_race)
    static bool Changed(const Event& e, int at, const std::string& section)
    {
        const auto entry = [&](const char* key) { return e.overrides("entry", key); };
        if (at >= 0x20 && at < 0x2C)
            return e.overrides("event", "prizes") || (!section.empty() && e.changes.get(section, "prizes"));
        if (at == 0x2C)
            return e.overrides("event", "bonus");
        if (at == 8 || at == 12)
            return entry("allowed");
        if (at == 0x38 || at == 0x3A)
            return entry("years");
        for (const auto& [key, off] : { std::pair{ "license", 0x45 }, { "drivetrain", 0x46 }, { "aspiration", 0x48 }, { "cars", 0x49 },
                 { "tires", 0x4A }, { "min_power", 0x92 }, { "max_weight", 0x94 }, { "max_length", 0x95 }, { "country", 0x96 } })
            if (off == at)
                return entry(key);
        if (section.empty())
            return false;
        if (at == 0 || at == 4)
            return e.sets(section, "course");
        if (at == 0x18 || at == 0x43)
            return e.sets(section, "laps") || e.sets(section, "time_limit");
        if (at == 0x3E)
            return e.sets(section, "cars");
        if (at == 0x4F || (at >= 0x6B && at < 0x74))
            return e.sets(section, "tire_wear") || e.sets(section, "tire_wear_scale");
        if (at >= 0x57 && at < 0x63)
            return e.sets(section, "skill");
        if (at >= 0x65 && at < 0x6B)
            return e.sets(section, "catch_up");
        return at == 0x40 || at == 0x41 ? e.sets(section, "start") : false;
    }

    void Add(const Event& e)
    {
        const camp::gt4r::db::EventDefinition& d = e.def;
        const bool reference = e.from_disc(), direct = e.uses_original_codes();
        if (d.races.size() != e.rounds.size())
            return Log("campaign: %s: its rounds do not match, left out", e.id.c_str());
        if (!d.picture.empty() || !d.icon.empty())
            Log("campaign: %s: its own picture is not shown in this game yet (the disc's art stands in)", e.id.c_str());
        if (!direct && !d.prize_cars.empty() && !e.from_disc())
            Log("campaign: %s: prize cars are given by the awards piece (progress_play.cpp)", e.id.c_str());
        if (!d.points.empty())
            Log("campaign: %s: points by place are GT4's own here", e.id.c_str());
        // what each race's own numbers are, for the race's set-up (the disc's codes kept by an unchanged event say nothing)
        for (size_t i = 0; !direct && i < e.rounds.size(); i++)
        {
            const std::string section = "race" + std::to_string(i + 1);
            const data::ModEventRace& r = d.races[i];
            Race race;
            if (reference ? e.sets(section, "cars") : r.cars >= 0)
                race.cars = camp::gt4r::db::mod_race_opponent_count(r, d.championship) + 1;
            race.laps = !reference || e.sets(section, "laps") || e.sets(section, "time_limit");
            race.start = r.start;
            race.place = d.championship && i ? 0 : r.place; // (later rounds line up by the standings)
            g_races[e.rounds[i].code] = race;
            if (i == 0 && e.item != e.rounds[0].code)
                g_races[e.item] = race;
        }
        const auto clamp = [&] { // (a course under GT4's six takes no more: 2 on dirt and snow. A six-car one takes a longer field, as Extended Grid's does)
            for (size_t i = 0; i < e.rounds.size(); i++)
                if (const auto r = g_races.find(e.rounds[i].code); r != g_races.end() && r->second.cars > 0)
                    if (const auto course = t.course.find(d.races[i].course); course != t.course.end())
                        if (const auto row = t.courses.find(course->second); row != t.courses.end() && row->second.size() > 0x11 && row->second[0x11] && row->second[0x11] < 6)
                            r->second.cars = std::min<int>(r->second.cars, row->second[0x11]);
        };
        clamp();
        if (direct)
            return;
        // the cars allowed
        std::string allow;
        if (!d.allowed.empty() && !t.allow.empty() && (!reference || e.overrides("entry", "allowed")))
        {
            std::string edit;
            int n = 0;
            for (const std::string& a : d.allowed)
                if (const auto car = t.car.find(a); car != t.car.end() && n < 60)
                    edit += Set({ 8 * n, "s32", static_cast<long long>(int32_t(car->second)) }) + Set({ 8 * n + 4, "s32", 0 }), n++;
            for (int i = n; i < 60; i++)
                edit += Set({ 8 * i, "s32", -1 }) + Set({ 8 * i + 4, "s32", -1 });
            if (n)
                allow = "zzk_" + e.series, g_edits += "ALLOW_ENTRY +" + allow + " from " + t.allow.begin()->first + edit + "\n";
        }
        const std::vector<uint8_t> field = PoolOf(e, d.field);
        const auto add = [&](const std::string& code, size_t i, const std::string& source, const std::string& section) {
            std::vector<Field> start;
            std::vector<Field> fields = Fields(e, i, allow, start);
            fields.insert(fields.end(), start.begin(), start.end());
            std::string from = source;
            if (from.empty()) // an event of the campaign's own: the base race it names, else the hall's
            {
                from = d.base;
                if (!t.race.count(from))
                    from = e.hall == "professional" ? "pr_clubman_0001" : e.hall == "extreme" ? "ex_gtallstar_1001" :
                        e.hall == "endurance" ? "en_grandvalley300_0001" : e.hall == "rally" ? "rh_capri_e_0001" : "am_sunday_0001";
            }
            const auto row = t.race.find(from);
            if (row == t.race.end())
                return Log("campaign: %s: the disc has no race %s, left out", e.id.c_str(), from.c_str());
            // a round's own payout ([raceN] prizes) over the event's; a disc reference's title row keeps the event's
            if (const std::string round = !section.empty() || !reference ? "race" + std::to_string(i + 1) : std::string(); !round.empty())
                if (const auto prizes = e.changes.get(round, "prizes"))
                {
                    const std::vector<std::string> by_place = camp4::values(*prizes);
                    for (Field& f : fields)
                        if (f.at >= 0x20 && f.at < 0x2C)
                        {
                            const size_t k = size_t(f.at - 0x20) / 2;
                            f.value = k < by_place.size() ? std::clamp(atoi(by_place[k].c_str()) / 100, 0, 0xFFFF) : 0;
                        }
                }
            std::string edit = "RACE +" + code + " from " + from;
            for (const Field& f : fields)
                if (!reference || Changed(e, f.at, section))
                    edit += Set(f);
            g_edits += edit + "\n";
            const uint32_t key = hal::VspecNewKey(code);
            std::vector<uint8_t> pool = d.championship || d.races[i].opponents.empty() ? std::vector<uint8_t>() : PoolOf(e, d.races[i].opponents);
            if (pool.empty())
                pool = field;
            if (!pool.empty())
                g_pools[key] = std::move(pool);
            else
                g_sources[key] = row->second;
            g_codes.insert(Lower(code));
            made++;
        };
        if (d.championship) // its title's row, then the rounds
            add(e.item, 0, reference ? e.original : std::string(), std::string());
        for (size_t i = 0; i < e.rounds.size(); i++)
            add(e.rounds[i].code, i, reference ? e.rounds[i].original : std::string(), "race" + std::to_string(i + 1));
    }
};

// The series codes, texts and art of what is not on the disc under that name
void Names_()
{
    const camp4::Resolved& c = *g_career;
    for (const Event& e : c.events)
    {
        if (e.uses_original_codes())
            continue;
        Series s;
        s.title = data::mod_event_title(e.def, "US"); // (the US disc's menus)
        s.about = data::mod_event_description(e.def, "US");
        if (e.from_disc())
            s.original = SeriesOf(e.original);
        for (const auto& d : c.catalog->events)
            if (d.hall == e.hall)
            {
                s.hall = SeriesOf(d.code);
                break;
            }
        if (s.hall.empty())
            s.hall = "am_sunday";
        const std::string series = Lower(e.series);
        g_series[series] = s;
        if (series.size() > 2 && series[series.size() - 2] == '_' && strchr("enh", series.back())) // (the menus take these off)
        {
            Series t = s;
            if (t.original.size() > 2 && t.original[t.original.size() - 2] == '_')
                t.original.resize(t.original.size() - 2);
            g_series[series.substr(0, series.size() - 2)] = t;
        }
        g_codes.insert(series);
        g_codes.insert(Lower(e.item));
    }
}

const Series* SeriesOfText(const char* key)
{
    if (!key)
        return nullptr;
    const auto s = g_series.find(Lower(key));
    return s == g_series.end() ? nullptr : &s->second;
}

std::string Utf8(const std::filesystem::path& p)
{
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}
}

void hal::campaign::Start(const std::filesystem::path& disc, const std::filesystem::path& mods)
{
    const char* id = getenv("GT4_CAMPAIGN");
    if (!id || !*id)
        return;
    g_id = id;
    const char* card = getenv("GT4_MEMCARD");
    if (!card || !*card)
        Fatal("campaign %s: it needs its own save folder (GT4_MEMCARD); the player's cards are not used", id);
    try
    {
        const auto catalog = camp4::Catalog::read(Utf8(disc));
        const auto db = camp4::GameDb::open(Utf8(disc), Utf8(mods));
        const auto packs = camp::gt3r::scan_mods(Utf8(mods), catalog->disc.key, catalog->disc.serial);
        const auto manifests = camp4::discover(packs, catalog->disc);
        const camp4::Manifest* selected = nullptr;
        for (const auto& m : manifests)
            if (m.id == g_id && (!selected || !selected->problem.empty()))
                selected = &m;
        if (!selected)
            Fatal("campaign %s: it is not there. Install it, or switch its mod on.", id);
        if (!selected->problem.empty() || !selected->enabled)
            Fatal("campaign %s cannot be played: %s", id, selected->problem.empty() ? "it is switched off" : selected->problem.c_str());
        g_career = camp4::resolve(*selected, catalog, packs, *db);
        if (!g_career->playable())
            Fatal("campaign %s cannot be played: %s", id, g_career->error().c_str());
    }
    catch (const std::exception& e)
    {
        Fatal("campaign %s cannot be played: %s", id, e.what());
    }
    for (const auto& n : g_career->notices)
        Log("campaign: %s", n.text().c_str());
    hal::campaign::LoadRecords(hal::CardRoot(), g_id, g_career->manifest.save_version, g_career->fingerprint);
    g_active = true;
    Names_();
    Log("campaign: playing \"%s\" (%s, save version %d): %u events, %u dealer pages", g_career->manifest.name.c_str(), id,
        g_career->manifest.save_version, unsigned(g_career->events.size()), unsigned(g_career->dealers.size()));
    dealers::Init();
    progress_play::Init();
}

const camp::gt4r::campaign::Resolved& hal::campaign::Career() { return *g_career; }

std::string hal::campaign::TableEdits()
{
    if (!g_active || g_built)
        return g_edits;
    g_built = true;
    Tables t;
    const bool ok = hal::VspecNames("RACE", t.race) && hal::VspecNames("COURSE", t.course) && hal::VspecNames("GENERIC_CAR", t.car) &&
        hal::VspecNames("ENEMY_CARS", t.enemy) && hal::VspecNames("ALLOW_ENTRY", t.allow) && hal::VspecNames("DEFAULT_PARTS", t.parts) &&
        hal::VspecRows("RACE", t.races) && hal::VspecRows("COURSE", t.courses) && hal::VspecRows("GENERIC_CAR", t.cars) &&
        hal::VspecRows("ENEMY_CARS", t.enemies) && hal::VspecRows("DEFAULT_PARTS", t.partsRows) && !t.enemies.empty();
    if (!ok)
        Fatal("campaign %s: the disc's tables did not read", g_id.c_str());
    for (const auto& [name, key] : t.enemy)
        if (t.enemies.count(key))
        {
            t.first_enemy = name;
            break;
        }
    hal::VspecNames("ARCADEINFO_NORMAL", t.arcade);
    if (hal::VspecRows("ARCADEINFO_NORMAL", t.arcadeRows))
        for (const auto& [key, row] : t.arcadeRows)
        {
            bool all = true;
            for (size_t k = 0; k < 3; k++)
                all &= t.races.count(Get32(row, 8 * k)) && t.races.at(Get32(row, 8 * k)).size() >= 0x74;
            if (!all)
                continue;
            for (size_t k = 0; k < 3; k++)
                t.skill[k] = t.races.at(Get32(row, 8 * k));
            break;
        }
    const auto raceRow = [&](const char* name) {
        const auto k = t.race.find(name);
        return k != t.race.end() && t.races.count(k->second) ? t.races.at(k->second) : std::vector<uint8_t>();
    };
    t.standing = raceRow("am_sunday_0001");
    t.rolling = raceRow("en_grandvalley300_0001");
    t.wear = t.rolling.size() >= 0x74 && t.rolling[0x4F] ? t.rolling : std::vector<uint8_t>();
    Builder b{ *g_career, t, {}, 0 };
    for (const Event& e : g_career->events)
        b.Add(e);
    Log("campaign: %d race rows of its own", b.made);
    return g_edits;
}

int hal::campaign::Pool(uint32_t key, void* to)
{
    if (!g_active)
        return 0;
    std::vector<uint8_t> made;
    const std::vector<uint8_t>* p = nullptr;
    if (const auto own = g_pools.find(key); own != g_pools.end())
        p = &own->second;
    else if (const auto source = g_sources.find(key); source != g_sources.end())
        for (const auto& [theirs, rows] : hal::SpecIIChangedPools()) // (Z-tune's other opponents for the disc's race)
            if (theirs == source->second && !rows.empty())
            {
                made.assign(8 + 16 * rows.size(), 0);
                uint32_t* w = reinterpret_cast<uint32_t*>(made.data());
                *w++ = uint32_t(rows.size()), *w++ = 0;
                for (const uint32_t row : rows)
                    *w++ = row, *w++ = 38, *w++ = ~0u, *w++ = ~0u;
                p = &made;
            }
    if (!p)
        return 0;
    if (to)
        memcpy(to, p->data(), p->size());
    return int(p->size());
}

int hal::campaign::MaxField()
{
    if (!g_active)
        return 0;
    int most = 0;
    for (const Event& e : g_career->events)
        for (size_t i = 0; !e.uses_original_codes() && i < e.def.races.size(); i++)
            if (!e.from_disc() ? e.def.races[i].cars >= 0 : e.sets("race" + std::to_string(i + 1), "cars"))
                most = std::max(most, camp::gt4r::db::mod_race_opponent_count(e.def.races[i], e.def.championship) + 1);
    return most > 6 ? most : 0;
}

bool hal::campaign::Generated(const char* code) { return g_active && code && g_codes.count(Lower(code)) != 0; }

void hal::campaign::ScriptCarries(const std::string& series) { g_series[Lower(series)].scripted = true; }

uint32_t* hal::campaign::RecordWord(const char* code)
{
    if (!g_active || !code)
        return nullptr;
    const std::string key = g_career->record(code);
    if (key == code)
        return nullptr;
    uint32_t& word = *hal::campaign::Word(key);
    // A single race's place waits at bit 8 and the event's page shows the best at bit 12 (15: none). The script carries it
    // over as it looks for the event's prize car; a race without one has it done here (as mod events, mod_events.cpp)
    const uint32_t place = word >> 8 & 15;
    const size_t n = strlen(code);
    if (n > 5 && !memcmp(code + n - 5, "_00", 3) && place != 15 && Generated(code))
        if (const auto s = g_series.find(Lower(SeriesOf(code))); s != g_series.end() && !s->second.scripted)
            word = (word & ~0xFF00u) | std::min(word >> 12 & 15, place) << 12 | 0xF00;
    return &word;
}

const char* hal::campaign::Text(const char* section, const char* key)
{
    if (!g_active || !section)
        return nullptr;
    const Series* s = SeriesOfText(key);
    if (!s)
        return nullptr;
    const std::string* text = !strcmp(section, "EventName") ? &s->title : !strcmp(section, "EventInfo") ? &s->about : nullptr;
    if (!text || (text->empty() && !s->original.empty()))
        return nullptr;
    return text->c_str();
}

const char* hal::campaign::Alias(const char* key)
{
    if (!g_active)
        return nullptr;
    const Series* s = SeriesOfText(key);
    return s && !s->original.empty() ? s->original.c_str() : nullptr;
}

std::string hal::campaign::Path(const std::string& path)
{
    const std::string low = Lower(path);
    for (const auto& [series, s] : g_series)
        if (const size_t at = low.find(series); at != std::string::npos)
        {
            std::string to = path;
            to.replace(at, series.size(), s.original.empty() ? s.hall : s.original);
            return to;
        }
    return path;
}

const char* hal::campaign::Ask(const char* command)
{
    static std::string answer;
    answer.clear();
    const std::string c = command ? command : "";
    const size_t colon = c.find(':');
    const std::string piece = c.substr(0, colon), rest = colon == std::string::npos ? "" : c.substr(colon + 1);
    if (!g_active)
        return "";
    if (piece == "art" || piece == "art2") // a ticket's series: the one it came from, then one its hall has
    {
        const Series* s = SeriesOfText(rest.c_str());
        answer = !s ? rest : piece == "art2" || s->original.empty() ? s->hall : s->original;
    }
    else if (piece == "dealers")
        answer = dealers::Ask(rest);
    else if (piece == "progress")
        answer = progress_play::Ask(rest);
    return answer.c_str();
}

bool hal::campaign::MenuScript(const char* path, std::string& text)
{
    if (!g_active || !path)
        return false;
    std::string p = path;
    if (!p.empty() && p[0] == '/')
        p.erase(0, 1);
    const std::vector<std::string> files = MenuScriptFiles();
    if (std::find(files.begin(), files.end(), p) == files.end())
        return false;
    const bool had = !text.empty();
    if (!had)
    {
        const std::vector<uint8_t> d = hal::DiscVolumeFile(p.c_str());
        text.assign(d.begin(), d.end());
        if (text.empty())
            return false;
    }
    bool changed = false;
    if (p == "projects/gtmode/gtmode.adc")
        changed |= HallScript(text);
    if (p == "projects/quick-championship/quick-championship.adc")
        changed |= ChampionshipScript(text);
    changed |= dealers::Script(p.c_str(), text);
    changed |= progress_play::Script(p.c_str(), text);
    if (!changed && !had)
        text.clear();
    return changed;
}

std::vector<std::string> hal::campaign::MenuScriptFiles()
{
    if (!g_active)
        return {};
    std::vector<std::string> files{ "projects/gtmode/gtmode.adc", "projects/quick-championship/quick-championship.adc" };
    for (const std::string& f : dealers::Files())
        files.push_back(f);
    for (const std::string& f : progress_play::Files())
        files.push_back(f);
    return files;
}

// ---- the game's side (src/game/include/campaign.h)

// The cars of a race being set up: the campaign's own count for it, else no more than the player's Extended Grid gives (the
// grid is made bigger than that for the campaign's largest field)
extern "C" int GT4_GAME_ABI gt4_campaign_field(const char* code, int n)
{
    if (!hal::campaign::g_active || !code)
        return n;
    if (const auto r = g_races.find(code); r != g_races.end() && r->second.cars > 0)
    {
        Log("campaign: %s: %d cars", code, r->second.cars);
        return r->second.cars;
    }
    return std::min(n, std::max(hal::campaign::g_playerGrid, 6));
}
extern "C" int GT4_GAME_ABI gt4_campaign_laps_set(const char* label)
{
    if (!hal::campaign::g_active || !label)
        return 0;
    const auto r = g_races.find(label);
    return r != g_races.end() && r->second.laps;
}
extern "C" int GT4_GAME_ABI gt4_campaign_place(const char* label)
{
    if (!hal::campaign::g_active || !label)
        return 0;
    const auto r = g_races.find(label);
    return r == g_races.end() ? 0 : r->second.place;
}
extern "C" int GT4_GAME_ABI gt4_campaign_start(const char* label) // 1 rolling, 2 standing, 0: not said
{
    if (!hal::campaign::g_active || !label)
        return 0;
    const auto r = g_races.find(label);
    return r == g_races.end() || r->second.start < 0 ? 0 : r->second.start ? 1 : 2;
}
extern "C" const char* GT4_GAME_ABI gt4_campaign_alias(const char* key)
{
    const char* a = hal::campaign::Alias(key);
    return a ? hal::GameString(a) : nullptr;
}
extern "C" const char* GT4_GAME_ABI gt4_campaign_menu(const char* command)
{
    return hal::GameString(hal::campaign::Ask(command));
}
