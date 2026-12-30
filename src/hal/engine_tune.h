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
    double open = 1, steep = 1.5; // a race car's (RaceExhaust): how far its exhaust is opened, and the most edge it may have
    explicit EngineParts(int n) : exhaust(std::min(n % 10, 3)), turbo(std::min(n / 10 % 10, 5)), na(std::min(n / 100 % 10, 3)), blower(n / 1000 % 10 ? 1 : 0), extras(std::min(n / 10000 % 10, 3)) {}
};

// A car as sold is silenced, and Firing Order's engines are not: its VQ35 is "straight-piped". Its pulses come sharp, with 10 to
// 20 dB too much over 1 kHz, which is hard on the ear however quiet it is played. This gives an engine its silencer, its
// lined pipes and its air box, by a recording of a 350Z with its own exhaust. 1: all of it; a tuned exhaust has
// less, but not by much: with half of it gone nearly every car had 5 dB more than as sold where the ear is keenest.
// (fitted: an engine whose tuned exhausts have a sheet of their own, engine_shape.h)
inline double Silenced(const EngineParts& p, bool fitted)
{
    constexpr double kLeft[2][4] = { { 1, 0.9, 0.78, 0.66 }, { 1, 0.75, 0.45, 0.25 } };
    return kLeft[fitted][p.exhaust];
}
// A race car's own exhaust, after what a tuned one has: left as open as it is built, it cracks at every pulse, 11 to 14 dB over its
// loudness where a race GT-R's six (which has a sheet of its own) is 7. engine: Firing Order's (EngineChoice). Returns how much
// of the silencer it has.
inline double RaceExhaust(EngineParts& p, int engine, bool bare)
{
    if (bare) // (an open exhaust to begin with: the four-rotor's is the brightest of all)
        return p.exhaust = 0, engine == 24 ? 0.6 : 0.75;
    p.exhaust = 3;
    if (engine == 8)
        return Silenced(p, true);
    // (pipes of uneven lengths, and turbos, take the edge off already: with more of it these go dull)
    const bool uneven = engine == 1 || engine == 11 || engine == 22 || engine > 100;
    p.open = uneven ? 0.5 : 0.4, p.steep = uneven ? 0.9 : 0.75;
    return uneven ? 0.8 : 0.9;
}
// A tuner's road car has an open exhaust, whatever is fitted to it
inline void TunersExhaust(EngineParts& p) { p.exhaust = 3; }
inline void SilenceEngine(EngineSpec& s, double much)
{
    if (much <= 0)
        return;
    double narrow = 1;
    bool has = false;
    for (const PipeSpec& q : s.exhaust)
        narrow = std::min(narrow, q.dia);
    for (const PipeSpec& q : s.exhaust)
        has = has || q.dia > narrow * 1.8;
    if (!has && much > 0.5)
    {
        PipeSpec tail = s.exhaust.back();
        s.exhaust.push_back({ 0.5, std::max(0.17, narrow * 2.6), 2200, 0.93 });
        tail.len = 0.4, tail.dia = std::min(tail.dia, 0.07), s.exhaust.push_back(tail);
    }
    for (PipeSpec& q : s.exhaust)
        q.lossHz += (std::min(q.lossHz, 6000.0) - q.lossHz) * much;
    s.steep *= 1 - 0.5 * much, s.crackle *= 1 - 0.7 * much, s.burnVar *= 1 - 0.3 * much;
    s.exNoise *= 1 - 0.4 * much, s.inLevel *= 1 - 0.45 * much, s.mechLevel *= 1 - 0.4 * much;
    s.bare *= 1 - much, s.deep *= 1 + 0.6 * much, s.airHz += (std::min(s.airHz, 8500.0) - s.airHz) * much;
}

// A turbo as the factory fits it. Firing Order's engines with one are tuned cars': an open filter or trumpets, and a valve that lets go
// into the air. This one draws through a filter box and a silenced pipe, and little of its wheel is heard. Its valve: hal::kFactory
inline void FactoryTurbo(EngineSpec& s)
{
    // The wheel at full boost rang through the mix at 2.06 and 4.13 kHz.
    // Firing Order multiplies the rush by BOTH factors: keep most of the air as the tones fall.
    s.whistle *= 0.14;
    s.turboHiss *= 2.0;
    s.intakeHiss *= 0.5, s.inLevel *= 0.6;
}

// ... and how much louder it is than as sold, in dB
inline float TuneEngine(EngineSpec& s, const EngineParts& p)
{
    // Pipes of very different lengths throw some pulses together and leave others on their own, and those open up into cracks
    // as hard as shots: the more they differ, the less edge the exhaust may have (a muscle V8's, a boxer four's). With few
    // cylinders there is nothing between them either, and more of the silencer stays.
    double least = 9, most = 0;
    for (const CylSpec& c : s.cyl)
        least = std::min(least, c.headerLen), most = std::max(most, c.headerLen);
    const double uneven = s.cyl.size() > 1 ? std::clamp((most / least - 1.1) / 0.6, 0.0, 1.0) : 0;
    const double open = p.open * p.exhaust / 3.0 * (s.kind == Kind::FourStroke && s.cyl.size() <= 4 ? 1 - 0.6 * uneven : 1), big = p.turbo / 5.0, cam = p.na / 3.0;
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
    if (p.exhaust && s.kind == Kind::FourStroke)
        s.steep = std::min(s.steep, p.steep - 0.75 * uneven * std::min(p.open, 1.0));
    return float(1.2 * p.exhaust / 3.0 + 0.3 * big + 0.3 * cam + 0.3 * p.blower);
}
}
