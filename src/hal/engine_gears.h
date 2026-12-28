#pragma once
// The whine of a race car's gearbox: gears cut straight, which meet a whole tooth at a time, where a road car's are slanted and
// slide into each other. Two notes, each with its overtones, by the recording of a BMW M3 GTR on the Nordschleife with the
// engine's own notes taken out: the pair of gears in use, which turns with the engine and jumps at a change, and the final
// drive's, which rises with the road speed. Off the throttle they only fall by 3 to 10 dB, while the engine falls more.
#include <algorithm>
#include <cmath>
#include <random>
#include <string_view>

namespace hal
{
// How much of it a race car has (1: the M3 GTR's); 0: none, a road car
inline float GearWhine(std::string_view car, bool race)
{
    if (!race && !car.starts_with("formula_")) // (GT4 does not call its Formula car a race car)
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

class Gears
{
    static constexpr int kMesh = 6, kFinal = 4;
    float much = 0, top = 8000, perMetre = 0, orders[8]{};
    double turn[2]{}; // where in a tooth each pair is
    float hz[2]{}, level[2]{}, drift[2]{}, wow[2]{}, hold = 0;
    int gear = 0;
    std::minstd_rand rng{ 5 };

    float Rnd(float a, float b) { return a + (b - a) * float(rng() % 10000) / 9999; }

public:
    // seed: what tells one car's teeth from another's
    void Set(float howMuch, int redline, unsigned seed)
    {
        // The note of each gear, in turns of the engine: the M3's two are 8.1 and 7.33. Engines that rev higher are geared down first
        static constexpr float kOrders[8] = { 6.6f, 6.2f, 7.1f, 7.7f, 8.1f, 7.33f, 8.6f, 7.9f };
        const auto some = [&](float most) { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return 1 + most * (float(seed % 2001) / 1000 - 1); };
        much = howMuch, top = float(std::max(redline, 1000)), seed |= 1;
        const float scale = std::clamp(std::pow(7800 / top, 0.8f), 0.5f, 1.25f) * some(0.1f);
        for (int i = 0; i < 8; i++)
            orders[i] = kOrders[i] * scale * some(0.04f);
        perMetre = 9.3f * some(0.1f); // (teeth a metre: the final drive's note is 560 Hz at 60 m/s, and its second 1120)
        gear = 0, hold = 0;
    }
    bool On() const { return much > 0; }
    // speed: m/s. Adds to out, a value a frame, 1: as loud as the engine under power
    void Run(float rpm, float speed, float gas, int inGear, float loud, float* out, int frames)
    {
        if (much <= 0)
            return;
        static constexpr float kMeshLevel[kMesh] = { 0.62f, 0.55f, 0.42f, 0.17f, 0.15f, 0.09f }, kFinalLevel[kFinal] = { 0.25f, 0.40f, 0.22f, 0.10f };
        const float dt = float(frames) / 48000;
        if (inGear != gear)
            gear = inGear, hold = 0.045f; // (nothing is driven while it changes)
        hold -= dt;
        speed = std::abs(speed);
        const float rolling = std::clamp(speed / 14, 0.0f, 1.0f), revs = std::clamp(rpm / top, 0.0f, 1.1f);
        // (teeth sing under load, either way: most under power, less on the overrun)
        const float load = hold > 0 ? 0.12f : 0.45f + 0.55f * gas;
        const float want[2] = { much * load * rolling * (0.25f + 0.75f * revs), much * (0.35f + 0.65f * gas) * rolling * std::clamp(speed / 55, 0.15f, 1.15f) };
        const float to[2] = { rpm / 60 * orders[std::clamp(gear, 0, 7)], speed * perMetre };
        float hzWas[2], levelWas[2];
        for (int k = 0; k < 2; k++)
        {
            hzWas[k] = hz[k], levelWas[k] = level[k];
            // No tooth is quite like the next: it swells and fades by some dB, and is never quite one pitch
            wow[k] += (Rnd(-1, 1) - wow[k]) * std::min(1.0f, dt * 22), drift[k] += (Rnd(-1, 1) - drift[k]) * std::min(1.0f, dt * 30);
            hz[k] = to[k] * (1 + 0.006f * drift[k]);
            level[k] += (want[k] * loud * std::exp(1.6f * wow[k]) - level[k]) * std::min(1.0f, dt / 0.012f);
            if (hzWas[k] <= 0 || std::abs(hz[k] - hzWas[k]) > 0.3f * hzWas[k])
                hzWas[k] = hz[k];
        }
        for (int i = 0; i < frames; i++)
        {
            const float t = float(i + 1) / float(frames);
            for (int k = 0; k < 2; k++)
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
                const int n = k ? kFinal : kMesh;
                for (int h = 0; h < n; h++)
                {
                    const float high = f * float(h + 1);
                    if (high > 16000)
                        break;
                    sum += float(now) * (k ? kFinalLevel : kMeshLevel)[h] / (1 + high * high * 1.5e-8f); // (the casing keeps the top in)
                    const double next = twice * now - before;
                    before = now, now = next;
                }
                out[i] += a * sum;
            }
        }
    }
};
}
