// More rivals for a grid bigger than what the race has to pick from: a GT Mode event lists some 25 cars, the disc has 96 race
// cars, and a race started without the menus names five. A field of 128 went round those again and again. The rest come from
// the disc's stock opponents (vspec_synth_cars.h), each car once, the nearest in power to weight first.
#include "hal/car_facts.h"
#include "hal/game_abi.h"
#include "hal/vspec.h"
#include "hal/vspec_synth_cars.h"
#include "host/log.h"
#if GT4_MACOS
#include <windows.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace
{
constexpr int kLabel = 64;
const SynthCar* Known(const char* car)
{
    static const std::map<std::string, const SynthCar*> all = [] {
        std::map<std::string, const SynthCar*> m;
        for (const SynthCar& c : kSynthCars)
            m.emplace(c.car, &c);
        return m;
    }();
    const auto f = all.find(car);
    return f == all.end() ? nullptr : f->second;
}
double Pace(const SynthCar& c) { return std::log(double(c.ps) / c.kg); }

// What the cars of an event's list have in common: another car of the event has it too
struct Kind
{
    std::set<int> makers, countries, drives, asps;
    int from = 9999, to = 0, road = 0, race = 0, cars = 0;
    double slow = 1e9, fast = -1e9;
    int weak = 99999, strong = 0, light = 99999, heavy = 0;

    void Add(const SynthCar& c, const hal::CarFacts& f)
    {
        makers.insert(f.maker), countries.insert(f.country), drives.insert(f.drive), asps.insert(f.asp);
        from = std::min(from, f.year), to = std::max(to, f.year);
        (c.race ? race : road)++, cars++;
        slow = std::min(slow, Pace(c)), fast = std::max(fast, Pace(c));
        weak = std::min(weak, int(c.ps)), strong = std::max(strong, int(c.ps)), light = std::min(light, int(c.kg)), heavy = std::max(heavy, int(c.kg));
    }
    bool Keeps(const SynthCar& c, const hal::CarFacts& f, bool anyMaker) const
    {
        const auto one = [](const std::set<int>& s, int v) { return s.size() > 1 || s.count(v); };
        return (anyMaker || makers.count(f.maker)) && one(countries, f.country) && one(drives, f.drive) && one(asps, f.asp) && f.year >= from && f.year <= to &&
            (c.race ? race : road) && Pace(c) > slow - 0.1 && Pace(c) < fast + 0.1 &&
            c.ps >= weak * 0.9 && c.ps <= strong * 1.1 && c.kg >= light * 0.9 && c.kg <= heavy * 1.1;
    }
    // for an event of all sorts of cars (the Sunday Cup): as strong and as heavy as its own to a fifth or a quarter (more), and no
    // newer than an event of old ones has
    bool Suits(const SynthCar& c, const hal::CarFacts& f, double more) const
    {
        const auto one = [](const std::set<int>& s, int v) { return s.size() > 1 || s.count(v); };
        return one(countries, f.country) && one(drives, f.drive) && one(asps, f.asp) && (to >= 1985 ? f.year >= from - 10 : f.year <= to) && (c.race ? race : road) &&
            Pace(c) > slow - more * 0.75 && Pace(c) < fast + more * 0.75 &&
            c.ps >= weak * (1 - more) && c.ps <= strong * (1 + more * 0.75) && c.kg >= light * (1 - more) && c.kg <= heavy * (1 + more * 0.75);
    }
};
}

// mine: the player's car, if not among the labels (none of the others is another of it), or 0.
// labels: the n cars there are (64 characters each; the first the player's when `loose`). Up to `want` others into `out`, and
// their opponents' codes (ENEMY_CARS) into `codes` if asked. loose: any car, the same kind (road or race) first; else only what
// the list's cars have in common (Kind), and none for one maker's event or a few models' (what else they have
// in common, a model or a kind of engine, isn't in the list). Returns how many.
extern "C" int GT4_GAME_ABI gt4_rivals(const char* labels, int n, const char* mine, int loose, unsigned seed, int want, char* out, long long* codes)
{
    static std::map<std::string, uint32_t> enemies;
    if (codes && enemies.empty() && !hal::VspecNames("ENEMY_CARS", enemies))
        return 0;
    std::set<std::string> taken;
    std::vector<const SynthCar*> given;
    for (int i = 0; i < n; i++)
    {
        const char* car = labels + i * kLabel;
        if (taken.insert(car).second)
            if (const SynthCar* c = Known(car))
                given.push_back(c);
    }
    if (given.empty() || want <= 0)
        return 0;
    if (mine && *mine)
        taken.insert(mine);
    const auto& facts = hal::AllCarFacts();
    Kind kind;
    for (const SynthCar* c : given)
        if (const auto f = facts.find(c->car); f != facts.end())
            kind.Add(*c, f->second);
    if (!loose && (kind.cars < 8 || kind.makers.size() == 1))
        return 0; // (a race for one maker, or a few models)
    std::mt19937 dice(seed);
    std::vector<const SynthCar*> picked;
    const auto pass = [&](auto&& fits) {
        // how far off the nearest of the cars given, in power to weight, with a little chance so that races differ
        std::vector<std::pair<double, const SynthCar*>> near;
        for (const SynthCar& c : kSynthCars)
        {
            const auto f = facts.find(c.car);
            if (!*c.tarmac || !c.kg || f == facts.end() || taken.count(c.car) || (codes && !enemies.count(c.tarmac)) || !fits(c, f->second))
                continue;
            double off = 1e9;
            if (loose)
                off = std::fabs(Pace(c) - Pace(*given[0]));
            else
                for (const SynthCar* g : given)
                    off = std::min(off, std::fabs(Pace(c) - Pace(*g)));
            near.push_back({ off + dice() / 4294967296.0 * 0.1, &c });
        }
        std::sort(near.begin(), near.end());
        for (const auto& [off, c] : near)
            if (int(picked.size()) < want && taken.insert(c->car).second)
                picked.push_back(c);
    };
    if (loose)
    {
        pass([&](const SynthCar& c, const hal::CarFacts&) { return c.race == given[0]->race; });
        pass([](const SynthCar&, const hal::CarFacts&) { return true; });
    }
    else
    {
        pass([&](const SynthCar& c, const hal::CarFacts& f) { return kind.Keeps(c, f, false); });
        if (kind.makers.size() >= 8)
            pass([&](const SynthCar& c, const hal::CarFacts& f) { return kind.Keeps(c, f, true); });
        if (kind.makers.size() >= 12)
            for (const double more : { 0.12, 0.2, 0.25 }) // (the nearest first; past that a car races twice)
                pass([&](const SynthCar& c, const hal::CarFacts& f) { return kind.Suits(c, f, more); });
    }
    std::shuffle(picked.begin(), picked.end(), dice);
    for (size_t i = 0; i < picked.size(); i++)
    {
        strncpy_s(out + i * kLabel, kLabel, picked[i]->car, _TRUNCATE);
        if (codes)
            codes[i] = 0x26ll << 32 | enemies.at(picked[i]->tarmac);
    }
    Log("grid: %zu more rivals, no car twice, wanted %d (%zu cars given, %zu makers)", picked.size(), want, given.size(), kind.makers.size());
    return int(picked.size());
}
