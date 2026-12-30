#pragma once
// The whine of a race car's gearbox: gears cut straight, which meet a whole tooth at a time, where a road car's are slanted and
// slide into each other. By two minutes of a BMW M3 GTR on the Nordschleife, with the engine's own notes taken out:
// - two notes, 7 to 11, of the shafts after the gears. They go with the road speed alone, 9.4 turns of the engine in third,
//   11.5, 13.7 and 16.5 in sixth, so that they climb on through every change of gear, from 600 Hz to over 2000;
// - the pair of gears in use, which turns with the engine: 15, 16, 17, 23 and 24 teeth, higher for each gear.
// It is 12 dB under all else in second and 5 in sixth. On the brakes, down through the gears, it is still there: 5 dB less of
// all there is to hear, and brighter, as the lower shaft's second tone hardly falls (4 to 5 dB) while the others lose up to 10.
#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <string_view>

namespace hal
{
// How much of it a race car has (1: the M3 GTR's); 0: none, a road car
inline float GearWhine(std::string_view car, bool race)
{
    if (car.starts_with("formula_")) // (GT4 does not call it a race car; its engine is all high notes itself)
        return 0.6f;
    if (!race)
        return 0;
    const auto has = [&](const char* s) { return car.find(s) != std::string_view::npos; };
    if (has("_cup_") || has("etcc") || has("spoon") || has("gathers")) // (races for near enough road cars)
        return 0.5f;
    if (has("wrc") || has("rally") || has("pikes") || has("gpb")) // (three differentials, and little to keep it in)
        return 1.2f;
    if (has("chaparral") || has("corvette_z06_race") || has("gt40") || has("rsc_68") || has("_74") || has("_69"))
        return 0.7f;
    return 1;
}

// ... and a car's with the gearbox fitted: 0 as sold, 1 close, 2 super close, 3 full custom. The first ones' teeth are slanted, as in the car they
// come from, and next to nothing is heard of them; a full custom one is a race car's
inline float GearboxWhine(float sold, int box) { constexpr float kBoxes[4] = { 0, 0.10f, 0.22f, 0.75f }; return std::max(sold, kBoxes[std::clamp(box, 0, 3)]); }

class Gears
{
    static constexpr int kNotes = 3, kOver = 4;
    float much = 0, top = 8000, perMetre = 0, orders[8]{};
    double turn[kNotes]{}; // where in a tooth each is
    float hz[kNotes]{}, level[kNotes]{}, drift[kNotes]{}, wow[kNotes]{}, hold = 0, grown = 0.5f, first = 1;
    int gear = 0;
    std::minstd_rand rng{ 5 };

    float Rnd(float a, float b) { return a + (b - a) * float(rng() % 10000) / 9999; }

public:
    // seed: what tells one car's teeth from another's
    void Set(float howMuch, int redline, unsigned seed)
    {
        static constexpr float kOrders[8] = { 12.4f, 13.4f, 15.2f, 16.2f, 17.33f, 22.8f, 23.8f, 25.5f }; // (reverse, first, ...)
        const auto some = [&](float most) { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return 1 + most * (float(seed % 2001) / 1000 - 1); };
        much = howMuch, top = float(std::max(redline, 1000)), seed |= 1;
        const float scale = std::clamp(std::pow(7800 / top, 0.8f), 0.5f, 1.25f) * some(0.1f); // (an engine that revs higher is geared down first)
        for (int i = 0; i < 8; i++)
            orders[i] = kOrders[i] * scale * some(0.02f);
        perMetre = 29 * some(0.12f);
        gear = 0, hold = 0;
    }
    // ratios: the gearbox's own ("3.72,2.25,..."), and its final drive's. In a box of straight teeth the engine's shaft carries as many as the ratio leaves
    // of the pair's, 46 or so; the final drive's big wheel has about 40, and turns with the road wheels
    void Box(std::string_view ratios, double final_)
    {
        int i = 1;
        while (!ratios.empty() && i < 8)
        {
            const double r = std::atof(std::string(ratios.substr(0, ratios.find(','))).c_str());
            if (r > 0.2 && r < 9)
                orders[i++] = std::round((44 + float(i & 1) * 3) / float(1 + r)) * (r < 1 ? 0.97f : 1.0f);
            const size_t next = ratios.find(',');
            ratios = next == std::string_view::npos ? std::string_view() : ratios.substr(next + 1);
        }
        if (final_ > 1)
            perMetre = float(std::round(std::clamp(final_, 2.2, 6.5) * std::clamp(38 / final_, 7.0, 15.0)) / 1.95);
    }
    bool On() const { return much > 0; }
    // How far it has grown, 0.45 to 1: with the speed, and so with the gears; less for a car with less of it
    float Grown() const { return grown * std::min(much, 1.0f); }
    // speed: m/s. Adds to out, a value a frame, 1: as loud as the engine under power
    void Run(float rpm, float speed, float gas, int inGear, float loud, float* out, int frames)
    {
        if (much <= 0)
            return;
        // each note's own and its overtones
        static constexpr float kLevel[kNotes][kOver] = { { 0.62f, 0.50f, 0.30f, 0.08f }, { 0.42f, 0.11f, 0.07f, 0 }, { 0.32f, 0.09f, 0, 0 } };
        const float dt = float(frames) / 48000;
        if (inGear != gear)
            gear = inGear, hold = 0.045f; // (the engine drives nothing while it changes; the wheels still turn the shafts)
        hold -= dt;
        speed = std::abs(speed);
        const float rolling = std::clamp(speed / 10, 0.0f, 1.0f), fast = std::clamp(speed / 68, 0.0f, 1.0f);
        grown = 0.45f + 0.55f * fast;
        // (teeth sing under load: most under power, but the wheels turning the engine load them too)
        const float load = much * grown * rolling, over = 1 - std::clamp(gas, 0.0f, 1.0f);
        const float pulls[kNotes] = { 1 - 0.36f * over, 1 - 0.52f * over, hold > 0 ? 0.15f : 1 - 0.42f * over };
        const float firstWas = first; // (the lower shaft's own tone; the ones over it stay)
        first += (1 - 0.35f * over - first) * std::min(1.0f, dt / 0.012f);
        const float shaft = speed * perMetre, to[kNotes] = { shaft * 7 / 11, shaft, rpm / 60 * orders[std::clamp(gear, 0, 7)] };
        float hzWas[kNotes], levelWas[kNotes];
        for (int k = 0; k < kNotes; k++)
        {
            hzWas[k] = hz[k], levelWas[k] = level[k];
            // No tooth is quite like the next: it swells and fades by some dB, and is never quite one pitch
            wow[k] += (Rnd(-1, 1) - wow[k]) * std::min(1.0f, dt * 22), drift[k] += (Rnd(-1, 1) - drift[k]) * std::min(1.0f, dt * 30);
            hz[k] = to[k] * (1 + 0.015f * drift[k]);
            level[k] += (load * pulls[k] * loud * std::exp(3 * wow[k]) - level[k]) * std::min(1.0f, dt / 0.012f);
            if (hzWas[k] <= 0 || std::abs(hz[k] - hzWas[k]) > 0.3f * hzWas[k])
                hzWas[k] = hz[k];
        }
        for (int i = 0; i < frames; i++)
        {
            const float t = float(i + 1) / float(frames);
            for (int k = 0; k < kNotes; k++)
            {
                const float f = hzWas[k] + (hz[k] - hzWas[k]) * t, a = levelWas[k] + (level[k] - levelWas[k]) * t;
                turn[k] += f / 48000;
                turn[k] -= std::floor(turn[k]);
                if (a < 1e-5f)
                    continue;
                // sines of 1 to n times the angle, each from the two before it
                const double w = 6.283185307179586 * turn[k], twice = 2 * std::cos(w);
                double before = 0, now = std::sin(w);
                float sum = 0;
                for (int h = 0; h < kOver; h++)
                {
                    const float high = f * float(h + 1);
                    if (high > 16000)
                        break;
                    sum += float(now) * kLevel[k][h] * (k == 0 && h == 0 ? firstWas + (first - firstWas) * t : 1.0f) / (1 + high * high * 1.5e-8f); // (the casing keeps the top in)
                    const double next = twice * now - before;
                    before = now, now = next;
                }
                out[i] += a * sum;
            }
        }
    }
};
}
