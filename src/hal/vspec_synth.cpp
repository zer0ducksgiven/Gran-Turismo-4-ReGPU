// The Event Synthesizer (docs/VSPEC-PLAN.md 36): a race of the player's own making, on the World Map. Its page asks the
// course (or a random one), the laps, how hard, and whether the other cars are like the player's (road or race cars) or
// of any class; the race is the one row of an event of ours (src/hal/mod_events.cpp, ModEventsOwn), filled in each time
// the game copies it (SynthRow), with opponents picked here (SynthPool).
//
// Opponents: GT4's stock opponents of each car (tools/vspec_synth_gen.py, vspec_synth_cars.h), those whose power to weight
// is nearest the player's car's times the level's factor: level 1 gives cars 30% slower for their weight, level 10 20%
// quicker. Their drivers' speed and braking go from 82% to 100% with the level. Prizes go by the race's length and level.
// The dirt and snow courses are for two cars and want their own tyres, as GT4's own races there do.
//
// The script's side (src/hal/vspec_script.cpp, SynthMenu) asks through MUtility::GetFormatString("@synth", ...):
//   "car|<label>|<power>|<weight>"  the car the player is in (its power as the game shows it, in HP)
//   "Course", "Laps", "Level", "Field"  a choice's text; with "+" or "-" after it, the next or the one before first
//   "start"  the race as chosen: "" when it can go, else why not
#include "solo_start.h"
#include "hal/challenge.h"
#include "hal/used_lots.h"
#include "hal/low_memory.h"
#include "hal/game_abi.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <atomic>
#include <mutex>
#include <random>
#include <string>
#include <vector>

#include <windows.h>

#include "hal/cheats.h"
#include "hal/mod_events.h"
#include "hal/auction.h"
#include "hal/vspec.h"
#include "hal/disc_volume.h"
#include "hal/vspec_synth_cars.h"
#include "host/log.h"

extern "C" int GT4_GAME_ABI gt4_rygar_prize(const char* race, int credits, unsigned place);

namespace
{
constexpr const char* kSeries = "am_zzsynthx"; // (a mod event's code: _zz marks ours)
constexpr const char* kBase = "am_sunday_0001";
constexpr int kMostLaps = 99;

std::mutex g_lock;
uint32_t g_key = 0; // the race's row
std::map<std::string, uint32_t> g_enemies, g_courses; // ENEMY_CARS and COURSE keys by name

// the choices: course 0 random, else 1 + its place in kSynthCourses
int g_course = 0, g_laps = 3, g_level = 5;
int g_draw = -1; // hidden course for Random until entry succeeds or Random is pressed again
bool g_editing = false; // the page left for GT4's course screen
bool g_mixed = false;
int g_cars = 6; // the field on a circuit (a rally stage or the drag strip is always two)
int g_grid = 0; // how the race starts: 0 as the Options screen says, 1 rolling, 2 standing (GT4_START_* in race_options.h)
std::string g_car;
int g_power = 0, g_weight = 0;

// the race as started
int g_raced = -1; // its course's place in kSynthCourses
int g_racedLaps = 0, g_racedLevel = 0, g_racedGrid = 0, g_racedCars = 6;
using Prizes = std::array<uint16_t, 6>; // RACE stores hundreds of credits
Prizes g_racedPrizes{};
std::atomic<bool> g_live{ false }; // the last race row the game read was ours
std::vector<uint32_t> g_pool;

const SynthCar* Car(const std::string& label)
{
    for (const SynthCar& c : kSynthCars)
        if (label == c.car)
            return &c;
    return nullptr;
}
bool Drag(const char* course) { return !strcmp(course, "lasvegas"); } // the drag strip
const char* Opponent(const SynthCar& c, int tire) { return tire == 3 ? c.dirt : tire == 4 ? c.snow : c.tarmac; }

std::string Text(const std::string& what)
{
    char b[64];
    if (what == "Course")
        return g_course ? kSynthCourses[g_course - 1].course : "random";
    if (what == "Laps")
        return snprintf(b, sizeof b, "%d", g_laps), b;
    if (what == "Level")
        return snprintf(b, sizeof b, "%d", g_level), b;
    if (what == "Field")
        return g_mixed ? "Any class" : "Like your car";
    if (what == "Cars")
        return g_course && kSynthCourses[g_course - 1].grid < 6 ? std::string("2") : (snprintf(b, sizeof b, "%d", g_cars), b);
    if (what == "Grid")
        return g_grid == 1 ? "Rolling" : g_grid == 2 ? "Standing" : "As in Options";
    return {};
}

void Change(const std::string& what, int by)
{
    const int courses = int(std::size(kSynthCourses)) + 1;
    if (what == "Course")
        g_course = (g_course + by + courses) % courses;
    else if (what == "Laps")
        g_laps = g_laps + by < 1 ? kMostLaps : g_laps + by > kMostLaps ? 1 : g_laps + by;
    else if (what == "Level")
        g_level = g_level + by < 1 ? 10 : g_level + by > 10 ? 1 : g_level + by;
    else if (what == "Field")
        g_mixed = !g_mixed;
    else if (what == "Cars")
        g_cars = g_cars + by < 2 ? 6 : g_cars + by > 6 ? 2 : g_cars + by;
    else if (what == "Grid")
        g_grid = (g_grid + by + 3) % 3;
}

// The page's drop-downs: each row's list, the place of its choice, a pick from it
constexpr int kLapChoices[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 15, 20, 25, 30, 40, 50, 75, 99 };
bool TwoCars() { return g_course && kSynthCourses[g_course - 1].grid < 6; }
std::vector<std::string> Items(const std::string& row)
{
    std::vector<std::string> list;
    char b[32];
    if (row == "Course")
    {
        list.push_back("random");
        for (const SynthCourse& c : kSynthCourses)
            if (g_courses.empty() || g_courses.count(c.course))
                list.push_back(c.course);
    }
    else if (row == "Laps")
    {
        if (g_course && Drag(kSynthCourses[g_course - 1].course))
            list.push_back("1");
        else
            for (const int n : kLapChoices)
                list.push_back(std::to_string(n));
    }
    else if (row == "Level")
        for (int i = 1; i <= 10; i++)
            list.push_back((snprintf(b, sizeof b, "%d / 10", i), b));
    else if (row == "Field")
        list = { "Like your car", "Any class" };
    else if (row == "Cars")
    {
        if (TwoCars())
            list.push_back("2");
        else
            for (int i = 2; i <= 6; i++)
                list.push_back(std::to_string(i));
    }
    else if (row == "Grid")
    {
        if (g_course && Drag(kSynthCourses[g_course - 1].course))
            list.push_back("Standing");
        else
            list = { "As in Options", "Rolling", "Standing" };
    }
    return list;
}
int Index(const std::string& row)
{
    if (row == "Course")
        return g_course;
    if (row == "Laps")
    {
        if (g_course && Drag(kSynthCourses[g_course - 1].course))
            return 0;
        int at = 0; // (the nearest when synth.ini has another number)
        for (int i = 0; i < int(std::size(kLapChoices)); i++)
            if (std::abs(kLapChoices[i] - g_laps) < std::abs(kLapChoices[at] - g_laps))
                at = i;
        return at;
    }
    if (row == "Level")
        return g_level - 1;
    if (row == "Field")
        return g_mixed ? 1 : 0;
    if (row == "Cars")
        return TwoCars() ? 0 : g_cars - 2;
    if (row == "Grid")
        return g_course && Drag(kSynthCourses[g_course - 1].course) ? 0 : g_grid;
    return 0;
}
void Pick(const std::string& row, int i)
{
    if (i < 0 || i >= int(Items(row).size()))
        return;
    if (row == "Course")
        g_course = i;
    else if (row == "Laps" && !(g_course && Drag(kSynthCourses[g_course - 1].course)))
        g_laps = kLapChoices[i];
    else if (row == "Level")
        g_level = i + 1;
    else if (row == "Field")
        g_mixed = i == 1;
    else if (row == "Cars" && !TwoCars())
        g_cars = i + 2;
    else if (row == "Grid" && !(g_course && Drag(kSynthCourses[g_course - 1].course)))
        g_grid = i;
}

// The choices are kept from one game to the next in synth.ini, beside the memory cards (written at each Start)
std::filesystem::path ChoicesFile() { return hal::CardRoot() / "synth.ini"; }
bool g_loaded = false; // the card's choices
void LoadChoices()
{
    if (g_loaded)
        return;
    g_loaded = true;
    const HANDLE f = CreateFileW(ChoicesFile().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    char b[1024];
    DWORD got = 0;
    const bool ok = ReadFile(f, b, sizeof b - 1, &got, nullptr);
    CloseHandle(f);
    if (!ok)
        return;
    b[got] = 0;
    for (const char* line = b; *line;)
    {
        const char* end = line + strcspn(line, "\r\n");
        const std::string l(line, end);
        const size_t eq = l.find('=');
        const std::string key = l.substr(0, eq), value = eq == std::string::npos ? "" : l.substr(eq + 1);
        if (key == "course")
            for (int i = 0; i < int(std::size(kSynthCourses)); i++)
                if (value == kSynthCourses[i].course && (g_courses.empty() || g_courses.count(value))) // (not one the disc has now, such as Valencia without the Spec II image: Random)
                    g_course = i + 1;
        if (key == "laps" && atoi(value.c_str()) >= 1 && atoi(value.c_str()) <= kMostLaps)
            g_laps = atoi(value.c_str());
        if (key == "level" && atoi(value.c_str()) >= 1 && atoi(value.c_str()) <= 10)
            g_level = atoi(value.c_str());
        if (key == "opponents")
            g_mixed = value == "any";
        if (key == "cars" && atoi(value.c_str()) >= 2 && atoi(value.c_str()) <= 6)
            g_cars = atoi(value.c_str());
        if (key == "start")
            g_grid = value == "rolling" ? 1 : value == "standing" ? 2 : 0;
        line = end + strspn(end, "\r\n");
    }
}
void SaveChoices()
{
    const std::string text = "; The Event Synthesizer's last choices\r\ncourse=" + std::string(g_course ? kSynthCourses[g_course - 1].course : "random") +
        "\r\nlaps=" + std::to_string(g_laps) + "\r\nlevel=" + std::to_string(g_level) + "\r\nopponents=" + (g_mixed ? "any" : "like") +
        "\r\ncars=" + std::to_string(g_cars) + "\r\nstart=" + (g_grid == 1 ? "rolling" : g_grid == 2 ? "standing" : "options") + "\r\n";
    const HANDLE f = CreateFileW(ChoicesFile().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    DWORD done = 0;
    WriteFile(f, text.data(), DWORD(text.size()), &done, nullptr);
    CloseHandle(f);
}

// Quote the actual course, even when its name is a surprise. Changing laps or difficulty
// updates the prize without drawing a different course.
int ChosenCourse()
{
    if (g_course)
        return g_course - 1;
    if (g_draw < 0)
    {
        std::vector<int> any;
        for (int i = 0; i < int(std::size(kSynthCourses)); i++)
            if (strcmp(kSynthCourses[i].course, "testcourse") && !Drag(kSynthCourses[i].course) && g_courses.count(kSynthCourses[i].course))
                any.push_back(i);
        if (any.empty())
            return -1;
        std::mt19937 random{ std::random_device{}() };
        g_draw = any[std::uniform_int_distribution<size_t>(0, any.size() - 1)(random)];
    }
    return g_draw;
}

double RaceKm(const SynthCourse& c, int laps)
{
    const uint32_t metres = Drag(c.course) ? 402 : hal::VspecLapMetres(c.course);
    return (metres ? metres : 4000) / 1000.0 * (Drag(c.course) ? 1 : laps);
}
Prizes RacePrizes(const SynthCourse& c) // (src/hal/vspec_pay.cpp)
{
    const double first = hal::PayWin(hal::PayRate(g_power, g_weight), RaceKm(c, g_laps), g_level, c.grid >= 6 ? g_cars : 2);
    constexpr double share[] = { 1.0, 0.5, 0.35, 0.25, 0.15, 0.1 };
    Prizes prizes{};
    for (int i = 0; i < (c.grid >= 6 ? g_cars : 2); i++)
        prizes[i] = uint16_t(std::lround(first * share[i] / 100.0));
    return prizes;
}

std::string Start()
{
    const int course = ChosenCourse();
    if (course < 0)
        return "No courses";
    const SynthCourse& c = kSynthCourses[course];
    if (!g_courses.count(c.course))
        return "Course not on disc";
    const int others = c.grid >= 6 ? g_cars - 1 : 1;

    // the opponents: power to weight nearest the player's car's, scaled by the level
    const SynthCar* mine = Car(g_car);
    const bool race = mine && mine->race;
    const double ratio = g_power > 0 && g_weight > 0 ? double(g_weight) / (g_power / 0.98632) : 10.0; // (the script's power is in HP, the table's in PS)
    const double target = ratio * (1.30 - 0.055 * (g_level - 1));
    std::vector<std::pair<double, uint32_t>> closest;
    for (const SynthCar& o : kSynthCars)
    {
        const char* name = Opponent(o, c.tire);
        const auto e = *name ? g_enemies.find(name) : g_enemies.end();
        if (e == g_enemies.end() || (!g_mixed && o.race != race) || !o.ps)
            continue;
        closest.push_back({ std::fabs(std::log(double(o.kg) / o.ps / target)), e->second });
    }
    if (closest.size() < size_t(others))
        return "Not enough cars";
    std::sort(closest.begin(), closest.end());
    closest.resize(std::min(closest.size(), size_t(others * 2 + 2))); // a few more than the race takes, in a new order each time
    std::mt19937 random{ std::random_device{}() };
    std::shuffle(closest.begin(), closest.end(), random);
    g_pool.clear();
    for (const auto& n : closest)
        g_pool.push_back(n.second);

    SaveChoices();
    g_racedPrizes = RacePrizes(c); // keep the payout fixed even if the result levels the driver up
    g_raced = course, g_racedLaps = Drag(c.course) ? 1 : g_laps, g_racedLevel = g_level, g_racedGrid = g_grid, g_racedCars = others + 1; // (a drag race is one run down the strip)
    Log("vspec: synthesizer: %s x%d, level %d, %s, %d opponents to pick from for %s (%d HP, %d kg)", c.course, g_racedLaps, g_level,
        g_mixed ? "any class" : race ? "race cars" : "road cars", int(g_pool.size()), g_car.c_str(), g_power, g_weight);
    return {};
}
}

void hal::SynthStart()
{
    if (!VspecOn())
        return;
    std::map<std::string, uint32_t> races;
    if (!VspecNames("ENEMY_CARS", g_enemies) || !VspecNames("COURSE", g_courses) || !VspecNames("RACE", races) || !races.count(kBase))
        return Log("vspec: synthesizer: the disc's tables did not read, no Event Synthesizer");
    const std::string race = std::string(kSeries) + "_0001";
    g_key = VspecNewKey(race);
    // anyone may enter: no licence, drivetrain, aspiration, kind of car, years, power, weight, length, country or tyres asked
    ModEventsOwn(kSeries, "Event Synthesizer", "Custom race",
        kBase, "", // (in no hall: the map has a place of its own for it, vspec_script.cpp)
        "RACE +" + race + " from " + kBase + " @0x45:u8=0 @0x46:u8=0 @0x48:u8=0 @0x49:u8=0 @0x4A:u8=0 @0x38:s16=0 @0x3A:s16=0 @0x92:u8=0 @0x94:u8=0 @0x95:u8=0 @0x96:u8=0\n");
}

double hal::SynthKm(uint32_t course, int laps)
{
    std::lock_guard guard(g_lock);
    for (const SynthCourse& c : kSynthCourses)
        if (const auto at = g_courses.find(c.course); at != g_courses.end() && at->second == course)
            return RaceKm(c, laps);
    return 4.0 * laps;
}

bool hal::SynthRaced(double& km, int& level, int& cars, std::string& car)
{
    std::lock_guard guard(g_lock);
    if (g_raced < 0)
        return false;
    km = RaceKm(kSynthCourses[g_raced], g_racedLaps), level = g_racedLevel, cars = g_racedCars, car = g_car;
    return true;
}

bool hal::SynthRow(uint32_t key, void* row)
{
    g_live = g_key && key == g_key;
    if (!g_live)
        return false;
    std::lock_guard guard(g_lock);
    if (g_raced < 0)
        return false;
    const SynthCourse& c = kSynthCourses[g_raced];
    uint8_t* r = static_cast<uint8_t*>(row);
    const uint32_t course = g_courses.at(c.course);
    memcpy(r, &course, 4);
    const uint16_t none = 0;
    memcpy(r + 0x18, &none, 2); // no time limit
    r[0x43] = uint8_t(g_racedLaps);
    r[0x3E] = uint8_t(g_racedCars);
    r[0x4A] = c.tire;
    for (int i = 0; i < 8; i++) // the drivers' speed and braking, percent
        r[0x57 + i] = uint8_t(80 + 2 * g_racedLevel);
    memcpy(r + 0x20, g_racedPrizes.data(), g_racedPrizes.size() * sizeof(uint16_t));
    memcpy(r + 0x2C, &none, 2); // no bonus
    return true;
}

int hal::SynthStartType()
{
    return g_live && g_raced >= 0 ? g_racedGrid : -1;
}

int hal::SynthPool(uint32_t key, void* to)
{
    if (!g_key || key != g_key)
        return 0;
    std::lock_guard guard(g_lock);
    if (g_pool.empty())
        return 0;
    if (uint32_t* w = static_cast<uint32_t*>(to))
    {
        *w++ = uint32_t(g_pool.size()), *w++ = 0;
        for (const uint32_t row : g_pool)
            *w++ = row, *w++ = 38, *w++ = ~0u, *w++ = ~0u;
    }
    return int(8 + 16 * g_pool.size());
}

static const char* impl_gt4_vspec_synth(const char* what);
extern "C" const char* GT4_GAME_ABI gt4_vspec_synth(const char* what)
{
    if (what && !strncmp(what, "run:", 4)) // a challenge run (src/hal/challenge.cpp), which has a lock of its own
        return hal::GameString(hal::RunCommand(what + 4));
    return hal::GameString(impl_gt4_vspec_synth(what));
}
static const char* impl_gt4_vspec_synth(const char* what)
{
    static std::string text;
    std::lock_guard guard(g_lock);
    std::string w = what ? what : "";
    if (!w.compare(0, 3, "cb:")) // the Championship Builder's page (src/hal/vspec_champ.cpp)
        return hal::ChampCommand(w.c_str() + 3);
    if (!w.compare(0, 3, "au:")) // the Auction (src/hal/auction.cpp)
        return hal::AuctionCommand(w.c_str() + 3);
    if (!w.compare(0, 3, "xp:")) // driver levels (src/hal/vspec_xp.cpp)
        return hal::XpCommand(w.c_str() + 3);
    if (!w.compare(0, 5, "solo:")) // a time trial's or practice run's start (src/hal/solo_start.cpp)
        return (text = hal::SoloCommand(w.substr(5))).c_str();
    if (!w.compare(0, 6, "parts:")) // a tuned used car's Parts clipboard (src/hal/used_lots.cpp)
        return hal::UsedLotsSheet(w.substr(6));
    if (!w.compare(0, 8, "carpict:")) // a car's studio picture for the trade-in window: its file, "" where the disc has none of it
    {
        const std::string path = "piece/car_pict/" + w.substr(8) + ".img";
        const std::vector<uint8_t> picture = hal::DiscVolumeFile(path.c_str());
        // (some 80 cars have a stand-in there, another car altogether: the one called disable)
        text = picture.empty() || picture == hal::DiscVolumeFile("piece/car_pict/disable.img") ? "" : path;
        return text.c_str();
    }
    if (w == "specii") // the user's Spec II image is in use (docs/SPECII-ASSETS.md)
        return hal::SpecIIOn() ? "1" : "0";
    if (!w.compare(0, 7, "s2rule|")) // a Spec II event's engine rule: what it asks, "" none (s2rule|race code)
        return (text = hal::SpecIICylinderRule(w.substr(7))).c_str();
    if (!w.compare(0, 7, "s2fits|")) // whether a car keeps it: "1" or "" (s2fits|race code|car)
    {
        const size_t bar = w.find('|', 7);
        return hal::SpecIICylinderFits(w.substr(7, bar - 7), bar == std::string::npos ? "" : w.substr(bar + 1)) ? "1" : "";
    }
    LoadChoices();
    if (!w.compare(0, 4, "car|"))
    {
        const size_t a = w.find('|', 4), b = a == std::string::npos ? a : w.find('|', a + 1);
        g_car = w.substr(4, a - 4);
        g_power = a == std::string::npos ? 0 : atoi(w.c_str() + a + 1);
        g_weight = b == std::string::npos ? 0 : atoi(w.c_str() + b + 1);
        text.clear();
    }
    else if (w == "start")
        text = Start();
    else if (w == "entered")
        g_draw = -1, g_editing = false, text.clear();
    else if (w == "prize")
    {
        const int course = ChosenCourse();
        text = "1st place: -";
        if (course >= 0)
        {
            std::string n = std::to_string(gt4_rygar_prize((std::string(kSeries) + "_0001").c_str(), RacePrizes(kSynthCourses[course])[0] * 100, 0));
            for (int i = int(n.size()) - 3; i > 0; i -= 3)
                n.insert(size_t(i), ",");
            text = "1st place: Cr. " + n;
        }
    }
    else if (w == "coursecode") // the course for the page's card and GT4's course screen: "" when Random
        text = g_course ? kSynthCourses[g_course - 1].course : "";
    else if (w == "coursecat") // the course screen's group with it
        text = hal::ChampCommand(("catof|" + std::string(g_course ? kSynthCourses[g_course - 1].course : "")).c_str());
    else if (!w.compare(0, 10, "setcourse|")) // the course picked on GT4's course screen: "" or why not
    {
        text = "Not available here.";
        for (int i = 0; i < int(std::size(kSynthCourses)); i++)
            if (w.substr(10) == kSynthCourses[i].course)
                g_course = i + 1, text.clear(), SaveChoices();
        Log("vspec: synthesizer: %s from the course screen%s", w.c_str() + 10, text.empty() ? "" : " (not one it races)");
    }
    else if (!w.compare(0, 4, "nav|")) // nav|name|l/r/u/d: the page's two columns, for the d-pad ("" the game's own move, "-" none)
    {
        const size_t bar = w.find('|', 4);
        const std::string at = w.substr(4, bar - 4);
        const char d = bar == std::string::npos ? 0 : w[bar + 1];
        static const char* const kRows[] = { "Laps", "Level", "Field", "Cars", "Grid" };
        int row = -1;
        for (int i = 0; i < 5; i++)
            if (at == kRows[i])
                row = i;
        text = "";
        if (at == "Start")
            text = d == 'd' ? "R:Laps" : d == 'l' ? "L:Course" : "-";
        else if (at == "Course")
            text = d == 'r' ? "L:Random" : d == 'd' ? "L:Garage" : d == 'u' ? "P:Start" : "-";
        else if (at == "Random")
            text = d == 'l' ? "L:Course" : d == 'r' ? "R:Grid" : d == 'd' ? "L:Garage" : "P:Start";
        else if (at == "Garage")
            text = d == 'u' ? "L:Course" : d == 'r' ? "R:Grid" : "-";
        else if (row >= 0)
            text = d == 'l' ? "L:Course" : d == 'r' ? "-" : d == 'u' ? (row ? std::string("R:") + kRows[row - 1] : std::string("P:Start"))
                : row < 4 ? std::string("R:") + kRows[row + 1] : std::string("L:Garage");
    }
    else if (!w.compare(0, 8, "editing|")) // the course screen opened from the page (the cursor goes back to its button)
        g_editing = w[8] == '1', text.clear();
    else if (w == "editing")
        text = g_editing ? "1" : "0";
    else if (w == "coursekind") // the line under the course's name
    {
        const SynthCourse* c = g_course ? &kSynthCourses[g_course - 1] : nullptr;
        text = !c ? "Random" : Drag(c->course) ? "Drag strip" : c->grid < 6 ? "Rally stage" : "Circuit";
    }
    else if (w == "coursekind2")
    {
        const SynthCourse* c = g_course ? &kSynthCourses[g_course - 1] : nullptr;
        text = !c ? "" : Drag(c->course) ? "1 rival  -  Standing start" : c->grid < 6 ? "1 rival" : "Up to 6 cars";
    }
    else if (w == "rivals1" || w == "rivals2" || w == "rivals3") // the Your Rivals box
    {
        const int pct = int(std::lround(-30 + (g_level - 1) * 50.0 / 9));
        if (w.back() == '1')
            text = g_mixed ? "Any class" : "Matched to your car";
        else if (w.back() == '2')
            text = std::abs(pct) < 3 ? "Even pace" : std::to_string(std::abs(pct)) + " per cent " + (pct < 0 ? "slower" : "faster"); // (a % is a format to the game's text)
        else
            text = "New rivals every race";
    }
    else if (w == "random") // draw again, even if Random was already selected
        g_course = 0, g_draw = -1, text.clear(), SaveChoices();
    else if (w == "summary") // the line under the heading
    {
        const bool drag = g_course && Drag(kSynthCourses[g_course - 1].course);
        const int cars = TwoCars() ? 2 : g_cars;
        text = drag ? std::string("Drag race  -  1 rival") : std::string("Single race  -  ") + std::to_string(g_laps) + (g_laps == 1 ? " lap  -  " : " laps  -  ") +
            std::to_string(cars) + " cars";
        text += "  -  Difficulty " + std::to_string(g_level);
    }
    else if (!w.compare(0, 5, "item|") || !w.compare(0, 5, "pick|"))
    {
        const size_t bar = w.find('|', 5);
        const std::string row = w.substr(5, bar - 5);
        const int i = bar == std::string::npos ? -1 : atoi(w.c_str() + bar + 1);
        if (w[0] == 'p')
            Pick(row, i), SaveChoices(), text.clear();
        else
        {
            const std::vector<std::string> list = Items(row);
            text = i >= 0 && i < int(list.size()) ? list[i] : std::string();
        }
    }
    else if (!w.compare(0, 6, "index|"))
        text = std::to_string(Index(w.substr(6)));
    else
    {
        const char last = w.empty() ? 0 : w.back();
        if (last == '+' || last == '-')
            w.pop_back(), Change(w, last == '+' ? 1 : -1);
        text = Text(w);
    }
    return text.c_str();
}

extern "C" int GT4_GAME_ABI gt4_rygar_qualify_on(const char* course)
{
    const auto c = std::find_if(std::begin(kSynthCourses), std::end(kSynthCourses), [&](const SynthCourse& s) { return course && !strcmp(s.course, course); });
    return c == std::end(kSynthCourses) || (c->tire < 3 && !Drag(c->course));
}

void hal::SynthCard()
{
    std::lock_guard guard(g_lock);
    g_loaded = false;
}
