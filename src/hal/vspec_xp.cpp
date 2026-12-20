// Driver levels (Vspec): XP from the Event Synthesizer's and the Championship Builder's races, kept in xp.ini beside the
// memory cards, outside the save. Each finished race gives XP by its place, its difficulty, its length and its field. A level
// up gives: a little more prize money in those races (1 per cent a level); every second level, 5 per cent off the cars of
// the maker you race most (up to 25); every fifth, 15 per cent off that maker's dearest car not discounted yet. Discounts are
// paid at every showroom (gt4_vspec_sale_price, src/game/runtime/vspec_car.c), with a sale on top.
//
// The place comes from the game itself: the race's end writes it to the race's record (func_00430A58), and a record of ours
// says which race it was (gt4_vspec_xp_place, src/hal/mod_events.cpp).
#include "hal/low_memory.h"
#include "hal/game_abi.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include <windows.h>

#include "hal/cheats.h"
#include "hal/vspec.h"
#include "hal/vspec_synth_cars.h"
#include "host/log.h"

extern "C" {
int GT4_GAME_ABI gt4_vspec_car_price(const char* label);        // src/game/runtime/vspec_car.c
const char* GT4_GAME_ABI gt4_vspec_car_maker(const char* label); // its maker's key ("nissan"), "" when not known
const char* GT4_GAME_ABI gt4_vspec_label_name(const char* label); // its name as the game prints it
int GT4_GAME_ABI gt4_vspec_car_for_sale(const char* label);      // a showroom sells it
}

namespace
{
constexpr int kTop = 30; // the highest level
std::mutex g_lock;
bool g_read = false;
long g_xp = 0;
std::map<std::string, int> g_makerOff, g_carOff, g_raced; // percent off by maker key and by car; races by maker
std::string g_last;                                      // what the last race gave, for the pages

std::filesystem::path File() { return hal::CardRoot() / "xp.ini"; }

long NeedFor(int level) { return 400L * (level - 1) + 100L * (level - 1) * (level - 2); } // XP to be at a level
int LevelOf(long xp)
{
    int n = 1;
    while (n < kTop && xp >= NeedFor(n + 1))
        n++;
    return n;
}
std::string Money(long v)
{
    char b[32];
    if (v >= 1000)
        snprintf(b, sizeof b, "%ld,%03ld", v / 1000, v % 1000);
    else
        snprintf(b, sizeof b, "%ld", v);
    return b;
}
std::string Title(const std::string& maker)
{
    std::string t = maker; // ("nissan": Nissan, "aston_martin": Aston Martin)
    for (size_t i = 0; i < t.size(); i++)
        t[i] = t[i] == '_' ? ' ' : i == 0 || t[i - 1] == '_' ? char(toupper(uint8_t(t[i]))) : t[i];
    return t;
}

void Read()
{
    if (g_read)
        return;
    g_read = true;
    const HANDLE f = CreateFileW(File().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    std::string text;
    char b[4096];
    DWORD got = 0;
    while (ReadFile(f, b, sizeof b, &got, nullptr) && got)
        text.append(b, got);
    CloseHandle(f);
    for (size_t at = 0; at < text.size();)
    {
        const size_t end = std::min(text.find_first_of("\r\n", at), text.size());
        const std::string l = text.substr(at, end - at);
        if (const size_t eq = l.find('='); eq != std::string::npos && l[0] != ';')
        {
            const std::string k = l.substr(0, eq), v = l.substr(eq + 1);
            if (k == "xp")
                g_xp = std::max(0L, atol(v.c_str()));
            else if (!k.compare(0, 6, "maker."))
                g_makerOff[k.substr(6)] = std::clamp(atoi(v.c_str()), 0, 25);
            else if (!k.compare(0, 4, "car."))
                g_carOff[k.substr(4)] = std::clamp(atoi(v.c_str()), 0, 15);
            else if (!k.compare(0, 6, "raced."))
                g_raced[k.substr(6)] = std::max(0, atoi(v.c_str()));
        }
        at = text.find_first_not_of("\r\n", end);
        if (at == std::string::npos)
            break;
    }
}
void Write()
{
    std::string text = "; Vspec driver level: XP from the Event Synthesizer's and the Championship Builder's races, and what the levels gave\r\nxp=" +
        std::to_string(g_xp) + "\r\n";
    for (const auto& [k, v] : g_makerOff)
        text += "maker." + k + "=" + std::to_string(v) + "\r\n";
    for (const auto& [k, v] : g_carOff)
        text += "car." + k + "=" + std::to_string(v) + "\r\n";
    for (const auto& [k, v] : g_raced)
        text += "raced." + k + "=" + std::to_string(v) + "\r\n";
    const HANDLE f = CreateFileW(File().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return Log("vspec: xp: xp.ini was not written (error %lu)", GetLastError());
    DWORD done = 0;
    WriteFile(f, text.data(), DWORD(text.size()), &done, nullptr);
    CloseHandle(f);
}

// the makers by how often you raced them, most first (ties: the car you are in)
std::vector<std::string> Loyal(const std::string& now)
{
    std::vector<std::pair<int, std::string>> by;
    for (const auto& [k, v] : g_raced)
        by.push_back({ v * 2 + (k == now), k });
    std::sort(by.rbegin(), by.rend());
    std::vector<std::string> list;
    for (const auto& [n, k] : by)
        list.push_back(k);
    return list;
}

// a level reached: its reward, in words
std::string Reward(int level, const std::string& now)
{
    std::string said = "Level " + std::to_string(level) + "!  Reward +" + std::to_string(level - 1) + " per cent";
    const std::vector<std::string> loyal = Loyal(now);
    if (level % 2 == 0)
        for (const std::string& m : loyal)
            if (g_makerOff[m] < 25)
            {
                g_makerOff[m] += 5;
                said += ", " + std::to_string(g_makerOff[m]) + " per cent off " + Title(m) + " cars";
                break;
            }
    if (level % 5 == 0)
        for (const std::string& m : loyal)
        {
            std::string best;
            int price = 0;
            for (const SynthCar& c : kSynthCars) // (road cars: the showrooms sell them, not the race cars)
                if (const std::string car = c.car; !c.race && !g_carOff.count(car) && m == gt4_vspec_car_maker(hal::GameString(c.car)) && gt4_vspec_car_for_sale(hal::GameString(c.car)))
                    if (const int p = gt4_vspec_car_price(hal::GameString(car.c_str())); p > price)
                        price = p, best = car;
            if (!best.empty())
            {
                g_carOff[best] = 15;
                const std::string name = gt4_vspec_label_name(hal::GameString(best.c_str()));
                said += ", 15 per cent off the " + (name.empty() ? best : name);
                Log("vspec: xp: level %d: 15%% off %s (Cr. %d)", level, best.c_str(), price);
                break;
            }
        }
    return said;
}
}

// a race of ours finished: place from 1; the race's laps, difficulty and cars; a championship's round; the car raced
void hal::XpRace(int place, int laps, int level, int cars, bool round, const std::string& car)
{
    std::lock_guard guard(g_lock);
    Read();
    static const int kBase[] = { 150, 100, 75, 55, 40, 30 };
    const int base = place >= 1 && place <= 6 ? kBase[place - 1] : 20;
    const double got = base * (0.6 + 0.08 * level) * std::min(1.0 + 0.1 * (laps - 1), 3.0) * (cars >= 4 ? 1.0 : 0.8) * (round ? 1.25 : 1.0);
    const long xp = std::max(1L, std::lround(got));
    const int was = LevelOf(g_xp);
    g_xp += xp;
    const std::string maker = gt4_vspec_car_maker(hal::GameString(car.c_str()));
    if (!maker.empty())
        g_raced[maker]++;
    const char* const th[] = { "st", "nd", "rd" };
    g_last = "+" + Money(xp) + " XP for " + std::to_string(place) + (place >= 1 && place <= 3 ? th[place - 1] : "th") + " place";
    for (int n = was + 1; n <= LevelOf(g_xp); n++)
        g_last = Reward(n, maker);
    Log("vspec: xp: place %d, %d laps, difficulty %d, %d cars%s: +%ld XP, %ld in all, level %d (%s)", place, laps, level, cars, round ? ", a round" : "", xp, g_xp,
        LevelOf(g_xp), g_last.c_str());
    Write();
}

double hal::XpPrizeFactor()
{
    std::lock_guard guard(g_lock);
    Read();
    return 1.0 + (LevelOf(g_xp) - 1) / 100.0;
}

// the pages' questions: "xp:line" (level and XP), "xp:last" (the last race's), "xp:rewards" (what the levels gave)
const char* hal::XpCommand(const char* what)
{
    static std::string text;
    std::lock_guard guard(g_lock);
    Read();
    const std::string w = what ? what : "";
    const int level = LevelOf(g_xp);
    if (w == "line")
        text = "Driver level " + std::to_string(level) + (level < kTop ? ":  " + Money(g_xp) + " of " + Money(NeedFor(level + 1)) + " XP" : ":  the top, " + Money(g_xp) + " XP");
    else if (w == "short")
        text = "Level " + std::to_string(level) + (level < kTop ? "   " + Money(g_xp - NeedFor(level)) + " / " + Money(NeedFor(level + 1) - NeedFor(level)) + " XP" : "");
    else if (w == "last")
        text = g_last;
    else if (w == "level")
        text = std::to_string(level);
    else if (w == "pct") // how far into this level, in thousandths, for the bar
        text = std::to_string(level < kTop ? int((g_xp - NeedFor(level)) * 1000LL / (NeedFor(level + 1) - NeedFor(level))) : 1000);
    else if (w == "need")
        text = level < kTop ? Money(g_xp - NeedFor(level)) + " / " + Money(NeedFor(level + 1) - NeedFor(level)) + " XP" : "Top level";
    else if (w == "rewards")
    {
        text = level > 1 ? "Reward +" + std::to_string(level - 1) + " per cent" : "Win races to level up";
        for (const auto& [m, v] : g_makerOff)
            if (v)
                text += ",  " + Title(m) + " " + std::to_string(v) + " per cent off";
        int cars = 0;
        for (const auto& [c, v] : g_carOff)
            cars += v > 0;
        if (cars)
            text += ",  " + std::to_string(cars) + (cars == 1 ? " car" : " cars") + " 15 per cent off";
    }
    else
        text.clear();
    return text.c_str();
}

// a car's discount at the showrooms, percent
extern "C" int GT4_GAME_ABI gt4_vspec_xp_discount(const char* label, const char* maker)
{
    std::lock_guard guard(g_lock);
    Read();
    int off = 0;
    if (maker)
        if (const auto m = g_makerOff.find(maker); m != g_makerOff.end())
            off += m->second;
    if (label)
        if (const auto c = g_carOff.find(label); c != g_carOff.end())
            off += c->second;
    return std::min(off, 40);
}
