// The 3D cabins' fittings: what is chosen, its page's rows and gt4.ini's lines (cockpit_fit.h).
#include "cockpit_fit.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <sstream>

#include "cockpit_cabin.h"
#include "cockpit_dash.h"
#include "hal/cockpit_seat.h"
#include "hal/chase_camera.h"
#include "livery.h"
#include "log.h"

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

// (the tour's ways: degrees round and up)
static const struct { float turn, tilt; } kTour[] = { { 0, 0 }, { -42, -6 }, { 42, -6 }, { -100, -8 }, { 100, -8 }, { 0, 28 }, { 0, -32 }, { 155, -10 } };
static const char* const g_aim = getenv("GT4_SEAT_AIM"); // (a file: "<x> <y> <z> <field of view>", metres in the car: the tour is of this place alone, with the steering wheel and without; a second line: of the two places, without)
static const int kWays = g_aim ? 2 : int(std::size(kTour));
static std::atomic<int> g_tour{ getenv("GT4_SEAT_TOUR") ? 0 : -1 }; // the one now
static bool g_tourDumped[2] = {};
bool TourView(float& turn, float& tilt, float& fov)
{
    const int n = g_tour;
    fov = 0;
    if (n < 0)
        return false;
    if (g_aim)
    {
        static ULONGLONG read = 0;
        static float places[2][4] = {};
        static bool two = false;
        if (const ULONGLONG now = GetTickCount64(); now - read > 200)
        {
            read = now;
            if (FILE* f = fopen(g_aim, "r"))
            {
                float a[2][4];
                int lines = 0;
                while (lines < 2 && fscanf(f, "%f %f %f %f", &a[lines][0], &a[lines][1], &a[lines][2], &a[lines][3]) == 4)
                    lines++;
                two = lines == 2;
                for (int i = 0; i < 2 && lines; i++)
                    std::copy(a[two ? i : 0], a[two ? i : 0] + 4, places[i]);
                fclose(f);
            }
        }
        dash::SetMode(two || n % kWays ? dash::kDials : dash::kFull);
        const float* const at = places[n % kWays];
        float eye[3];
        turn = tilt = 0;
        if (at[3] > 0 && dash::SeatEye(eye))
        {
            const float x = at[0] - eye[0], y = at[1] - eye[1], z = eye[2] - at[2];
            turn = std::atan2(x, z) * 57.29578f, tilt = std::atan2(y, std::hypot(x, z)) * 57.29578f, fov = at[3];
        }
        return true;
    }
    turn = kTour[n % kWays].turn, tilt = kTour[n % kWays].tilt;
    return true;
}
bool Aimed() { return g_aim && g_tour >= 0; }
int TourShot()
{
    if (g_tour < 0)
        return 0;
    static ULONGLONG away = 0, waits = 0, from = 0; // (since when it is not the view, waits for the racing interior, looks this way)
    static int settled = 0, tour = 0;
    static bool first = true, over = false;
    const ULONGLONG now = GetTickCount64();
    const auto end = [&](const char* why) { Log("seat tour: over %d%s", tour, why), over = true; };
    if (!SeatViewShown()) // (between two races)
    {
        if (!away)
            away = now;
        if (now - away > 300 && (over || g_tour != 0))
            over = false, first = true, settled = 0, waits = 0, tour++, g_tourDumped[0] = g_tourDumped[1] = false, g_tour = 0;
        return 0;
    }
    away = 0;
    if (over)
        return 0;
    const int n = g_tour;
    const auto c = cabin::Now();
    if (!dash::CabinThere() || !c || c->stripped != (n >= kWays))
    {
        settled = 0;
        if (n == kWays && !waits)
            waits = now;
        if (n == kWays && now - waits > 2500)
            end(", no racing interior");
        return 0;
    }
    if (settled++ == 0)
        from = now;
    const bool wait = first || n == kWays; // (its light and paint are still coming)
    if (settled < (wait ? 50 : 14) || now - from < (wait ? g_aim && first ? 3200u : 1200u : 250u))
        return 0;
    first = false, settled = 0;
    if (n == 2 * kWays - 1)
        end("");
    else
        g_tour = n + 1;
    return tour * 1000 + (n < kWays ? n + 1 : 101 + n - kWays);
}
const char* TourDump()
{
    static const char* to = getenv("GT4_BODY_DUMP");
    static std::string back = to ? std::string(to) + ".back" : "";
    static const int second = getenv("GT4_BODY_DUMP_WAY") ? atoi(getenv("GT4_BODY_DUMP_WAY")) : kWays - 1;
    static int same = 0, last = -1;
    const int n = g_tour;
    if (!to || (n != 0 && n != second) || !dash::CabinThere())
        return nullptr;
    same = n == last ? same + 1 : 0, last = n;
    bool& done = g_tourDumped[n != 0];
    if (done || same < 10)
        return nullptr;
    done = true;
    return n ? back.c_str() : to;
}

Fit For(const std::string& car)
{
    if (const int n = g_tour; n >= 0) // (each as its maker left it)
    {
        Fit f;
        f.of[kInterior] = n < kWays ? kStreet : kRacing;
        return f;
    }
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
