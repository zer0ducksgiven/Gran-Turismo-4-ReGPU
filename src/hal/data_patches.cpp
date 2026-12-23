// Data patches: the numbers of the game's cars and events, changed by the .ini files of the patches folder beside
// gt4pc.exe. Several files work together: they are read by name, each from where the last one left things.
//
//   [car:civic_r_97]        a car, or several: [car:civic_r_97, civic_r_98], [car:civic_*], [car:*]
//       price, year, power (PS), weight (kg), front_weight (%), rev_limit (rpm), gears, final_drive, brakes, brakes_front,
//       brakes_rear, grip, grip_front, grip_rear (%), drag
//   [event:am_sunday]       all its races; [event:am_sunday_0001] one of them
//       laps, time_limit, prizes, bonus, course, years, min_power, max_weight, max_length, and the words of an
//       event's [entry] (src/hal/ini_text.h): license, drivetrain, aspiration, cars, tires, country
//   [table:gear:label]      any row of a table: @0x18:u16 = 4000 (u8 s8 u16 s16 u32 s32)
//
// A number is the new value, or a change of the old one: +10%, 150% (of it), -50, x1.5.
//
// Installed mods can have such files too, with switches and options (src/hal/data_mods.h): they are read first, so that
// the player's own have the last word.
//
// The rows are changed here, on a copy of the disc's, and what differs at the end goes to Vspec's table edits
// (src/hal/vspec.cpp), byte by byte. Rows are only ever changed, never added: a save names a car's parts by their rows.
//
// The columns: GT4 Revisited's docs/formats/database.md (github.com/matt-pulsipher/GT4-revisited, MIT), checked against the
// disc. Every car of the disc has its own rows for the parts it is sold with, so a change stays with its car.
#include "hal/data_patches.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include "hal/data_mods.h"
#include "hal/ini_text.h"
#include "hal/vspec.h"
#include "host/log.h"

namespace
{
using Row = std::vector<uint8_t>;
struct Data
{
    std::map<std::string, uint32_t> names;
    std::map<uint32_t, Row> rows, disc;
    bool ok = false;
};

std::filesystem::path g_dir;
std::string g_edits;
std::map<std::string, Data> g_tables; // only while the files are read
std::map<const Row*, double> g_finals; // gearboxes whose final drive was changed: by how much, which is in the gears

Data& Table(const std::string& name)
{
    const auto at = g_tables.find(name);
    if (at != g_tables.end())
        return at->second;
    Data& t = g_tables[name];
    hal::VspecNames(name.c_str(), t.names);
    t.ok = hal::VspecRows(name.c_str(), t.rows);
    t.disc = t.rows;
    return t;
}

// A number in a row: how it is kept (scale: kept = value * scale), and what it may be
struct Cell
{
    uint32_t at;
    const char* type; // u8 s8 u16 s16 u32 s32
    double scale = 1, low = 0, high = 4294967295.0;
};
int Bytes(const char* type)
{
    const std::string t = type;
    return t == "u8" || t == "s8" ? 1 : t == "u16" || t == "s16" ? 2 : t == "u32" || t == "s32" ? 4 : 0;
}
double Read(const Row& r, const Cell& c)
{
    uint32_t v = 0;
    const int n = Bytes(c.type);
    memcpy(&v, &r[c.at], n);
    const double kept = c.type[0] == 'u' ? double(v) : n == 1 ? double(int8_t(v)) : n == 2 ? double(int16_t(v)) : double(int32_t(v));
    return kept / c.scale;
}
void Write(Row& r, const Cell& c, double value)
{
    const int n = Bytes(c.type);
    const double top = std::ldexp(1.0, 8 * n), kept = std::round(std::clamp(value, c.low, c.high) * c.scale);
    const uint32_t v = uint32_t(int64_t(c.type[0] == 'u' ? std::clamp(kept, 0.0, top - 1) : std::clamp(kept, -top / 2, top / 2 - 1)));
    memcpy(&r[c.at], &v, n);
}

// "250", "+10%", "150%", "-50", "x1.5": the new value of one that was; false when it is none of those
bool Change(const std::string& text, double was, double& now)
{
    const bool times = !text.empty() && (text[0] == 'x' || text[0] == 'X'), by = !text.empty() && (text[0] == '+' || text[0] == '-');
    const char* from = text.c_str() + times;
    char* end = nullptr;
    const double v = strtod(from, &end);
    if (end == from || !std::isfinite(v))
        return false;
    while (*end == ' ')
        end++;
    if (*end == '%' && !times)
        now = was * (v / 100 + by), end++;
    else
        now = times ? was * v : by ? was + v : v;
    return !*end;
}

struct Patcher
{
    const hal::ModText& from;
    int changes = 0;
    mutable int odd = 0;
    template <typename... A> void Say(const char* f, A... a) const
    {
        char b[256];
        snprintf(b, sizeof b, f, a...);
        Log("patches: %s: %s", from.label.c_str(), b);
        if (!odd++) // (the launcher has room for one)
            hal::DataModSaid(from, b);
    }

    bool Set(Row* r, const Cell& c, const std::string& text)
    {
        double v = 0;
        if (!r || c.at + Bytes(c.type) > r->size() || !Change(text, Read(*r, c), v))
            return false;
        Write(*r, c, v);
        return true;
    }
    // the row of the car's own part: pair table - 1 of the DEFAULT_PARTS row its GENERIC_CAR row names
    static Row* Part(uint32_t car, const char* table, int number)
    {
        Data& cars = Table("GENERIC_CAR");
        Data& parts = Table("DEFAULT_PARTS");
        const auto c = cars.rows.find(car);
        uint32_t ref[2] = {};
        if (c == cars.rows.end() || c->second.size() < 4)
            return nullptr;
        memcpy(ref, c->second.data(), 4);
        const auto p = parts.rows.find(ref[0]);
        const size_t at = size_t(number - 1) * 8;
        if (p == parts.rows.end() || at + 8 > p->second.size())
            return nullptr;
        memcpy(ref, &p->second[at], 8);
        Data& t = Table(table);
        const auto r = ref[1] == uint32_t(number) ? t.rows.find(ref[0]) : t.rows.end();
        return r == t.rows.end() ? nullptr : &r->second;
    }

    static double CurvePower(const Row& e) // PS, from the torque curve (0.01 kgf m, by 100 rpm) and the output factor
    {
        double most = 0;
        for (uint32_t i = 0; i < 24 && i < e[0x54]; i++)
            most = std::max(most, Read(e, { 0x1E + 2 * i, "u16" }) * e[0x55 + i]);
        return most / 716.2 * e[0x6F] / 100;
    }
    static double Power(const Row& e) // the catalogue's, where it has one (the race cars' says 1)
    {
        const double catalogue = Read(e, { 0x1A, "u16" }), curve = CurvePower(e);
        return catalogue > curve * 0.5 && catalogue < curve * 2 ? catalogue : curve;
    }
    bool SetPower(Row* e, const std::string& text)
    {
        if (!e || e->size() < 113)
            return false;
        const double was = Power(*e);
        double now = 0;
        if (was <= 0 || !Change(text, was, now))
            return false;
        double most = 0;
        for (uint32_t i = 0; i < 24; i++)
            most = std::max(most, Read(*e, { 0x1E + 2 * i, "u16" }));
        const double times = std::min(std::clamp(now, 1.0, 3000.0) / was, 65535 / std::max(most, 1.0));
        for (uint32_t at = 0x1A; at < 0x1E + 48; at += 2) // the catalogue's power and torque, and the curve
            if (const double v = Read(*e, { at, "u16" }); v > 1)
                Write(*e, { at, "u16" }, v * times);
        return true;
    }

    bool Car(uint32_t car, const std::string& key, const std::string& text)
    {
        Data& cars = Table("GENERIC_CAR");
        const auto c = cars.rows.find(car);
        Row* row = c == cars.rows.end() ? nullptr : &c->second;
        if (key == "price")
            return Set(row, { 8, "u32", 1, 0, 100000000 }, text);
        if (key == "year")
            return Set(row, { 12, "u16", 1, 0, 2100 }, text);
        if (key == "power")
            return SetPower(Part(car, "ENGINE", 12), text);
        if (key == "rev_limit")
        {
            Row* e = Part(car, "ENGINE", 12);
            if (!e || e->size() < 113)
                return false;
            const Cell shift{ 0x50, "u8", 0.01 }, rev{ 0x51, "u8", 0.01, 1000, 25000 };
            const double was = Read(*e, rev);
            if (!Set(e, rev, text))
                return false;
            Write(*e, shift, Read(*e, shift) + Read(*e, rev) - was); // the driving aids and the computer change gear with it
            return true;
        }
        if (key == "weight")
        {
            Row* r = Part(car, "CHASSIS", 6);
            const Cell race{ 6, "u16", 1, 100, 20000 }, shown{ 12, "u16", 1, 0, 20000 };
            const bool both = r && Read(*r, race) == Read(*r, shown);
            if (!Set(r, race, text))
                return false;
            if (both)
                Write(*r, shown, Read(*r, race));
            return true;
        }
        if (key == "front_weight") // (percent itself: 53% would read as that much of the old one)
            return !text.empty() && (text.back() != '%' || text[0] == '+' || text[0] == '-') && Set(Part(car, "CHASSIS", 6), { 0x1C, "u8", 1, 20, 80 }, text);
        if (key == "grip" || key == "grip_front" || key == "grip_rear") // (the game keeps the low byte: 76.8 to 102.3)
        {
            Row* r = Part(car, "CHASSIS", 6);
            return (key == "grip_rear" || Set(r, { 0x0E, "u16", 10, 76.8, 102.3 }, text)) &&
                (key == "grip_front" || Set(r, { 0x10, "u16", 10, 76.8, 102.3 }, text));
        }
        if (key == "brakes" || key == "brakes_front" || key == "brakes_rear")
        {
            Row* r = Part(car, "BRAKE", 1);
            return (key == "brakes_rear" || Set(r, { 3, "u8", 1, 1, 255 }, text)) && (key == "brakes_front" || Set(r, { 4, "u8", 1, 1, 255 }, text));
        }
        if (key == "drag")
            return Set(Part(car, "RACINGMODIFY", 7), { 0x0C, "u8", 100, 0.01, 2.55 }, text);
        // The save has the final drive of each car in the garage (and its other settings: downforce, suspension), from when it
        // was bought. So the gears take the change: the car drives the same, and the save stays as the game would have it
        if (key == "final_drive")
        {
            Row* r = Part(car, "GEAR", 11);
            if (!r || r->size() < 45 || (*r)[0x23])
                return false;
            const double stock = Read(*r, { 0x1C, "u16", 1000 });
            double& times = g_finals.try_emplace(r, 1.0).first->second;
            double now = 0;
            if (stock <= 0 || !Change(text, stock * times, now) || now < 0.5 || now > 20)
                return false;
            for (uint32_t at = 0; at <= 0x16; at += 2) // the gears, and reverse
                Write(*r, { at, "u16", 1000 }, Read(*r, { at, "u16", 1000 }) * now / (stock * times));
            times = now / stock;
            return true;
        }
        if (key == "gears")
        {
            Row* r = Part(car, "GEAR", 11);
            const std::vector<std::string> gears = hal::IniList(text);
            if (!r || r->size() < 45 || (*r)[0x23] || (*r)[0x24] < 2 || gears.empty() || gears.size() > 7) // (a gearbox without steps has none)
                return false;
            for (uint32_t i = 0; i < 11; i++)
            {
                const double v = i < gears.size() ? strtod(gears[i].c_str(), nullptr) : 0;
                if (i < gears.size() && !(v >= 0.1 && v <= 20))
                    return false;
            }
            const auto final = g_finals.find(r);
            const double times = final == g_finals.end() ? 1 : final->second;
            for (uint32_t i = 0; i < 11; i++)
                Write(*r, { 2 * i, "u16", 1000 }, i < gears.size() ? strtod(gears[i].c_str(), nullptr) * times : 0);
            (*r)[0x24] = uint8_t(gears.size());
            return true;
        }
        return false;
    }

    bool Event(uint32_t race, const std::string& key, const std::string& text)
    {
        Row& r = Table("RACE").rows[race];
        if (r.size() < 151)
            return false;
        for (const hal::EventWord& w : hal::EventWords())
            if (key == w.key)
            {
                const int v = hal::IniWord(text, w.words);
                if (v >= 0)
                    r[w.at] = uint8_t(v);
                return v >= 0;
            }
        if (key == "prizes")
        {
            const std::vector<std::string> prizes = hal::IniList(text);
            if (prizes.empty())
                return false;
            const bool all = prizes.size() == 1 && (!isdigit(uint8_t(prizes[0][0])) || prizes[0].back() == '%'); // one change is for all six: +50%, x2
            for (uint32_t i = 0; i < 6 && (all || i < prizes.size()); i++)
                if (!Set(&r, { 0x20 + 2 * i, "u16", 0.01 }, prizes[all ? 0 : i]))
                    return false;
            return true;
        }
        if (key == "course")
        {
            Data& courses = Table("COURSE");
            const auto c = courses.names.find(text);
            int cars = 0; // the most any race of the disc has there: without one it is no place to race
            if (c != courses.names.end())
                for (const auto& other : Table("RACE").disc)
                    if (other.second.size() > 0x3E && !memcmp(other.second.data(), &c->second, 4))
                        cars = std::max<int>(cars, other.second[0x3E]);
            if (cars < 2 || cars < std::min<int>(r[0x3E], 6))
                return false;
            memcpy(r.data(), &c->second, 4);
            return true;
        }
        if (key == "years")
        {
            const size_t dash = text.find('-');
            const double from = strtod(text.c_str(), nullptr), to = dash == std::string::npos ? from : strtod(text.c_str() + dash + 1, nullptr);
            Write(r, { 0x38, "s16", 1, 0, 2100 }, from);
            Write(r, { 0x3A, "s16", 1, 0, 2100 }, to);
            return true;
        }
        if (key == "laps") // (a race by time has none)
            return r[0x43] && Set(&r, { 0x43, "u8", 1, 1, 255 }, text);
        if (key == "time_limit")
            return !r[0x43] && Set(&r, { 0x18, "u16", 1, 1, 1440 }, text);
        static const struct
        {
            const char* key;
            Cell cell;
        } cells[] = {
            { "bonus", { 0x2C, "s16", 0.01, 0, 3276700 } },
            { "min_power", { 0x92, "u8", 0.1, 0, 2550 } },
            { "max_weight", { 0x94, "u8", 0.1, 0, 2550 } },
            { "max_length", { 0x95, "u8", 0.01, 0, 25500 } },
        };
        for (const auto& c : cells)
            if (key == c.key)
                return Set(&r, c.cell, text);
        return false;
    }

    // the rows a section's list of names means; series: a name may be an event's, without its race's four digits
    std::vector<uint32_t> Rows(const Data& t, const std::string& list, bool series) const
    {
        std::vector<uint32_t> rows;
        for (const std::string& w : hal::IniList(list))
        {
            const size_t had = rows.size();
            const std::string start = w.back() == '*' ? w.substr(0, w.size() - 1) : std::string();
            for (const auto& n : t.names)
                if (w.back() == '*' ? !n.first.compare(0, start.size(), start)
                                    : n.first == w || (series && n.first.size() == w.size() + 5 && !n.first.compare(0, w.size() + 1, w + "_")))
                    if (t.rows.count(n.second))
                        rows.push_back(n.second);
            if (rows.size() == had)
                Say("there is no %s", w.c_str());
        }
        return rows;
    }

    void Section(const hal::IniSection& s)
    {
        const size_t colon = s.name.find(':');
        const std::string kind = hal::IniTrim(s.name.substr(0, colon));
        std::string rest = colon == std::string::npos ? std::string() : hal::IniTrim(s.name.substr(colon + 1)), table;
        if (kind == "table")
        {
            const size_t next = rest.find(':');
            for (const char c : hal::IniTrim(rest.substr(0, next)))
                table += char(toupper(uint8_t(c)));
            rest = next == std::string::npos ? std::string() : hal::IniTrim(rest.substr(next + 1));
        }
        else if (kind == "car")
            table = "GENERIC_CAR";
        else if (kind == "event")
            table = "RACE";
        if (table.empty() || rest.empty())
            return Say("[%s] is not known, left out", s.name.c_str());
        if (table.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") != std::string::npos || !Table(table).ok)
            return Say("[%s]: the disc has no table %s that can be changed", s.name.c_str(), table.c_str());
        const std::vector<uint32_t> rows = Rows(Table(table), rest, kind == "event");
        for (const auto& k : s.keys)
        {
            int done = 0;
            for (const uint32_t row : rows)
            {
                bool ok = false;
                if (kind == "car")
                    ok = Car(row, k.first, k.second);
                else if (kind == "event")
                    ok = Event(row, k.first, k.second);
                else if (const size_t type = k.first.find(':'); k.first[0] == '@' && type != std::string::npos && Bytes(k.first.c_str() + type + 1))
                {
                    const Cell c{ uint32_t(strtoul(k.first.c_str() + 1, nullptr, 0)), k.first.c_str() + type + 1, 1, -2147483648.0, 4294967295.0 };
                    ok = c.at < 4096 && Set(&Table(table).rows[row], c, k.second);
                }
                done += ok;
            }
            changes += done;
            if (!done && !rows.empty())
                Say("[%s] %s = %s cannot be used, left out", s.name.c_str(), k.first.c_str(), k.second.c_str());
        }
    }
};

// names.txt in the folder: the disc's cars and events with the numbers there are to change. Made once
void WriteNames()
{
    Data& cars = Table("GENERIC_CAR");
    Data& races = Table("RACE");
    std::string text = "The disc's cars and events, for patches (README.md, \"Data patches\"). Delete this file to have it made again.\r\n\r\nCARS\r\n";
    char b[256];
    for (const auto& n : cars.names)
    {
        const auto c = cars.rows.find(n.second);
        const Row* chassis = Patcher::Part(n.second, "CHASSIS", 6);
        const Row* engine = Patcher::Part(n.second, "ENGINE", 12);
        if (c == cars.rows.end() || c->second.size() < 24 || !chassis || !engine || engine->size() < 113)
            continue;
        snprintf(b, sizeof b, "%-32s price %.0f, power %.0f, weight %.0f, rev_limit %.0f\r\n", n.first.c_str(), Read(c->second, { 8, "u32" }),
            Patcher::Power(*engine), Read(*chassis, { 6, "u16" }), Read(*engine, { 0x51, "u8", 0.01 }));
        text += b;
    }
    text += "\r\nEVENTS\r\n";
    for (const auto& n : races.names)
        if (const auto r = races.rows.find(n.second); r != races.rows.end() && r->second.size() == 151)
        {
            snprintf(b, sizeof b, "%-32s laps %d, prizes", n.first.c_str(), r->second[0x43]);
            text += b;
            for (uint32_t i = 0; i < 6; i++)
                snprintf(b, sizeof b, " %.0f", Read(r->second, { 0x20 + 2 * i, "u16", 0.01 })), text += b;
            text += "\r\n";
        }
    hal::IniWrite(g_dir / "names.txt", text, CREATE_NEW);
}
}

void hal::DataPatchesFolder(const std::filesystem::path& dir) { g_dir = dir; }
const std::string& hal::DataPatchesEdits() { return g_edits; }

void hal::DataPatchesStart()
{
    static std::atomic<bool> started{ false }; // (the tables ask first: vspec.cpp makes them before the game's own start reaches here)
    if (started.exchange(true))
        return;
    std::vector<ModText> files = DataModPatches();
    const std::vector<std::filesystem::path> own = IniFiles(g_dir);
    for (const auto& f : own)
        files.push_back({ "", "", f.filename().string(), f.stem().string(), IniRead(f) });
    if (files.empty())
        return;
    if (!Table("GENERIC_CAR").ok || !Table("DEFAULT_PARTS").ok || !Table("RACE").ok)
        return Log("patches: the disc's tables did not read, no patches");
    std::error_code ec;
    if (!own.empty() && !std::filesystem::exists(g_dir / "names.txt", ec))
        WriteNames();
    for (const auto& f : files)
    {
        Patcher p{ f };
        for (const IniSection& s : IniParse(f.text))
            p.Section(s);
        Log("patches: %s: %d changes", f.label.c_str(), p.changes);
    }
    for (const auto& t : g_tables)
        for (const auto& r : t.second.rows)
        {
            const auto was = t.second.disc.find(r.first);
            if (was == t.second.disc.end() || was->second == r.second)
                continue;
            char b[48];
            snprintf(b, sizeof b, " 0x%08X", unsigned(r.first));
            g_edits += t.first + b;
            for (size_t i = 0; i < r.second.size(); i++)
                if (r.second[i] != was->second[i])
                    snprintf(b, sizeof b, " @%u:u8=%u", unsigned(i), unsigned(r.second[i])), g_edits += b;
            g_edits += "\n";
        }
    if (getenv("GT4_PATCHES_LOG")) // every changed byte, as Vspec edits
        for (size_t i = 0, e; i < g_edits.size(); i = e + 1)
            e = g_edits.find('\n', i), Log("patches: %s", g_edits.substr(i, std::min<size_t>(e - i, 400)).c_str());
    g_tables.clear();
    g_finals.clear();
}
