#pragma once
// A car's engine as it is built (engine.h), from what is known of the engine and the car (tables.h) and the parts fitted to it.
// GT4 has the ends of every car's exhaust pipes and where its engine sits, so its pipes are as long as they have to be; their silencers are as large
// as such an engine's are. Tuning parts are what they are: a wider pipe and a straight silencer, a bigger turbine, longer cams.
#include <cstdlib>
#include <cstring>
#include <string_view>

#include "hal/enginesim/engine.h"

namespace hal::sim
{
struct Parts { int exhaust = 0, turbo = 0, na = 0, blower = 0, extras = 0; }; // stages, 0 as sold
struct Told { double idle = 0, top = 0; bool race = false, tuner = false; unsigned seed = 1; }; // what the game says of it
// No two cars are quite alike, and each is the same one every time, here and in the tools
inline unsigned SeedOf(std::string_view label)
{
    unsigned seed = 1;
    for (const char c : label)
        seed = seed * 31 + unsigned(c);
    return seed;
}

inline double Between(double a, double b, double t) { return a + (b - a) * t; }

inline Blueprint Draw(const EngineFacts& f, const CarFacts* car, const Told& told, Parts parts, const Quirks* tried = nullptr)
{
    const Quirks q = tried ? *tried : car ? car->quirks : Quirks{};
    Blueprint b;
    b.name = f.key, b.seed = int((told.seed + unsigned(q.dice) * 7919u) % 1000003u) + 1;
    const std::string_view layout = f.layout, train = f.train, manifold = f.manifold, breathes = f.breathes;
    const int count = std::max(1, std::atoi(layout.data() + layout.find_first_of("0123456789")));
    b.rotary = layout[0] == 'R', b.diesel = f.diesel != 0;
    b.litres = std::max(0.05, f.litres), b.bore = f.bore / 1000, b.stroke = f.stroke / 1000, b.squeeze = std::clamp(f.squeeze, 4.0, 22.0), b.valves = int(f.valves);
    if (b.bore < 0.03 || b.rotary)
        b.bore = std::cbrt(4 * b.litres * 1e-3 / count / kPi);
    const bool blownAsSold = f.air == 1 || f.air == 2 || f.air == 4;
    const bool racer = told.race, open = racer || told.tuner;

    // when it fires, and into which bank
    double at = 0;
    const size_t banks = std::strlen(f.banks);
    int i = 0;
    for (const char* p = f.firing; *p; i++)
    {
        b.fires.push_back({ at, banks ? std::max(0, f.banks[size_t(i) % banks] - '0') : 0 });
        char* end;
        at += std::strtod(p, &end);
        p = *end == ',' ? end + 1 : end;
    }
    if (b.fires.empty() || at < 2)
        b.fires.assign(1, { 0, 0 }), at = 720;
    // (fours, fives and V10s are recorded with less of their crank's own notes than sixes, V8s and V12s are)
    b.unlike = !b.rotary && (b.fires.size() == 4 || b.fires.size() == 5 || b.fires.size() == 10) ? 0.4 : 1;
    b.cycle = at > 1 ? at : 720, b.twoStroke = b.cycle < 361;
    int most = 0;
    for (const Fires& e : b.fires)
        most = std::max(most, e.bank);
    // an engine in a row whose manifold is in two halves: every other burn goes into each
    // (also one whose rows are staggered, and crossed pipes from an uneven V8)
    const bool staggered = std::string_view(f.banks) == "000111", crossed = manifold == "180";
    const bool halves = crossed || staggered || (!b.rotary && most == 0 && b.fires.size() >= 6 && b.fires.size() % 2 == 0 && (manifold == "6-2" || f.air == 2));
    if (halves)
        for (size_t k = 0; k < b.fires.size(); k++)
            b.fires[k].bank = int(k & 1);
    const bool twoBanks = most > 0 || halves;
    b.inRow = halves && most == 0;
    b.apart = halves && !crossed ? 0.5 * double(b.fires.size()) * 1.12 * b.bore : 0.35; // (the far half's pipe has the near half to go by; the far bank's, the engine)

    // the cams
    const double shorter = b.rotary ? 2.0 / 3 : 1;
    b.exOpens = 180 - f.exOpens * shorter, b.exCloses = 360 + f.exCloses * shorter, b.inOpens = 360 - f.inOpens * shorter, b.inCloses = 540 + f.inCloses * shorter;
    if (b.twoStroke) // (ports in the wall, which the piston uncovers)
        b.exOpens = 98, b.exCloses = 262, b.inOpens = 120, b.inCloses = 240;
    else if (b.exCloses - b.exOpens < 150)
        b.exOpens = 132, b.exCloses = 367, b.inOpens = 353, b.inCloses = 586;
    b.switchRpm = f.switchRpm;
    const double cam = std::max(racer && !blownAsSold ? 2.0 : 0.0, double(parts.na)) / 3;
    if (!b.twoStroke)
        b.exOpens -= 12 * cam, b.exCloses += 14 * cam, b.inOpens -= 14 * cam, b.inCloses += 14 * cam;
    b.idle = told.idle > 200 ? told.idle : 800, b.top = told.top > 1000 ? told.top : 6500;
    const double year = car ? car->year : 1995, old = std::clamp((1985 - year) / 20, 0.0, 1.0);
    b.rough = 1 + 0.8 * old + (count <= 2 ? 0.4 : 0) + 0.5 * cam;

    // what it breathes through
    const double each = b.litres / count, port = 0.45 * b.bore;
    b.breathes = breathes == "ITB" || (parts.na >= 3 && !blownAsSold) ? Breathes::Throttles : breathes == "CARB" ? Breathes::Carburettors : Breathes::Plenum;
    b.runner = std::clamp(f.runner / 1000, 0.08, 0.6) * q.runner * (1 - 0.18 * cam), b.plenum = std::clamp(f.plenum, 0.25, 14.0) * (1 + 0.3 * cam);
    const double draws = b.litres * (b.rotary ? 2 : 1) * b.top / 6500; // (what it swallows, as litres at 6,500 rpm)
    b.ductWide = std::clamp(0.043 * std::sqrt(draws), 0.024, 0.13), b.snorkelWide = b.ductWide * 0.92;
    b.duct = 0.45, b.snorkel = 0.40, b.filterBox = std::clamp(3 + 2.4 * b.litres, 2.0, 14.0), b.filter = 1;
    if (b.breathes == Breathes::Carburettors) // (a round filter on top of it)
        b.duct = 0.09, b.snorkel = Between(0.2, 0.08, old), b.filterBox = std::clamp(1.5 + b.litres, 1.2, 7.0), b.snorkelWide = b.ductWide * 1.1;
    if (racer || parts.na >= 2 || parts.turbo >= 1 || told.tuner) // (an open filter, or a trumpet each)
        b.filterBox = 1.2 + 0.5 * b.litres, b.snorkel = 0.06, b.snorkelWide = b.ductWide * 1.25, b.filter = 0.6, b.duct = 0.3;
    b.turbo = blownAsSold || parts.turbo > 0, b.turbos = f.air == 2 && parts.turbo < 4 ? 2 : 1;
    b.blower = (f.air == 3 || f.air == 4 || parts.blower) && !b.turbo;
    // (its horns bark; a box and a snorkel keep most of it in, and a turbine wheel nearly all)
    b.intakeOver = (b.turbo ? -14 : b.breathes == Breathes::Throttles ? -3 : b.breathes == Breathes::Carburettors ? -5 : -8) + (b.snorkel < 0.07 ? 3 : 0) + q.intakeUp;
    if (b.turbo || b.blower)
    {
        // The torque says what it is blown with: 11.5 bar in the cylinder come of the air alone
        const double pushes = car && car->torque > 0 ? 4 * kPi * car->torque / (b.litres * 1e-3 * (b.rotary ? 2 : 1)) / 1e5 : 0;
        b.boost = blownAsSold || f.air == 3 ? (pushes > 0 ? std::clamp(pushes / 11.5 - 1, 0.25, 2.6) : std::max(0.3, f.boost)) : 0.45;
        const double big = parts.turbo / 5.0;
        if (parts.turbo)
            b.boost = blownAsSold ? b.boost * (1 + 0.7 * big) : 0.35 + 0.75 * big;
        b.spools = std::clamp((car && car->there > 0 && blownAsSold ? car->there : 3200) / b.top, 0.25, 0.75) * (1 + 0.3 * big);
        b.turbineOpen = 1 + 0.6 * big + (racer ? 0.25 : 0);
        if (!blownAsSold && f.air != 3 && !b.diesel) // (a kit's pistons)
            b.squeeze = std::min(b.squeeze, 10.5);
        if (f.air == 4 && !parts.turbo)
            b.both = true, b.spools = std::min(b.spools, 0.3);
        b.duct *= 1.2;
    }

    // out of the head: the manifold
    b.primary = std::clamp(f.primary / 1000 * q.primary, 0.05, 1.6), b.primaryWide = std::clamp(f.primaryWide / 1000 - 0.003, 0.02, 0.065), b.uneven = std::clamp(f.spread / 2, 0.005, 0.32);
    b.manifold = manifold == "LOG" ? Manifold::Log : manifold == "4-2-1" ? Manifold::FourTwoOne : Manifold::Primaries;
    b.secondary = std::max(0.2, 0.75 * b.primary);
    if (b.manifold == Manifold::Log)
        b.primary = std::min(b.primary, 0.16);
    int stage = open ? 3 : std::clamp(parts.exhaust, 0, 3);
    if (racer && f.silencers > 1.5)
        stage = 2;
    if (stage == 3 || parts.na >= 2) // (a tubular one, its pipes alike)
    {
        if (b.manifold == Manifold::Log)
            b.manifold = Manifold::Primaries, b.primary = blownAsSold ? 0.38 : 0.62;
        b.uneven = std::min(b.uneven, 0.05), b.primaryWide *= 1.08;
    }

    // and on to the tips, by where they are
    b.joins = twoBanks ? f.joins : f.joins == Joins::Y || f.joins == Joins::YDual ? f.joins : Joins::Single;
    b.pipe = std::clamp(f.pipe / 1000 - 0.003, 0.022, 0.12);
    const int position = car ? car->position : 0;
    const double engineAt = position == 0 ? -0.52 * (car ? car->wheelbase / 1000 : 2.5) + 0.25 : position == 1 ? 0.6 : 0.62 * (car ? car->wheelbase / 1000 : 2.4);
    const double tipZ = car ? car->tipZ : 2.0, side = car ? std::max(std::abs(car->tipX), std::abs(car->tip2X)) : 0.5;
    double way = std::abs(tipZ - engineAt) + 0.35 * side + 0.25;
    const bool roundabout = !racer && position > 0;
    if (roundabout) // (a road car's goes round to find the room for its silencer)
        way = std::max(way + 0.7, 1.6);
    way = std::max(way, racer ? 0.5 : 1.1) * q.way;
    b.tips = std::clamp(int(f.tips), 1, 4);
    if (car && car->tips >= 2)
        b.tips = std::max(b.tips, 2);
    b.cats = std::clamp(int(f.cats), 0, 2);
    const int silencers = int(f.silencers);
    const double paths = twoBanks && (b.joins == Joins::Dual || b.joins == Joins::X || b.joins == Joins::H) ? 2 : 1;
    const double litres = std::clamp((9 + 3.6 * b.litres * (b.rotary ? 1.6 : 1)) * (1 - 0.35 * old), 3.0, 34.0) / (paths > 1 ? 1.5 : 1) * q.box;
    const double shift = double(told.seed % 997) / 997; // (no two cars' boxes are alike)
    b.last = { Box::Chambers, litres * (0.9 + 0.2 * shift), (0.34 + 0.0055 * litres + 0.06 * shift) * q.boxLength, b.pipe * 0.92, 0.55 };
    b.first = silencers >= 2 ? Silencer{ Box::Resonator, 1.8 + 1.0 * b.litres / paths, 0.30 + 0.12 * shift, b.pipe * 0.95, 0.9 } : Silencer{};
    b.tail = Between(0.22, 0.42, shift), b.tailWide = std::clamp(b.pipe * (b.tips > paths ? 0.80 : 1.02), 0.02, 0.10);
    if (silencers == 0)
        b.last = {}, b.first = {};
    static constexpr double over[4] = { -10, -8, -4.5, -0.5 };
    static constexpr double opens[4] = { 0, 1, 2, 3.5 };
    b.exhaustOver = over[open ? 3 : stage], b.opens = opens[stage];
    if (stage >= 1)
    {
        // A straight pipe with holes, through packing; wider, and with less of it at each stage
        static constexpr double pipes[4] = { 1, 1.08, 1.16, 1.25 }, size[4] = { 1, 0.62, 0.42, 0.2 }, packed[4] = { 1, 1, 0.6, 0.15 }, tails[4] = { 1, 1.15, 1.3, 1.4 };
        b.pipe *= pipes[stage], b.tailWide = std::max(b.tailWide * tails[stage], stage == 3 ? b.pipe : 0.0);
        b.last = { Box::Packed, std::max(1.2, litres * size[stage]), (stage == 3 ? 0.22 : 0.42) * q.boxLength, b.pipe, packed[stage] };
        if (stage == 2)
            b.first = b.first.kind == Box::None ? b.first : Silencer{ Box::Resonator, 1.2 + 0.5 * b.litres, 0.25, b.pipe, 0.7 };
        if (stage == 3)
            b.first = {}, b.cats = 0;
        else if (stage == 2)
            b.cats = std::min(b.cats, 1);
        if (racer && silencers == 0) // (next to nothing)
            b.last.litres *= 0.6, b.last.packing *= 0.6;
        if (racer)
            b.first = {};
    }
    const double cats = b.cats * 0.55, rest = std::max(0.25, way - cats - b.tail - b.last.length - b.primary * 0.4);
    const double front = std::clamp(0.42 * q.front, 0.1, 0.9);
    b.front = rest * front, b.middle = rest * (1 - front);
    // (a race car's or a tuner's pulses come out steeper than any that was recorded: no brighter than the brightest of those, with a racing exhaust)
    b.tail *= q.tail, b.apart *= q.apart, b.uneven = std::min(0.45, b.uneven * q.uneven), b.rings = q.block, b.blockUp = q.blockUp, b.dull = q.dull - (told.race || told.tuner ? 6 : 0), b.ear = q.ear;
    (void)each, (void)port;
    return b;
}
}
