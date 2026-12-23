// What the Event Synthesizer's and the Championship Builder's races pay (docs/REWARDS.md). The measure is the game's own
// events, as they are in this game (a mod's or the Spec II image's changes in): the credits a kilometre that the beginner,
// professional and extreme halls' events pay for winning all of one, the middle one of each hall. A race of ours pays
// what the hall that suits the car pays, by its weight to power, more or less by the difficulty. So a slow car's races pay
// a beginner's money and the best race cars' an expert's, and neither is a quicker way to it than the game's own events.
#include "hal/low_memory.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "hal/vspec.h"
#include "host/log.h"

namespace
{
// a hall: its events' names; the disc's rate, when the table did not read, and how far from it a mod's may take ours; the
// kilos a PS of the cars it is for
struct Hall
{
    const char* prefix;
    double rate, kilos;
};
constexpr Hall kHalls[] = { { "am_", 220, 9.0 }, { "pr_", 650, 4.5 }, { "ex_", 910, 2.2 } };
constexpr double kMost = 2.0; // (times the disc's: Spec II's own prizes are several times GT4's early on)

const double* Rates()
{
    static double rates[3];
    static std::once_flag once;
    std::call_once(once, [] {
        std::map<std::string, uint32_t> races, courses;
        std::map<uint32_t, std::vector<uint8_t>> rows;
        const bool read = hal::VspecTable("RACE", races, rows) && hal::VspecNames("COURSE", courses);
        std::map<uint32_t, uint32_t> metres;
        for (const auto& [name, key] : courses)
            if (const uint32_t m = hal::VspecLapMetres(name.c_str()))
                metres[key] = m;
        for (int h = 0; h < 3; h++)
        {
            struct Event { double km = 0, credits = 0, bonus = 0; };
            std::map<std::string, Event> events;
            for (const auto& [name, key] : races)
            {
                const size_t n = name.size();
                const auto row = rows.find(key);
                if (!read || row == rows.end() || row->second.size() < 0x44 || name.compare(0, 3, kHalls[h].prefix) || n < 9 || name[n - 5] != '_' ||
                    name.find("_zz") != std::string::npos || !name.compare(n - 2, 2, "00"))
                    continue;
                uint32_t course;
                uint16_t first;
                int16_t bonus;
                memcpy(&course, &row->second[0], 4), memcpy(&first, &row->second[0x20], 2), memcpy(&bonus, &row->second[0x2C], 2);
                const auto m = metres.find(course);
                if (m == metres.end() || !row->second[0x43] || !first)
                    continue;
                Event& e = events[name.substr(0, n - 2)];
                e.km += m->second / 1000.0 * row->second[0x43], e.credits += first * 100.0, e.bonus = std::max(e.bonus, bonus * 100.0);
            }
            std::vector<double> list;
            for (const auto& [name, e] : events)
                list.push_back((e.credits + e.bonus) / e.km);
            std::sort(list.begin(), list.end());
            const double found = list.empty() ? kHalls[h].rate : list[list.size() / 2];
            rates[h] = std::clamp(found, kHalls[h].rate / kMost, kHalls[h].rate * kMost);
            Log("vspec: rewards: %s events pay Cr. %.0f a km (%zu of them); ours go by %.0f", kHalls[h].prefix, found, list.size(), rates[h]);
        }
        rates[1] = std::max(rates[1], rates[0]), rates[2] = std::max(rates[2], rates[1]);
    });
    return rates;
}
}

double hal::PayRate(int hp, int kg)
{
    const double* rate = Rates();
    const double kilos = hp > 0 && kg > 0 ? kg / (hp / 0.98632) : kHalls[0].kilos;
    if (kilos >= kHalls[0].kilos)
        return rate[0];
    if (kilos <= kHalls[2].kilos)
        return rate[2];
    const int h = kilos > kHalls[1].kilos ? 0 : 1; // between two halls, by ratio
    const double t = std::log(kHalls[h].kilos / kilos) / std::log(kHalls[h].kilos / kHalls[h + 1].kilos);
    return rate[h] * std::pow(rate[h + 1] / rate[h], t);
}

double hal::PayWin(double rate, double km, int level, int cars)
{
    // difficulty 5 pays what GT4 does; 1 two thirds of it, 10 nearly half as much again. Few rivals: less
    return std::clamp(rate * km * (0.6 + 0.08 * level) * (cars >= 4 ? 1.0 : 0.8), 300.0, 3000000.0) * XpPrizeFactor();
}

int hal::PayCarWorth(double credits) { return int(std::clamp(credits * 2.0, 12000.0, 5000000.0)); }
