#pragma once
// An engine as it is built, and the sound it makes: its cylinders burn, its valves let go into its own manifold, and the network (network.h)
// takes it from there. Every length, width and angle is the car's (blueprint.h); what is left to choose is how things in general behave.
#include <algorithm>
#include <array>
#include <memory>
#include <string>

#include "hal/enginesim/facts.h"
#include "hal/enginesim/network.h"

namespace hal::sim
{
enum class Manifold { Log, Primaries, FourTwoOne };          // short ports into one pipe; a pipe for each; in pairs, and the pairs in two
enum class Box { None, Chambers, Packed, Resonator };        // a silencer of rooms and pipes; a perforated pipe through packing; a small one of those
enum class Breathes { Plenum, Throttles, Carburettors };

struct Silencer
{
    Box kind = Box::None;
    double litres = 10, length = 0.45, pipe = 0.05; // of the box, and the pipe in it
    double packing = 1;                             // how much is in it: 1 full, 0 burnt out
};
struct Fires { double at; int bank; }; // degrees of the cycle

struct Blueprint
{
    std::string name;
    std::vector<Fires> fires;
    bool inRow = false; // (its two banks are the halves of one row)
    double cycle = 720;
    bool rotary = false, diesel = false, twoStroke = false;
    double litres = 2, bore = 0.086, stroke = 0.086, squeeze = 10, rod = 1.65;
    int valves = 4;
    double exOpens = 130, exCloses = 372, inOpens = 348, inCloses = 586; // degrees after the firing top
    double switchRpm = 0, mildCam = 0.78;                                // (a second set of cams under these revs: how much of the first's opening)
    double unlike = 1;                                                   // how much its cylinders differ, to those of most engines
    double idle = 850, top = 7000;
    // the intake
    Breathes breathes = Breathes::Plenum;
    double runner = 0.32, plenum = 3, duct = 0.45, ductWide = 0.065, filterBox = 7, snorkel = 0.45, snorkelWide = 0.065, filter = 1;
    // what blows it
    bool turbo = false, blower = false, both = false; // (both: a blower for low revs before its turbo)
    int turbos = 1;
    double boost = 0, spools = 0.4, turbineOpen = 1; // bar; where in the revs it is there; how free its turbine is
    // the exhaust
    Manifold manifold = Manifold::Primaries;
    double primary = 0.45, primaryWide = 0.040, uneven = 0.03, secondary = 0.35;
    Joins joins = Joins::Single;
    double pipe = 0.055, front = 0.9, middle = 1.4, tail = 0.35, tailWide = 0.05; // m: to the join, on to the last silencer, out of it
    double apart = 0.35;                                                             // how much further the second bank's gas has to go to the join, m
    int cats = 1, tips = 1;
    Silencer first, last;
    double rough = 1;                            // how much its burns differ
    double rings = 1;                            // how high its block rings
    double blockUp = 0, dull = 0;              // dB, as it is heard (listen.h)
    std::array<double, 8> ear{};               // the same, of all of it, by octaves
    double exhaustOver = -7.5;                    // dB: how much louder its exhaust is than the engine and its intake
    double opens = 0;                             // dB: how much brighter all of it is than with the exhaust it was sold with
    double intakeOver = -8;                      // and its intake than the engine itself
    int seed = 1;
};

// What is the same for all of them, and was found by comparing with recordings (tools/engine-sim)
struct Nature
{
    double wall = 0.8, packing = 3, turbulence = 2, jet = 2.21, differ = 2.5, block = 1, intake = 1, lean = 0.988, chamberWall = 3, cat = 3, turbine = 0.592, room = 1.3, rush = 1.3, rushHz = 750, climb = 0.8, shake = 0.117, rushLow = 180, lose = 0.6, unlike = 3.11, leak = 2.26, merge = 0.302, mergeHz = 2500, shell = 25.9, raced = 1.18, apart = 0.6, uneven = 2, coast = 2.2, fuel = 0.6, modal = 0.65, local = 0.8, higher = 0.0754, walls = 0.6, paths = 150, burn = 0.8, ring = 0.24, gusty = 0.5, gusts = 12;
    // How a cylinder gives more for some cycles and then less, and lets more out: how much, and how much of that is new each cycle. And how much each
    // cycle differs from the one before by itself
    double drifts = 0.25, sags = 0.04, renews = 0.3, jolts = 0.33;
};

class Engine
{
    struct Cylinder
    {
        double fires = 0;
        int bank = 0, place = 0, inTube = -1, exTube = -1, atThrottle = -1;
        double V = 0, P = kAir, T = 400, m = 0, fresh = 0, back = 0;
        double heat = 0, burnt = 0, burnAt = 0, burnFor = 50, trim = 1, lets = 1, late = 0, drift = 0, sag = 0;
        bool burns = false;
        double was = 0, exFlow = 0;
        Low eddy, eddy2, eddySlow;
    };
    Blueprint b;
    Nature nature;
    std::vector<Tube> tubes;
    std::vector<int> hot;          // (which of them are the exhaust's)
    std::vector<double> fromPort;  // how far along the exhaust each starts, m
    std::vector<Meeting> meetings;
    std::vector<Hurdle> hurdles;
    std::vector<Mouth> mouths;     // the tips, then the inlets
    size_t tips = 0;
    std::vector<int> turbines, throttles, compressors;
    std::vector<int> cats, merges;
    std::vector<Cylinder> cylinders;
    std::vector<double> toStart, toEnd; // what goes into each tube this step
    Noise noise, bangs; // scheduling a pocket must leave the running engine alone
    uint32_t at = 0;
    double angle = 0, omega = 0, omegaTo = 0, glide = 0, gas = 0, gasTo = 0;
    double twist = 0, deflection = 0; // the uneven push on the flywheel and how far the crank has turned for it
    double clearance = 0, swept = 0, bore = 0, piston = 0, crank = 0, conRod = 0, exArea = 0, inArea = 0;
    double heatIn = 0.4, spin = 0, meanFlow = 0, meanFull = 1, waste = 1, turbineDrop = 0;
    uint64_t warmed = 0;
    // the block
    struct Mode { double a1 = 0, a2 = 0, g = 0, z1 = 0, z2 = 0; std::array<double, 16> shape{}; } modes[9];
    double tick = 0, cut = 0;
    Low jetLow[8], jetLower[8], jetHigh[8], beam[8], beam2[8], tornLow, tearing[8];
    double coasting = 0, eddies = 0, hurry = 1, opened = 0;
    struct Pocket { int in = -1; double at = 0, lasts = 0, bar = 0; } pockets[14];
    double strike = 0;
    double gust = 0; // how much better or worse all of them burn right now, with the throttle shut
    bool still = false;
    Low mergeLow[4];
    struct Wall { int tube; double loud; size_t late; Low low; std::array<float, 192> line{}; }; // a pipe of the manifold: how much of it is heard through its wall, and how much later
    std::vector<Wall> walls;

    double Volume(double degrees) const
    {
        const double a = degrees * kPi / 180;
        if (b.rotary)
            return clearance + swept * 0.5 * (1 - std::cos(a));
        const double s = crank * std::sin(a);
        return clearance + piston * (crank + conRod - crank * std::cos(a) - std::sqrt(conRod * conRod - s * s));
    }
    // How far a valve is open, 0 to 1: a cam lifts it gently, holds it, and lets it down; a rotary's port is uncovered sooner
    double Opening(double a, double opens, double closes) const
    {
        const double u = (a - opens) / (closes - opens);
        if (u <= 0 || u >= 1)
            return 0;
        const double s = std::sin(kPi * u);
        if (b.rotary || b.twoStroke)
        {
            const double x = std::min(1.0, s / 0.6); // (the edge that uncovers it takes a seventh of its time to go by)
            return x * x * (3 - 2 * x);
        }
        return s * s * (1.6 - 0.6 * s * s);
    }
    // Through a valve into the end of a tube: worked out together with the wave it sends, so that it cannot run away. Returns kg/s out of the cylinder
    // (the waves add up in the eighth root of the pressure: so none of them can be under a vacuum)
    static double Valve(const Cylinder& c, double V, double wave, double Tp, double Z, double area, double& into)
    {
        const double x = std::max(0.55, 1 + wave / (8 * kAir)), x2 = x * x, x4 = x2 * x2, Pp = kAir * x4 * x4;
        Z *= x4 * x2 * x;
        const double d = c.P - Pp;
        const bool out = d >= 0;
        const double Pu = out ? c.P : Pp, Pd = out ? Pp : c.P, Tu = out ? c.T : Tp, rho = Pu / (kGas * Tu);
        const double wider = std::min(8.0, Pu / Pd) * (out ? Tp / c.T : 1.0), spring = 1.33 * c.P * kStep / V;
        const double all = out ? Z * wider + spring : Z + spring * wider, k = 2 * area * area / rho;
        double u = 0.5 * (-k * all + std::sqrt(k * k * all * all + 4 * k * std::abs(d)));
        u = std::min(u, 0.68 * area * std::sqrt(kGas * Tu)); // (no faster than sound)
        if (!out)
        {
            into = -u;
            return -u * std::max(0.08 * kAir, Pp - Z * u) / (kGas * Tp);
        }
        into = u * wider;
        return u * rho;
    }
    void Move(Cylinder& c, double kgs, double kelvin, double fresh)
    {
        const double dm = kgs * kStep;
        if (dm >= 0)
        {
            const double part = std::min(0.5, dm / c.m);
            c.P -= 1.33 * kGas * c.T * dm / c.V, c.m *= 1 - part, c.fresh *= 1 - part;
        }
        else
            c.P -= 1.33 * kGas * kelvin * dm / c.V, c.m -= dm, c.fresh -= dm * fresh;
        c.P = std::max(c.P, 3000.0), c.T = c.P * c.V / (c.m * kGas);
    }
    // The gas tears at a pitch as high as it is fast and the gap it squeezes through is narrow: a rotary's port has no valve in it
    void Tear()
    {
        const double hz = nature.rushHz * std::pow(std::clamp(Rpm() / b.top, 0.15, 1.1) / 0.75, nature.climb) * 0.086 / bore * (b.rotary ? 0.45 : 1);
        for (Cylinder& c : cylinders)
            c.eddy.Set(hz), c.eddy2.Set(hz);
        eddies = 0.30 * 1.732 * std::sqrt(kRate / (hz * kPi)) * 1.4; // (rms 0.3 of what flows)
    }
    // Once a cycle: what this charge will give, and when. No two are alike
    void Arm(Cylinder& c)
    {
        c.burns = false;
        const double fresh = std::clamp(c.fresh / std::max(c.m, 1e-9), 0.0, 1.0), stale = std::clamp((1 - fresh - 0.14) / 0.42, 0.0, 1.0);
        const double load = std::clamp(gas, 0.0, 1.0), revs = std::clamp(Rpm() / b.top, 0.0, 1.1);
        const double luck = std::clamp(nature.jolts * noise.Bell(), -2.6, 2.6), anew = std::sqrt(2 * nature.renews - nature.renews * nature.renews);
        c.drift += noise.Bell() * anew - c.drift * nature.renews, c.sag += noise.Bell() * anew - c.sag * nature.renews;
        // (once for each of them: as long a step as there is between two)
        const double keeps = std::exp(-2 * kPi * nature.gusts * 120 / std::max(300.0, Rpm()) / double(cylinders.size()));
        gust = gust * keeps + noise.Bell() * std::sqrt(1 - keeps * keeps);
        // (2 to 3 parts in a hundred at full load, and ten at idle)
        const double spread = nature.differ * b.rough * (0.024 + 0.05 * (1 - load) + 0.12 * stale);
        double full = c.fresh * (b.diesel ? 1.9e6 * std::min(1.0, 0.12 + 0.88 * load) : 2.65e6);
        full *= (1 - (1 - nature.fuel) * coasting) * std::clamp(1 + nature.gusty * coasting * gust, 0.4, 1.4); // (lean, or every other one of them; and well or badly, all of them together)
        // An upshift under power cuts a few burns. As the clutch bites again,
        // each cylinder catches on its own firing, through the same pipes.
        if (cut > 0 && noise.One() < std::min(1.0, cut / 0.035))
            full = 0;
        c.heat = full * std::clamp(1 - 0.5 * stale + spread * (1 + 0.6 * coasting) * luck * (1 - 0.3 * load * (1 - stale)) + nature.drifts * c.drift, 0.05, 1.4) * c.trim;
        const double early = b.diesel ? 6 : 13 + 14 * revs + 8 * (1 - load) - (b.turbo ? 7 * spin : 0) + 10 * stale;
        // (however unlike they are, the spark is at one place, and nothing burns at once)
        c.burnFor = b.diesel ? 55 : (b.rotary ? 78 : 50) * nature.burn * (1 + 0.6 * stale) * std::clamp(1 + 0.5 * spread * noise.Bell(), 0.6, 1.8);
        c.burnAt = std::clamp(-early - std::clamp(60 * spread * luck, -14.0, 14.0), -75.0, 20.0);
        if (!b.rotary && !b.diesel && !b.twoStroke)
        {
            // Under power, half of it has burnt 8 to 12 degrees after the top: with the spark's advance alone, a quick engine burnt too soon
            const double normal = 50 * nature.burn * (1 + 0.6 * stale), much = 0.5 * std::clamp(3 * load, 0.0, 1.0) * (1 - stale);
            const double lasts = normal * std::clamp(1 - 0.07 * noise.Bell(), 0.7, 1.3), from = 8 + 4 * spin - 0.487 * normal;
            c.burnFor += much * (lasts - c.burnFor), c.burnAt += much * (from - 0.8 * luck - c.burnAt);
        }
        c.burns = true, c.burnt = 0;
        c.fresh *= 0.02;
    }

    int NewTube(double length, double wide, bool exhaust, double from = 0)
    {
        Tube t;
        t.wall = nature.wall;
        Gas g = exhaust ? Gas{ 800, 1.33 } : Gas{ 305, 1.4 };
        t.Make(std::max(length, 0.012), kPi * wide * wide / 4, g);
        t.leans = exhaust && length > 0.08 ? nature.lean : 0;
        tubes.push_back(std::move(t));
        fromPort.push_back(from);
        if (exhaust)
            hot.push_back(int(tubes.size()) - 1);
        return int(tubes.size()) - 1;
    }
    int Meet(std::initializer_list<Meeting::End> ends, double room = 0)
    {
        Meeting m;
        m.ends = ends, m.room = room;
        m.Set();
        meetings.push_back(m);
        return int(meetings.size()) - 1;
    }
    int Put(int before, int after, double steady, double square)
    {
        Hurdle h;
        h.before = before, h.after = after, h.steady = steady, h.square = square;
        hurdles.push_back(h);
        return int(hurdles.size()) - 1;
    }
    double Along(int tube) const { return fromPort[size_t(tube)] + tubes[size_t(tube)].length; }

    // A straight pipe with holes through packing. Each slice of it has some of the packing beside it
    int Packed(int from, const Silencer& s)
    {
        const int slices = std::clamp(int(s.length / 0.055), 3, 10);
        const double each = s.length / slices, inside = kPi * s.pipe * s.pipe / 4 * s.length, round = std::max(s.litres * 1e-3 - inside, 0.3e-3);
        const double outer = std::sqrt(4 * s.litres * 1e-3 / (kPi * s.length)), thick = std::max(0.008, (outer - s.pipe) / 2);
        for (int i = 0; i < slices; i++)
        {
            static constexpr double uneven[10] = { 0.62, 1.31, 0.84, 1.45, 0.7, 1.2, 0.95, 1.38, 0.66, 0.89 }; // (alike, they would ring together)
            const int t = NewTube(each * uneven[i], s.pipe, true, Along(from));
            const int m = Meet({ { from, true }, { t, false } });
            // What goes in finds the wool (14,000 Pa s/m2) and at least a wave's own impedance in it, and the holes with gas streaming past;
            // with less of it in the box, less of the wall takes part
            const double wool = 14000 * thick * 0.6 + 420, part = std::max(0.02, nature.packing * s.packing * (s.packing < 0.3 ? nature.raced : 1));
            meetings[size_t(m)].behind = round / slices, meetings[size_t(m)].resist = wool / part / (kPi * s.pipe * each * uneven[i]);
            meetings[size_t(m)].Set();
            from = t;
        }
        return from;
    }
    // Two rooms and the pipes between them: in through the first to the far one, back to the first, and out through the far one. Each room is a
    // short, wide pipe, closed at both ends, with the pipes' mouths some way in; some gas goes through the holes and the packing on the way
    int Chambers(int from, const Silencer& s, std::vector<int>& outs, int ways, double tailWide)
    {
        const double cross = nature.room * s.litres * 1e-3 / s.length, wide = std::sqrt(4 * cross / kPi);
        const double farRoom = 0.42 * s.length, nearRoom = 0.58 * s.length;
        const auto room = [&](double length, double at) {
            const int t = NewTube(length, wide, true, at);
            tubes[size_t(t)].wall = 9 * nature.chamberWall, tubes[size_t(t)].leans = 0;
            tubes[size_t(t)].Heat({ 799, 1.33 });
            return t;
        };
        const double d0 = Along(from);
        // in, through the near room: its holes leak into it
        const int in1 = NewTube(nearRoom * 0.5, s.pipe, true, d0), in2 = NewTube(nearRoom * 0.5 + 0.03, s.pipe, true, d0 + nearRoom * 0.5);
        Meet({ { from, true }, { in1, false } });
        const int f1 = room(farRoom * 0.30, d0 + 0.3), f2 = room(farRoom * 0.45, d0 + 0.3), f3 = room(farRoom * 0.25, d0 + 0.3);
        const int n1 = room(nearRoom * 0.22, d0 + 0.6), n2 = room(nearRoom * 0.38, d0 + 0.6), n3 = room(nearRoom * 0.40, d0 + 0.6);
        Meet({ { f1, false } }), Meet({ { f3, true } }), Meet({ { n1, false } }), Meet({ { n3, true } });
        const double Zp = 230 / (kPi * s.pipe * s.pipe / 4);
        const int leak = NewTube(0.012, s.pipe * 0.55 * std::sqrt(nature.leak), true, d0 + 0.2);
        Meet({ { in1, true }, { in2, false }, { leak, false } });
        const int back = NewTube(s.length * 0.55, s.pipe, true, d0 + 0.45);
        Meet({ { in2, true }, { f1, true }, { f2, false } });
        Meet({ { f2, true }, { f3, false }, { back, false } });
        // the near room: in from the pipe back; the way out begins at its other end
        const int m1 = Meet({ { n1, true }, { n2, false }, { back, true } });
        Meeting last;
        last.ends = { { n2, true }, { n3, false } };
        for (int i = 0; i < ways; i++)
        {
            const int out = NewTube(farRoom + 0.05, tailWide, true, d0 + 0.75);
            last.ends.push_back({ out, false }), outs.push_back(out);
        }
        last.Set(), meetings.push_back(last);
        const int l2 = NewTube(0.012, s.pipe * 0.55 * std::sqrt(nature.leak), true, d0 + 0.2);
        Put(leak, l2, 0.9 * Zp / nature.leak, 0);
        meetings[size_t(m1)].ends.push_back({ l2, true });
        // wool in the near room
        meetings[size_t(m1)].behind = 0.25 * s.litres * 1e-3 * s.packing, meetings[size_t(m1)].resist = 0.35 * Zp / nature.packing, meetings[size_t(m1)].Set();
        return outs.back();
    }
    int Box_(int from, const Silencer& s, std::vector<int>& outs, int ways, double tailWide)
    {
        if (s.kind == Box::Chambers)
            return Chambers(from, s, outs, ways, tailWide);
        if (s.kind != Box::None)
            from = Packed(from, s);
        Meeting m;
        m.ends = { { from, true } };
        for (int i = 0; i < ways; i++)
        {
            const int out = NewTube(0.05, tailWide, true, Along(from));
            m.ends.push_back({ out, false }), outs.push_back(out);
        }
        m.Set(), meetings.push_back(m);
        return outs.back();
    }
    int Go(int from, double length, double wide)
    {
        const int t = NewTube(length, wide, true, Along(from));
        Meet({ { from, true }, { t, false } });
        return t;
    }

    void BuildExhaust()
    {
        int banks = 0;
        for (const Cylinder& c : cylinders)
            banks = std::max(banks, c.bank + 1);
        Noise dice;
        dice.s = uint32_t(b.seed) * 2654435761u | 1;
        std::vector<int> outOf;
        // where in its bank's row a cylinder stands, by when it fires (1-3-4-2, 1-5-3-6-2-4, 1-2-4-5-3 ...)
        static constexpr int rows[7][6] = { { 0 }, { 0 }, { 0, 1 }, { 0, 1, 2 }, { 0, 2, 3, 1 }, { 0, 1, 3, 4, 2 }, { 0, 4, 2, 5, 1, 3 } };
        for (int bank = 0; bank < banks; bank++)
        {
            std::vector<int> mine;
            for (size_t i = 0; i < cylinders.size(); i++)
                if (cylinders[i].bank == bank)
                    mine.push_back(int(i));
            const int n = int(mine.size());
            std::vector<int> row(mine);
            for (int i = 0; i < n; i++)
                row[size_t(n <= 6 ? rows[n][i] : i)] = mine[size_t(i)];
            for (int i = 0; i < n; i++)
                cylinders[size_t(mine[size_t(i)])].place = (n <= 6 ? rows[n][i] : i) + (b.inRow ? bank * n : 0);
            const auto some = [&](double most) { return 1 + most * dice.Both(); };
            if (b.rotary) // (three chambers go round in each housing, and share its port)
            {
                const int rotors = std::max(1, int(cylinders.size()) / 3);
                std::vector<int> ends;
                for (int r = 0; r < rotors; r++)
                    ends.push_back(NewTube(b.primary * (1 + b.uneven * (r & 1 ? 1 : -1)) * some(0.01), b.primaryWide, true));
                for (size_t i = 0; i < cylinders.size(); i++)
                    cylinders[i].exTube = ends[i % size_t(rotors)];
                const int out = NewTube(0.09, b.pipe, true, b.primary);
                Meeting m;
                for (int e : ends)
                    m.ends.push_back({ e, true });
                m.ends.push_back({ out, false });
                m.Set(), meetings.push_back(m);
                outOf.push_back(out);
                break;
            }
            if (b.manifold == Manifold::Log && n > 1)
            {
                int before = -1;
                for (int i = 0; i < n; i++)
                {
                    const int port = NewTube(b.primary * some(b.uneven), b.primaryWide, true), log = NewTube(b.bore * 1.12, b.primaryWide * 1.22, true, b.primary + i * b.bore);
                    cylinders[size_t(row[size_t(i)])].exTube = port;
                    if (before < 0)
                        Meet({ { port, true }, { log, false } });
                    else
                        Meet({ { port, true }, { before, true }, { log, false } });
                    before = log;
                }
                outOf.push_back(before);
                continue;
            }
            static constexpr double off[8] = { -1, 0.55, 1, -0.45, 0.8, -0.75, 0.3, -0.2 };
            std::vector<int> ends;
            for (int i = 0; i < n; i++)
            {
                const int port = NewTube(b.primary * (1 + std::min(0.4, b.uneven * nature.uneven) * off[i % 8]) * some(0.006), b.primaryWide, true);
                cylinders[size_t(row[size_t(i)])].exTube = port, ends.push_back(port);
            }
            if (b.manifold == Manifold::FourTwoOne && n == 4)
            {
                const double wide = b.primaryWide * 1.17;
                const int p1 = NewTube(b.secondary, wide, true, b.primary), p2 = NewTube(b.secondary * (1.01 + 0.1 * nature.apart), wide, true, b.primary);
                Meet({ { ends[0], true }, { ends[3], true }, { p1, false } }), Meet({ { ends[1], true }, { ends[2], true }, { p2, false } });
                ends = { p1, p2 };
            }
            const int out = NewTube(0.09, b.pipe, true, b.primary + (b.manifold == Manifold::FourTwoOne ? b.secondary : 0));
            Meeting m;
            for (int e : ends)
                m.ends.push_back({ e, true });
            m.ends.push_back({ out, false });
            m.Set(), meetings.push_back(m);
            outOf.push_back(out);
        }
        merges = outOf;
        const double across = kPi * b.pipe * b.pipe / 4, Zp = 230 / across;
        if (b.turbo)
        {
            // A single turbo takes both banks; two have one each
            if (outOf.size() > 1 && b.turbos < 2)
            {
                const int t = NewTube(0.12, b.pipe, true, Along(outOf[0]));
                const int over = Go(outOf[1], 0.15 + nature.apart * b.apart, b.pipe);
                Meet({ { outOf[0], true }, { over, true }, { t, false } });
                outOf = { t };
            }
            for (int& p : outOf)
            {
                const int after = NewTube(0.10, b.pipe * 1.08, true, Along(p) + 0.1);
                tubes[size_t(after)].wall *= 1.5;
                turbines.push_back(Put(p, after, 0.1 * Zp, 0));
                p = after;
            }
        }
        const auto cat = [&](int from) {
            const double wide = b.pipe * 2.0;
            const int in = Go(from, 0.05, wide), out = NewTube(0.12, wide * 0.87, true, Along(in));
            tubes[size_t(out)].wall = 25; // (narrow channels)
            cats.push_back(Put(in, out, nature.cat * 45 / (kPi * wide * wide / 4), 0));
            return Go(out, 0.05, wide);
        };
        for (int i = 0; i < b.cats; i++)
            for (size_t k = 0; k < outOf.size(); k++)
                outOf[k] = cat(Go(outOf[k], (i ? 0.45 : 0.30) * (1 + 0.04 * double(k)), b.pipe));
        for (size_t k = 0; k < outOf.size(); k++)
            outOf[k] = Go(outOf[k], b.front + 0.02 + double(k) * nature.apart * b.apart, b.pipe);
        int ways = std::max(1, b.tips);
        if (outOf.size() > 1)
        {
            if (b.joins == Joins::Y || b.joins == Joins::YDual || b.joins == Joins::Single)
            {
                const int t = NewTube(0.2, b.pipe * 1.22, true, Along(outOf[0]));
                Meet({ { outOf[0], true }, { outOf[1], true }, { t, false } });
                outOf = { t };
                b.pipe *= 1.18;
            }
            else if (b.joins == Joins::X)
            {
                const int l = NewTube(0.15, b.pipe, true, Along(outOf[0])), r = NewTube(0.15, b.pipe, true, Along(outOf[1]));
                Meet({ { outOf[0], true }, { outOf[1], true }, { l, false }, { r, false } });
                outOf = { l, r };
            }
            else if (b.joins == Joins::H)
            {
                const int l = NewTube(0.15, b.pipe, true, Along(outOf[0])), r = NewTube(0.15, b.pipe, true, Along(outOf[1])), over = NewTube(0.25, b.pipe * 0.8, true, Along(outOf[0]));
                Meet({ { outOf[0], true }, { l, false }, { over, false } }), Meet({ { outOf[1], true }, { r, false }, { over, true } });
                outOf = { l, r };
            }
        }
        ways = std::max(1, ways / int(outOf.size()));
        for (size_t k = 0; k < outOf.size(); k++)
        {
            int p = outOf[k];
            std::vector<int> outs;
            const double off = 1 + 0.03 * double(k);
            if (b.first.kind != Box::None)
            {
                std::vector<int> one;
                p = Go(p, b.middle * 0.4 * off, b.pipe);
                p = Box_(p, b.first, one, 1, b.pipe);
                p = Go(p, b.middle * 0.6 * off, b.pipe);
            }
            else
                p = Go(p, b.middle * off, b.pipe);
            Box_(p, b.last, outs, ways, b.tailWide);
            for (size_t i = 0; i < outs.size(); i++)
            {
                const int t = Go(outs[i], b.tail * (1 + 0.05 * double(i)), b.tailWide);
                Mouth m;
                m.tube = t, m.keeps = 0.97;
                mouths.push_back(m);
            }
        }
        tips = mouths.size();
    }

    bool Shares(Cylinder& c) // (a rotary's chamber: the port is there already)
    {
        const size_t i = size_t(&c - cylinders.data()), rotors = std::max<size_t>(1, cylinders.size() / 3);
        if (!b.rotary || i < rotors)
            return false;
        c.inTube = cylinders[i % rotors].inTube, c.atThrottle = cylinders[i % rotors].atThrottle;
        return true;
    }
    void BuildIntake()
    {
        const double port = std::sqrt(4 * 0.24 * piston / kPi);
        const int box = NewTube(b.snorkel, b.snorkelWide, false);
        const int fromBox = NewTube(b.duct, b.ductWide, false);
        // the inlet's mouth is the snorkel's start; the filter is between its box and the duct
        Mouth m;
        m.tube = box, m.far_ = false;
        const int clean = NewTube(0.05, b.ductWide, false);
        Meet({ { box, true }, { clean, false } }, b.filterBox * 1e-3);
        Put(clean, fromBox, 60 * b.filter / (kPi * b.ductWide * b.ductWide / 4), 0);
        int last = fromBox;
        if (b.turbo || b.blower)
        {
            const int pressed = NewTube(0.5, b.ductWide * 0.85, false);
            compressors.push_back(Put(last, pressed, 0.5 * 410 / (kPi * b.ductWide * b.ductWide / 4), 0));
            const int cooler = NewTube(0.45, b.ductWide * 0.9, false);
            Meet({ { pressed, true }, { cooler, false } }, 4e-3); // (the intercooler's tanks)
            last = cooler;
        }
        if (b.breathes == Breathes::Throttles)
        {
            Meeting all;
            all.ends = { { last, true } }, all.room = std::max(2.0, b.plenum) * 1e-3;
            for (Cylinder& c : cylinders)
            {
                if (Shares(c))
                    continue;
                const int horn = NewTube(b.runner * 0.45, port * 1.1, false), run = NewTube(b.runner * 0.55, port, false);
                all.ends.push_back({ horn, false });
                throttles.push_back(Put(horn, run, 0, 0)), c.atThrottle = throttles.back();
                c.inTube = run;
            }
            all.Set(), meetings.push_back(all);
        }
        else
        {
            const int body = NewTube(0.06, b.ductWide, false);
            throttles.push_back(Put(last, body, 0, 0));
            Meeting all;
            all.ends = { { body, true } }, all.room = b.plenum * 1e-3;
            for (Cylinder& c : cylinders)
            {
                if (Shares(c))
                    continue;
                c.inTube = NewTube(b.runner * (1 + 0.01 * noise.Both()), port, false);
                all.ends.push_back({ c.inTube, false });
            }
            all.Set(), meetings.push_back(all);
        }
        mouths.push_back(m);
    }

    // The gas is hottest at the valves, and cools on its way
    void Warm(int which)
    {
        const int t = hot[size_t(which)];
        const double port = 620 + 480 * heatIn, reach = 1.6 + 5.5 * heatIn, k = std::exp(-(fromPort[size_t(t)] + 0.5 * tubes[size_t(t)].length) / reach);
        tubes[size_t(t)].Heat({ 360 + (port - 360) * k, 1.33 });
    }

public:
    double Rpm() const { return omega * 30 / kPi; }
    double Top() const { return b.top; }
    double Coasting() const { return coasting; } // 0 to 1: off the throttle, over its idle
    const Blueprint& Plan() const { return b; }
    double Strike() const { return strike; }
    double Boost() const { return spin; }
    double Draws() const { return mouths.back().flow / (meanFull * 0.33); } // the air through its inlet, about 1 at the most
    double CylinderPressure(size_t i) const { return cylinders[i].P; }
    double CylinderVolume(size_t i) const { return cylinders[i].V; }
    double CylinderKelvin(size_t i) const { return cylinders[i].T; }
    double PortPressure(size_t i) const { return tubes[size_t(cylinders[i].exTube)].atStart * 2; }
    double Charge(size_t i) const { return cylinders[i].fresh; }
    double Phase(size_t i) const { return cylinders[i].was; }
    double TurbineDrop() const { return turbineDrop; }
    const Tube& Pipe(size_t i) const { return tubes[i]; }
    double From(size_t i) const { return fromPort[i]; }
    double TipSpeed() const { return mouths[0].flow / tubes[size_t(mouths[0].tube)].area; }
    size_t Tubes() const { return tubes.size(); }

    struct Out { double left = 0, right = 0, intake = 0, block = 0, manifold = 0; }; // Pa, a metre from each

    Engine(const Blueprint& plan, const Nature& n = {}) : b(plan), nature(n)
    {
        const int count = int(b.fires.size());
        noise.s ^= uint32_t(b.seed) * 7919u;
        bangs.s = noise.s;
        swept = b.litres * 1e-3 / (b.rotary ? count / 3.0 : count);
        clearance = swept / (b.squeeze - 1);
        bore = b.rotary ? std::cbrt(4 * swept / kPi) : b.bore;
        piston = kPi * bore * bore / 4, crank = swept / piston / 2, conRod = 2 * crank * b.rod;
        const double wide = b.valves >= 4 ? 1 : b.valves == 3 ? 0.86 : 0.72;
        exArea = 0.135 * piston * wide, inArea = 0.165 * piston * wide;
        if (b.rotary)
            exArea = 0.17 * piston, inArea = 0.17 * piston;
        for (const Fires& f : b.fires)
        {
            Cylinder c;
            c.fires = f.at, c.bank = f.bank, c.trim = 1 + 0.04 * b.unlike * nature.unlike * noise.Both(), c.lets = 1 + 0.06 * b.unlike * nature.unlike * noise.Both(), c.late = 2.5 * b.unlike * nature.unlike * noise.Both();
            if (b.rotary && count >= 3 && int(cylinders.size()) >= count / 3)
            {
                const Cylinder& first = cylinders[cylinders.size() % size_t(count / 3)]; // (a rotor's three sides go by the same port)
                c.lets = first.lets, c.late = first.late;
            }
            c.V = Volume(300), c.m = kAir * c.V / (kGas * 400);
            cylinders.push_back(c);
        }
        BuildExhaust(), BuildIntake();
        for (Meeting& m : meetings)
            for (auto& e : m.ends)
            {
                double others = m.room > 0 ? 1.0 : 0.0;
                for (const auto& o : m.ends)
                    others += tubes[size_t(o.tube)].area;
                const double mine = tubes[size_t(e.tube)].area, k = std::max(0.0, 1 - mine / (others - mine + 1e-12));
                e.loses = nature.lose * (k * k + (m.ends.size() > 2 ? 0.25 : 0));
            }
        toStart.assign(tubes.size(), 0), toEnd.assign(tubes.size(), 0);
        meanFull = b.litres * 1e-3 * (b.rotary || b.twoStroke ? 2 : 1) / 2 * b.top / 60 * 0.92 * (1 + b.boost) * 1000 / 300; // m3/s, hot
        for (size_t i = 0; i < mouths.size(); i++)
        {
            const Tube& t = tubes[size_t(mouths[i].tube)];
            mouths[i].Set(t.Radius(), i < tips ? 520 : 344);
            jetHigh[i % 8].Set(120);
            // (a wide pipe throws what is high straight back, by those who stand to a side of it: as a piston does, by its radius)
            const double side = std::min(12000.0, (i < tips ? 520 : 344) / (2 * kPi * t.Radius()) * 3.2);
            beam[i % 8].Set(side), beam2[i % 8].Set(side);
        }
        // The block rings where its size has it: a big one lower. A cylinder at one end moves other parts of it than one in the middle
        const double size = std::pow(std::max(b.litres, 0.3) / 2.0, -0.27);
        static constexpr double hz[9] = { 310, 520, 790, 1080, 1430, 1850, 2400, 3150, 4300 }, loud[9] = { 0.35, 0.6, 0.9, 1, 1, 0.8, 0.55, 0.3, 0.12 };
        int long_ = 1; // (how many stand behind one another)
        for (const Cylinder& c : cylinders)
            long_ = std::max(long_, c.place + 1);
        for (int i = 0; i < 9; i++)
        {
            const double f = hz[i] * size * b.rings * (1 + 0.05 * noise.Both()), q = (9 + 0.6 * i) * nature.ring, w = 2 * kPi * f * kStep, r = std::exp(-w / (2 * q));
            modes[i].a1 = 2 * r * std::cos(w), modes[i].a2 = -r * r, modes[i].g = loud[i] * (1 - r) * std::sin(w);
            // (each cylinder pushes at its own place along the block: with some of its ringing, against some of it, more so the higher that is)
            const double turned = 2 * kPi * noise.One(), local = std::min(1.0, nature.modal * (nature.local + nature.higher * i)), waves = 0.5 + 0.55 * i;
            for (size_t c = 0; c < modes[i].shape.size(); c++)
            {
                const int rotors = std::max(1, int(cylinders.size()) / 3), stands = c >= cylinders.size() ? 0 : b.rotary ? int(c) % rotors : cylinders[c].place;
                const int n = b.rotary ? rotors : long_;
                modes[i].shape[c] = (1 - local) + local * std::cos(kPi * waves * (stands + 0.5) / n + turned);
            }
        }
        tornLow.Set(2200);
        for (auto& l : jetLow)
            l.Set(1500);
        for (auto& l : tearing)
            l.Set(1300);
        for (const Cylinder& c : cylinders)
            if (std::none_of(walls.begin(), walls.end(), [&](const Wall& w) { return w.tube == c.exTube; }))
                walls.push_back({ c.exTube, 0, 0, {} });
        for (Wall& w : walls) // (each is another way from who hears it)
            w.loud = (1 + nature.walls * noise.Both()) / std::sqrt(double(walls.size()) / 4), w.late = size_t(noise.One() * nature.paths), w.low.Set(500);
        for (auto& l : mergeLow)
            l.Set(nature.mergeHz);
        for (Cylinder& c : cylinders)
            c.eddySlow.Set(nature.rushLow);
        Tear();
        Hold(b.idle, 0, 0);
        for (size_t i = 0; i < hot.size(); i++)
            Warm(int(i));
    }

    // A pocket of what didn't burn goes off in the exhaust: size 1 is a hard one (1.2 bar), for as many seconds, so many from now
    void Bang(double size, double seconds, double in = 0)
    {
        // (somewhere between the manifold and the first silencer)
        const double from = merges.empty() ? 0.3 : fromPort[size_t(merges[0])], to = from + b.front + 0.6 * b.middle, there = from + (to - from) * bangs.One();
        int best = hot[0];
        for (int t : hot)
            if (std::abs(Along(t) - there) < std::abs(Along(best) - there))
                best = t;
        for (Pocket& p : pockets)
            if (p.in < 0)
            {
                p = { best, -in, seconds, size * 1.2e5 };
                break;
            }
    }
    // Nothing turns or burns: only its pipes are left, for what is lit in them
    void Still() { still = true; }

    void Shift() { cut = 0.055 + 0.025 * noise.One(); }
    void Hold(double rpm, double throttle, double seconds)
    {
        omegaTo = std::max(rpm, 60.0) * kPi / 30, glide = seconds, gasTo = std::clamp(throttle, 0.0, 1.0);
        if (seconds <= 0)
            omega = omegaTo, gas = gasTo;
    }

    // Its heat, its boost and its wastegate settle this many times as fast (to learn what it sounds like without waiting for them)
    void Hurry(double times) { hurry = times; }

    Out Step()
    {
        at++;
        if (cut > 0)
            cut -= kStep;
        if (glide > kStep)
            omega += (omegaTo - omega) * kStep / glide, gas += (gasTo - gas) * std::min(1.0, kStep / glide), glide -= kStep;
        else
            omega = omegaTo, gas = gasTo, glide = 0;
        const double turn = omega * kStep * 180 / kPi, revs = Rpm() / b.top;
        // Return to the game's angle so the firing order never gains or loses a turn.
        const double extra = std::clamp(turn * twist - deflection * (55 * kStep), -0.05 * turn, 0.05 * turn);
        twist *= 1 - 90 * kStep;
        deflection += extra;
        angle += turn + extra;
        if (angle >= b.cycle)
            angle -= b.cycle;
        const double over = std::clamp((Rpm() / b.idle - 1.3) / 0.6, 0.0, 1.0); // (well over its idle)
        coasting += (std::clamp((0.07 - gas) / 0.05, 0.0, 1.0) * over - coasting) * kStep * 25;
        // how hot it runs, and how fast the turbo turns
        heatIn += (std::clamp(0.15 + 0.85 * std::pow(gas, 0.7) * (0.35 + 0.65 * revs), 0.0, 1.0) - heatIn) * kStep * 1.2 * hurry;
        if (b.turbo || b.blower)
        {
            const double there = std::clamp((revs - 0.6 * b.spools) / (0.55 * b.spools + 0.05), 0.0, 1.0);
            const double to = gas * there * there * (3 - 2 * there);
            spin += (to - spin) * kStep * (b.blower ? 25 : hurry * (to > spin ? 3.2 : 4.5));
        }
        if (warmed % 480 == 0)
            Tear();
        if (++warmed % 48 == 0 && !hot.empty())
            Warm(int(warmed / 48 % hot.size()));

        for (Tube& t : tubes)
            t.Arrive(at);

        strike *= 1 - kStep * 180;
        // The cylinders. (A closed valve sends the wave back)
        for (const Cylinder& c : cylinders)
            toStart[size_t(c.exTube)] = tubes[size_t(c.exTube)].atStart, toEnd[size_t(c.inTube)] = tubes[size_t(c.inTube)].atEnd;
        double exOut = 0, shakes = 0, blows[9]{};
        const double scale = b.rotary ? 720.0 / 1080 : 1, period = b.twoStroke ? 360 : 720;
        const bool mild = b.switchRpm > 0 && Rpm() < b.switchRpm;
        const double lift = mild ? b.mildCam : 1, shorter = mild ? 14 : 0;
        for (size_t i = 0; i < cylinders.size() && !still; i++)
        {
            Cylinder& c = cylinders[i];
            double a = angle - c.fires;
            if (a < 0)
                a += b.cycle;
            a *= scale;
            const double ph = a > period / 2 ? a - period : a;
            if (c.was < -80 && ph >= -80)
                Arm(c);
            const double before = c.was < 0 ? c.was + period : c.was;
            if (!b.rotary && !b.twoStroke)
            {
                if (before < b.inCloses - shorter && a >= b.inCloses - shorter)
                    tick += 0.8 + 0.5 * noise.Both();
                if (before < b.exCloses - shorter + c.late && a >= b.exCloses - shorter + c.late && before > 90)
                    tick += 0.6 + 0.4 * noise.Both();
            }
            c.was = ph;
            // squeezed, burnt, cooled by the walls
            const double V = Volume(a), P0 = c.P, r = (V - c.V) / V;
            c.P *= 1 - 1.33 * r + 0.5 * 1.33 * 0.33 * r * r;
            double heat = 0;
            if (c.burns && ph >= c.burnAt)
            {
                const double u = (ph - c.burnAt) / c.burnFor;
                double x = 1;
                if (u >= 1)
                {
                    // The strongest burns briefly shake the sheet metal.
                    if (c.heat > 0)
                        strike = std::max(strike, gas * std::clamp(c.drift - 0.75, 0.0, 1.75));
                    c.burns = false;
                }
                else
                    x = b.diesel ? 0.25 * std::min(1.0, u * 9) + 0.75 * (1 - std::exp(-4.6 * u * std::sqrt(u))) : 1 - std::exp(-6 * u * u * u);
                // A stronger burn gives the crank a little more speed. The next one may take it back.
                if (c.burnt < 0.5 && x >= 0.5 && c.heat > 0)
                    twist = std::clamp(twist + (0.005 + 0.007 * gas) * c.drift, -0.025, 0.025);
                heat = c.heat * std::max(0.0, x - c.burnt), c.burnt = std::max(c.burnt, x);
            }
            c.T = c.P * V / (c.m * kGas);
            heat -= 3300 * piston * (0.25 + c.P * 4e-7) * (0.4 + omega * 2.2e-3) * (c.T - 460) * kStep;
            c.P = std::max(3000.0, c.P + 0.33 * heat / V);
            // (the pistons' own weight, as they are thrown up and down: how fast that push changes, for each turn and twice a turn)
            const double turned = a * kPi / 180;
            shakes += -std::sin(turned) - 2 * crank / conRod * std::sin(2 * turned);
            const double jerk = c.P - P0;
            for (size_t m = 0; m < 9; m++)
                blows[m] += jerk * modes[m].shape[std::min<size_t>(i, 15)];
            c.V = V;
            // out. (The gas tears as it squeezes by the valve, on the side it comes out: a rush in time with the pulses, that all that follows is heard through)
            Tube& ex = tubes[size_t(c.exTube)];
            double into = 0;
            const double open = exArea * std::clamp(1 + nature.sags * c.sag, 0.5, 1.5) * c.lets * lift * Opening(a - c.late, b.exOpens + shorter, b.exCloses - shorter);
            if (open > 1e-9)
            {
                const double hotGas = std::clamp(0.82 * c.T, 420.0, 1500.0), kgs = Valve(c, V, ex.atStart + toStart[size_t(c.exTube)], hotGas, ex.Z, open, into);
                Move(c, kgs, 850, 0);
                exOut += into;
                double tears = c.eddy2.Run(c.eddy.Run(noise.Both()));
                tears -= c.eddySlow.Run(tears);
                into *= 1 + std::clamp((into > 0 ? 1.0 : 0.15) * nature.rush * eddies * tears * std::min(1.0, std::abs(into) / (300 * open)), -0.8, 0.8);
            }
            c.exFlow = into;
            toStart[size_t(c.exTube)] += ex.Z * into;
            // in
            Tube& in = tubes[size_t(c.inTube)];
            double up = 0;
            const double wide = inArea * lift * Opening(a, b.inOpens + shorter, b.inCloses - shorter);
            if (wide > 1e-9)
            {
                const double kgs = Valve(c, V, in.atEnd + toEnd[size_t(c.inTube)] + (b.twoStroke ? 25000 : 0), 318, in.Z, wide, up);
                if (kgs >= 0)
                    c.back += kgs * kStep * (1 - c.fresh / c.m), Move(c, kgs, 318, 1);
                else
                {
                    const double stale = std::min(c.back, -kgs * kStep);
                    c.back -= stale;
                    const double part = stale / std::max(1e-12, -kgs * kStep);
                    Move(c, kgs, 318 + 260 * part, 1 - part);
                }
            }
            toEnd[size_t(c.inTube)] += in.Z * up;
        }
        meanFlow += (exOut - meanFlow) * kStep * 9;

        // What stands in the way
        // (the air is held back by the last of a plate's way only: shut evenly, it would stop within 10 ms, and thump)
        opened = std::max(std::pow(gas, 1.8), opened * (1 - kStep / 0.03));
        for (size_t k = 0; k < throttles.size(); k++)
        {
            const double full = throttles.size() > 1 ? 0.30 * piston : kPi * b.ductWide * b.ductWide / 4 * 0.9;
            // (closed, it lets by what the engine idles on, and more of that the faster it turns)
            const double idles = (0.42 + nature.coast * 2.2 * over * std::clamp(Rpm() / b.top, 0.2, 1.0)) * b.litres * 1e-3 * b.idle / 120 * 1.18 / 200 / double(throttles.size());
            const double part = b.diesel ? 1 : std::min(1.0, idles / full + opened);
            hurdles[size_t(throttles[k])].Hole(full * part, 1.15, 0.8);
        }
        for (int c : compressors)
            hurdles[size_t(c)].packs = 1 + spin * b.boost, hurdles[size_t(c)].lift = 8 * kAir * (std::pow(1 + spin * b.boost, 0.125) - 1); // (as the waves have it: Valve)
        if (!turbines.empty())
        {
            double drop = 0;
            for (int t : turbines)
                drop += hurdles[size_t(t)].drop / double(turbines.size());
            turbineDrop += (drop - turbineDrop) * kStep * 14 * std::min(hurry, 4.0);
            // (the wastegate opens for what is over what the boost asks for)
            const double most = nature.turbine * (0.18 + 1.05 * b.boost * spin) * 1e5 / b.turbineOpen;
            waste = std::clamp(waste * (1 + (turbineDrop - most) / most * kStep * 6 * std::min(hurry, 4.0)), 0.35, 3.0);
            const double each = 0.42 * meanFull / (1 + b.boost * 0.35) / double(turbines.size()) * waste * b.turbineOpen;
            for (int t : turbines)
                hurdles[size_t(t)].square = nature.turbine * 0.75e5 * (0.3 + b.boost) / (each * each);
        }
        for (Hurdle& h : hurdles)
        {
            Tube &x = tubes[size_t(h.before)], &y = tubes[size_t(h.after)];
            h.Run(x.atEnd, x.Z, y.atStart, y.Z, toEnd[size_t(h.before)], toStart[size_t(h.after)]);
        }
        // (the stream tears behind the turbine and the catalyst: noise in the pipe, which the silencers have to deal with too)
        for (size_t k = 0; k < cats.size() + turbines.size(); k++)
        {
            const Hurdle& h = hurdles[size_t(k < cats.size() ? cats[k] : turbines[k - cats.size()])];
            const Tube& y = tubes[size_t(h.after)];
            const double u = std::abs(h.flow) / y.area, q = 0.5 * 0.45 * u * u;
            toStart[size_t(h.after)] += nature.turbulence * 0.16 * q * tearing[k % 8].Run(noise.Both()) * 3;
        }

        for (Meeting& m : meetings)
            m.Run(tubes, toStart, toEnd);
        for (Pocket& p : pockets)
            if (p.in >= 0)
            {
                if (p.at < 0)
                {
                    p.at += kStep;
                    continue;
                }
                const double u = p.at / p.lasts, push = 0.5 * p.bar * u * std::exp(1 - u) * (1 + 0.5 * bangs.Both());
                toStart[size_t(p.in)] += push, toEnd[size_t(p.in)] += push, p.at += kStep;
                if (u > 12)
                    p.in = -1;
            }
        // (and it tears where the pipes meet, in time with the pulses)
        for (size_t k = 0; k < merges.size(); k++)
        {
            const Tube& y = tubes[size_t(merges[k])];
            const double u = (toStart[size_t(merges[k])] - y.atStart) * y.Y / y.area;
            toStart[size_t(merges[k])] += nature.merge * 0.036 * u * u * mergeLow[k & 3].Run(noise.Both()) * 3;
        }

        Out out;
        // (some of what is in the pipes gets out through their walls, and through the boxes')
        for (Wall& w : walls)
        {
            const double p = tubes[size_t(w.tube)].atEnd;
            w.line[at % w.line.size()] = float(p - w.low.Run(p));
            out.manifold += nature.shell * 2e-5 * w.loud * w.line[(at + w.line.size() - w.late) % w.line.size()];
        }
        for (size_t i = 0; i < mouths.size(); i++)
        {
            Mouth& m = mouths[i];
            Tube& t = tubes[size_t(m.tube)];
            const double x = m.far_ ? t.atEnd : t.atStart;
            const double speed = std::abs(m.flow) / t.area, wide = 2 * t.Radius();
            // The jet: a noise that grows with the sixth power of its speed at a pipe's edge, and as high as it is fast and narrow
            Low &l = jetLow[i % 8], &l2 = jetLower[i % 8];
            if ((warmed + i * 5) % 48 == 0)
                l.Set(std::clamp(0.4 * speed / wide, 200.0, 7000.0)), l2.Set(std::clamp(0.9 * speed / wide, 400.0, 12000.0));
            double jet = l2.Run(l.Run(noise.Both()));
            jet -= jetHigh[i % 8].Run(jet);
            const double torn = nature.turbulence * 0.004 * 0.5 * (i < tips ? 0.6 : 1.2) * speed * speed * jet * 3;
            const double goes = m.Run(x + torn, t.Y);
            if (m.far_)
                toEnd[size_t(m.tube)] = goes;
            else
                toStart[size_t(m.tube)] = goes;
            const double v = speed / 100, away = beam2[i % 8].Run(beam[i % 8].Run(m.sent + nature.jet * 0.25 * (wide / 0.05) * v * v * v * jet * 3));
            if (i >= tips)
                out.intake += away * nature.intake;
            else if (tips == 1)
                out.left += away, out.right += away;
            else
                (i < tips / 2 ? out.left : out.right) += away;
        }
        for (size_t i = 0; i < tubes.size(); i++)
            tubes[i].Send(at, toStart[i], toEnd[i]);

        // The block: the burns' blows, each at its own cylinder, the pistons' weight and the valves' seats, through its ringing
        const double seat = tornLow.Run(tick * noise.Both()) * 0.45 * (0.15 + revs * revs);
        tick -= tick * kStep * 2600;
        const double thrown = b.rotary ? 0 : 950 * bore * bore * bore * crank * omega * omega / (2 * piston) * omega * kStep * shakes; // (as a pressure on a piston)
        double ring = 0;
        for (size_t i = 0; i < 9; i++)
        {
            Mode& m = modes[i];
            const double y = m.a1 * m.z1 + m.a2 * m.z2 + 1.0e-4 * (blows[i] + nature.shake * thrown) + seat;
            m.z2 = m.z1, m.z1 = y, ring += m.g * y;
        }
        out.block = nature.block * ring;
        return out;
    }
};
}
