#pragma once
// A turbo's valve: the blow-off and the flutters, made ahead of time and without an engine (engine_extras.h plays them over the
// simulated one, engine_flutter.cpp in the garage).
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace hal
{
enum Flutter { kSoft = 2, kDeep, kPigeon, kFactory };

// The air let go as the throttle shuts. Firing Order's is a hiss chopped hard 27 times a second, and sounds like a turbo that
// has let go. These go by recordings of road cars': the levels by third octaves from 500 Hz, and how they swell and fade.
// A blow-off is one long soft rush. A flutter is puffs, 13 a second and slowing, soft at both ends and never quite apart: the
// soft one is all air, the deep one (Skylines' RB engines) has a note in it that slides down from 750 to 400 Hz, and the
// pigeon's is that note and little else, at 8 a second, with a roll in its throat. A factory's valve lets go back into the intake,
// under the bonnet: a short dull puff, gone in a quarter of a second.
inline std::vector<float> Air(int kind, std::minstd_rand& rng)
{
    const bool factory = kind == kFactory, flutter = kind >= kSoft && !factory, pigeon = kind == kPigeon;
    constexpr int kBands = 14;
    static constexpr float kHz[kBands] = { 560, 720, 900, 1140, 1440, 1790, 2240, 2830, 3580, 4470, 5700, 7200, 8900, 11400 };
    static constexpr float kPuff[kBands] = { -3, 0, 0, 0, 0, 0, -2, -6, -8, -11, -14, -17, -20, -26 };
    static constexpr float kLow[kBands] = { 0, 0, -4, -5, -6, -7, -9, -11, -12, -14, -17, -20, -23, -29 };
    static constexpr float kCoo[kBands] = { -3, -3, -8, -13, -17, -21, -25, -29, -33, -36, -40, -44, -48, -54 };
    static constexpr float kRush[kBands] = { -4, -2, -2, -1, 0, 0, 0, 0, 1, 0, -4, -7, -9, -13 };
    static constexpr float kBox[kBands] = { 0, 0, -1, -2, -4, -6, -9, -13, -17, -21, -26, -31, -36, -42 };
    const auto rnd = [&](float a, float b) { return a + (b - a) * float(rng() % 10000) / 9999; };
    const float* const levels = factory ? kBox : kind == kDeep ? kLow : pigeon ? kCoo : flutter ? kPuff : kRush;
    const int n = int(48000 * (pigeon ? 1.15f : flutter ? 1.0f : factory ? 0.4f : 0.95f));
    std::vector<float> swell(size_t(n), 0.0f), out(size_t(n), 0.0f);
    if (flutter)
    {
        double at = 0;
        for (int k = 0; at < n; k++)
        {
            const float t = float(at) / 48000, every = 48000 / (pigeon ? 8.8f - 1.6f * t : 13.5f - 3.0f * t) * rnd(0.94f, 1.06f), rise = every * (pigeon ? 0.42f : 0.34f);
            const float top = std::exp(-t / (pigeon ? 0.65f : 0.5f)) * rnd(0.88f, 1.0f), low = pigeon ? 0.16f : 0.24f;
            for (int i = 0; i < int(every) && int(at) + i < n; i++)
            {
                const float x = float(i) < rise ? 0.5f - 0.5f * std::cos(3.14159f * float(i) / rise) : 0.5f + 0.5f * std::cos(3.14159f * (float(i) - rise) / (every - rise));
                swell[size_t(at) + size_t(i)] = top * (low * (k || float(i) > rise ? 1.0f : float(i) / rise) + (1 - low) * x);
            }
            at += int(every);
        }
    }
    else
        for (int i = 0; i < n; i++)
        {
            const float t = float(i) / 48000;
            swell[size_t(i)] = (t < 0.045f ? 0.5f - 0.5f * std::cos(3.14159f * t / 0.045f) : 1.0f) * std::exp(-std::max(0.0f, t - (factory ? 0.06f : 0.10f)) / (factory ? 0.06f : 0.30f));
        }
    for (int b = 0; b < kBands; b++)
    {
        const float w = 6.28318f * kHz[b] / 48000, al = std::sin(w) / (2 * 3.2f), a0 = 1 + al, b0 = al / a0, a1 = -2 * std::cos(w) / a0, a2 = (1 - al) / a0;
        const float level = std::pow(10.0f, levels[b] / 20) / std::sqrt(kHz[b]);
        const float sharp = flutter ? 1 + 0.05f * float(b) : 1; // (the highs of a puff go first)
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (int i = -4800; i < n; i++)
        {
            const float x = rnd(-1, 1) + rnd(-1, 1), y = b0 * (x - x2) - a1 * y1 - a2 * y2;
            x2 = x1, x1 = x, y2 = y1, y1 = y;
            if (i >= 0)
                out[size_t(i)] += y * level * std::pow(swell[size_t(i)], sharp);
        }
    }
    if (kind == kDeep || pigeon)
    {
        // The note. A pure one would ring like metal: this one wavers, and is as much breath as tone
        double air = 0, note = 0;
        for (const float x : out)
            air += x * x;
        std::vector<float> tone(size_t(n), 0.0f);
        const float from = pigeon ? 720.0f : 740.0f, to = pigeon ? 440.0f : 390.0f;
        float phase = 0, drift = 0, breath = 0, slow = 0;
        for (int i = 0; i < n; i++)
        {
            const float t = float(i) / 48000, s = swell[size_t(i)];
            drift += (rnd(-1, 1) - drift) * 0.004f, breath += (rnd(-1, 1) - breath) * 0.02f, slow += (s - slow) * 0.002f;
            const float hz = (to + (from - to) * std::exp(-t / 0.4f)) * (0.95f + 0.1f * slow * std::exp(t / 0.65f)) * (1 + 0.5f * drift);
            phase += 6.28318f * hz / 48000;
            if (phase > 6.28318f)
                phase -= 6.28318f;
            const float roll = pigeon ? 1 - 0.28f * (0.5f + 0.5f * std::sin(6.28318f * 27 * t)) : 1;
            const float x = (std::sin(phase) + 0.2f * std::sin(2 * phase) + 0.06f * std::sin(3 * phase)) * s * roll * (1 + 3.0f * breath);
            tone[size_t(i)] = x, note += x * x;
        }
        const float k = float(std::sqrt(air / (note + 1e-12))) * (pigeon ? 1.5f : 0.8f);
        for (int i = 0; i < n; i++)
            out[size_t(i)] += k * tone[size_t(i)];
    }
    return out;
}

// Without what is felt more than heard (a pop is mostly that), and to a loudness of 1 over its loudest part
inline void Level(std::vector<float>& s, int part, double hz)
{
    for (int pass = 0; pass < 2; pass++)
    {
        const float a = float(std::exp(-6.2832 * hz / 48000));
        float x1 = 0, y = 0;
        for (float& x : s)
            y = a * (y + x - x1), x1 = x, x = y;
    }
    double best = 0;
    for (size_t at = 0; at + size_t(part) <= s.size(); at += 240)
    {
        double p = 0;
        for (size_t i = at; i < at + size_t(part); i++)
            p += s[i] * s[i];
        best = std::max(best, p / part);
    }
    const float k = best > 1e-14 && std::isfinite(best) ? float(1 / std::sqrt(best)) : 0;
    for (size_t i = 0; i < s.size(); i++)
        s[i] = k ? s[i] * k * std::min(1.0f, float(s.size() - i) / 2400) : 0;
}
}
