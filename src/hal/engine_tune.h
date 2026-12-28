#pragma once
// Tuning parts on the simulated engine (engine_synth.cpp): what each does to the sound, on Firing Order's own description of
// the engine, which then works out the rest. Include after firing-order.cpp.
#include <algorithm>

namespace hal
{
// The stages fitted, 0 as sold: exhaust to 3, turbo kit to 5, NA tune to 3, supercharger 0 or 1, and how many of the
// computer, port polish and balancing. In one number: a digit each, the exhaust's last.
struct EngineParts
{
    int exhaust = 0, turbo = 0, na = 0, blower = 0, extras = 0;
    explicit EngineParts(int n) : exhaust(std::min(n % 10, 3)), turbo(std::min(n / 10 % 10, 5)), na(std::min(n / 100 % 10, 3)), blower(n / 1000 % 10 ? 1 : 0), extras(std::min(n / 10000 % 10, 3)) {}
};

// ... and how much louder it is than GT4's own engine of that car, in dB
inline float TuneEngine(EngineSpec& s, const EngineParts& p)
{
    const double open = p.exhaust / 3.0, big = p.turbo / 5.0, cam = p.na / 3.0;
    if (p.exhaust)
    {
        // Silencers are the wide chambers between two pipes, lined to eat the high notes. A sports one is narrower and less
        // lined; with a racing exhaust there is hardly one left, and the pipes take less off the sound's edge.
        double narrow = 1;
        for (const PipeSpec& q : s.exhaust)
            narrow = std::min(narrow, q.dia);
        for (PipeSpec& q : s.exhaust)
        {
            const bool silencer = q.dia > narrow * 1.4;
            if (silencer)
                q.dia += (narrow * 1.15 - q.dia) * 0.85 * open;
            q.lossHz = std::max(q.lossHz, std::min(q.lossHz * (1 + (silencer ? 2.2 : 0.8) * open), 14000.0));
            q.gain += (0.985 - std::min(q.gain, 0.985)) * 0.6 * open;
        }
        s.steep = std::max(s.steep, std::min(s.steep * (1 + 0.45 * open), 1.6));
        s.crackle = std::max(s.crackle, std::min(s.crackle + 0.4 * open, 1.0));
        s.exNoise *= 1 + 0.2 * open;
        s.bare = std::max(s.bare, 0.5 * open);
        s.deep *= 1 + 0.5 * open; // (a wider tailpipe: the bite is not to cost the growl)
        s.catalyst *= 1 - open;
    }
    if (p.turbo)
    {
        if (s.blown == Blown::None) // a kit on an engine sold without
            s.blown = Blown::Turbo, s.boostBar = 0.7, s.spool = 0.9, s.whistle = 0.9, s.bov = Valve::BlowOff;
        // A bigger turbo blows more, later, and is heard: the rush, and from stage 3 the flutter of a wheel that size as the
        // throttle shuts
        s.boostBar *= 1 + 0.5 * big;
        s.spool *= 1 + 0.45 * big;
        s.whistle *= 1 + 0.7 * big;
        s.turboHiss *= 1 + 0.4 * big;
        if (p.turbo >= 3)
            s.bov = Valve::Flutter;
        s.steep = std::max(s.steep, std::min(s.steep * (1 + 0.12 * big), 1.6));
        s.crackle = std::max(s.crackle, std::min(s.crackle + 0.15 * big, 1.0));
    }
    if (p.na)
    {
        // Wilder cams (the valves of both sides open together for longer: a lumpy idle), bigger ports, throttles that are heard
        if (s.kind == Kind::FourStroke)
            s.evc += 14 * cam, s.ivo -= 14 * cam, s.burnVar *= 1 + 0.8 * cam;
        s.breath *= 1 + 0.12 * cam;
        s.inLevel *= 1 + 0.6 * cam;
        s.steep = std::max(s.steep, std::min(s.steep * (1 + 0.12 * cam), 1.6));
        s.crackle = std::max(s.crackle, std::min(s.crackle + 0.15 * cam, 1.0));
    }
    if (p.blower && s.blown == Blown::None)
        s.blown = Blown::Roots, s.boostBar = 0.55, s.whistle = 0.7, s.inLevel *= 1.2;
    s.crackle = std::max(s.crackle, std::min(s.crackle + 0.05 * p.extras, 1.0));
    return float(-0.6 * open + 0.3 * big + 0.4 * cam + 0.4 * p.blower); // (GT4's own, which this goes on, is louder with them already)
}
}
