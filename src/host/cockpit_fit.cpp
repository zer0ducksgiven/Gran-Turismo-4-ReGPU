// The 3D cabins' fittings: what is chosen, its page's rows and gt4.ini's lines (cockpit_fit.h).
#include "cockpit_fit.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <mutex>
#include <sstream>

#include "hal/chase_camera.h"
#include "livery.h"

namespace fit
{
namespace
{
struct Choice { const char* key; const char* name; };
struct Row { const char* key; const char* label; std::vector<Choice> choices; };
const std::vector<Choice>& Colours()
{
    static const std::vector<Choice> all = { { "own", "Standard" }, { "body", "The car's paint" }, { "black", "Black" }, { "grey", "Grey" }, { "silver", "Silver" }, { "white", "White" },
        { "red", "Red" }, { "orange", "Orange" }, { "yellow", "Yellow" }, { "green", "Green" }, { "blue", "Blue" }, { "navy", "Navy" }, { "tan", "Tan" }, { "brown", "Brown" } };
    return all;
}
const float kColours[][3] = { {}, {}, { 0.115f, 0.115f, 0.120f }, { 0.36f, 0.36f, 0.37f }, { 0.60f, 0.61f, 0.62f }, { 0.86f, 0.86f, 0.84f }, { 0.62f, 0.07f, 0.06f }, { 0.86f, 0.34f, 0.05f },
    { 0.86f, 0.66f, 0.06f }, { 0.08f, 0.38f, 0.17f }, { 0.07f, 0.24f, 0.62f }, { 0.08f, 0.12f, 0.27f }, { 0.62f, 0.47f, 0.31f }, { 0.31f, 0.18f, 0.11f } };
const Row& RowOf(int what)
{
    static const Row all[kWhats] = {
        { "interior", "Interior", { { "street", "Street" }, { "racing", "Racing" } } },
        { "wheel", "Steering wheel", { { "own", "Standard" }, { "suede", "Suede, round" }, { "flat", "Flat-bottomed" }, { "deep", "Deep dish" }, { "gt", "GT racing" }, { "classic", "Classic" } } },
        { "cage", "Roll cage", { { "own", "Standard" }, { "none", "None" }, { "half", "Half cage" }, { "full", "Full cage" } } },
        { "seats", "Seats", { { "own", "Standard" }, { "one", "Racing, driver's only" }, { "two", "Racing, both" } } },
        { "lever", "Gear lever", { { "own", "Standard" }, { "pattern", "H pattern" }, { "sequential", "Sequential" } } },
        { "seat_colour", "Seat colour", Colours() }, { "belt_colour", "Belt colour", Colours() }, { "cage_colour", "Cage colour", Colours() },
        { "metal_colour", "Bare metal", Colours() }, { "dash_colour", "Dashboard", Colours() },
        { "gauge", "Boost gauge", { { "own", "With a turbo kit" }, { "always", "Always" }, { "never", "Never" } } } };
    return all[what];
}
constexpr char kKey[] = "cockpit_interior";
enum { kWho, kFirst, kReset = kFirst + kWhats, kBack, kRows };

std::mutex g_lock;
Fit g_all;
std::map<std::string, Fit> g_cars; // (kept when reset: gt4.ini's line is then all "own")
bool g_thisCar = true;

std::string Plain(const std::string& s)
{
    std::string o;
    for (const char c : s)
        if (const char l = c >= 'A' && c <= 'Z' ? char(c + 32) : c; (l >= 'a' && l <= 'z') || (l >= '0' && l <= '9'))
            o += l;
    return o;
}
// "racing wheel=flat cage=half": what is not named is standard. A car's own line "same": as all cars
std::string Text(const Fit& f)
{
    std::string o = RowOf(kInterior).choices[size_t(f.of[kInterior])].key;
    for (int k = kInterior + 1; k < kWhats; k++)
        if (f.of[k])
            o += std::string(" ") + RowOf(k).key + "=" + RowOf(k).choices[size_t(f.of[k])].key;
    return o;
}
Fit Read(const std::string& value)
{
    Fit f;
    std::istringstream in(value);
    for (std::string w; in >> w;)
    {
        const size_t eq = w.find('=');
        const std::string key = eq == std::string::npos ? "interior" : w.substr(0, eq), what = eq == std::string::npos ? w : w.substr(eq + 1);
        for (int k = 0; k < kWhats; k++)
            if (key == RowOf(k).key)
                for (size_t c = 0; c < RowOf(k).choices.size(); c++)
                    if (what == RowOf(k).choices[c].key)
                        f.of[k] = int(c);
    }
    return f;
}
// Under g_lock. The one changed: a car's starts as all cars' is
Fit Shown(const std::string& car)
{
    if (g_thisCar)
        if (const auto at = g_cars.find(car); at != g_cars.end())
            return at->second;
    return g_all;
}
}

Fit For(const std::string& car)
{
    std::lock_guard lock(g_lock);
    const auto at = g_cars.find(car);
    return at == g_cars.end() ? g_all : at->second;
}
const float* Colour(int n) { return n > kBodyColour && n < int(std::size(kColours)) ? kColours[n] : nullptr; }

int PageRows(ChasePageRow* rows, int max)
{
    if (max < kRows)
        return 0;
    const std::string car = Plain(livery::PlayerCar());
    std::lock_guard lock(g_lock);
    const Fit f = Shown(car);
    for (int i = 0; i < kRows; i++)
        rows[i] = ChasePageRow{}, rows[i].fill = -1;
    strncpy_s(rows[kWho].label, "Change it for", _TRUNCATE);
    rows[kWho].choices = 2, rows[kWho].choice = g_thisCar;
    strncpy_s(rows[kWho].names[0], "All cars", _TRUNCATE), strncpy_s(rows[kWho].names[1], "This car", _TRUNCATE);
    for (int k = 0; k < kWhats; k++)
    {
        ChasePageRow& r = rows[kFirst + k];
        const Row& row = RowOf(k);
        strncpy_s(r.label, row.label, _TRUNCATE);
        if (k == kInterior)
        {
            r.choices = 2, r.choice = f.of[k];
            strncpy_s(r.names[0], row.choices[0].name, _TRUNCATE), strncpy_s(r.names[1], row.choices[1].name, _TRUNCATE);
        }
        else
            strncpy_s(r.value, row.choices[size_t(f.of[k])].name, _TRUNCATE);
    }
    strncpy_s(rows[kReset].label, g_thisCar ? "This car as all cars" : "Reset all cars' setting", _TRUNCATE), rows[kReset].button = true;
    strncpy_s(rows[kBack].label, "Back to the seat", _TRUNCATE), rows[kBack].button = true;
    return kRows;
}

ownwheel::Did PageAdjust(int row, int dir)
{
    using ownwheel::Did;
    if (row == kBack)
        return dir == 0 ? Did::Leave : Did::Nothing;
    const std::string car = Plain(livery::PlayerCar());
    std::lock_guard lock(g_lock);
    if (row == kWho)
    {
        const bool to = dir == 0 ? !g_thisCar : dir > 0;
        return to == g_thisCar ? Did::Nothing : (g_thisCar = to, Did::Changed);
    }
    if (row == kReset)
    {
        if (dir != 0)
            return Did::Nothing;
        if (!g_thisCar)
            g_all = Fit{};
        else if (const auto at = g_cars.find(car); at != g_cars.end())
            at->second = g_all;
        return Did::Changed;
    }
    const int what = row - kFirst;
    if (what < 0 || what >= kWhats || (g_thisCar && car.empty()))
        return Did::Nothing;
    Fit f = Shown(car);
    const int n = int(RowOf(what).choices.size());
    f.of[what] = (f.of[what] + (dir < 0 ? n - 1 : 1)) % n;
    (g_thisCar ? g_cars[car] : g_all) = f;
    return Did::Changed;
}

ownwheel::Did PageReset(int row)
{
    const int what = row - kFirst;
    if (what < 0 || what >= kWhats)
        return ownwheel::Did::Nothing;
    const std::string car = Plain(livery::PlayerCar());
    std::lock_guard lock(g_lock);
    Fit f = Shown(car);
    if (!f.of[what] || (g_thisCar && car.empty()))
        return ownwheel::Did::Nothing;
    f.of[what] = 0;
    (g_thisCar ? g_cars[car] : g_all) = f;
    return ownwheel::Did::Changed;
}

bool SettingsKey(const std::string& key, const std::string& value)
{
    if (key.rfind(kKey, 0) != 0)
        return false;
    std::lock_guard lock(g_lock);
    if (key.size() == sizeof kKey - 1)
        g_all = Read(value);
    else if (const std::string car = Plain(key.substr(sizeof kKey - 1)); !car.empty())
    {
        if (value == "same")
            g_cars.erase(car);
        else
            g_cars[car] = Read(value);
    }
    return true;
}

void SettingsWanted(std::vector<std::pair<std::string, std::string>>& want)
{
    std::lock_guard lock(g_lock);
    want.emplace_back(kKey, Text(g_all));
    for (const auto& [car, f] : g_cars)
        want.emplace_back(std::string(kKey) + "_" + car, f == g_all ? "same" : Text(f));
}
}
