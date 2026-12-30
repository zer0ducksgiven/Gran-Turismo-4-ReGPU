#pragma once
// A turbo's valve: the blow-off and the flutters, made ahead of time and without an engine (engine_extras.h plays them over the
// simulated one, engine_flutter.cpp in the garage).
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace hal
{
enum Flutter { kSoft = 2, kDeep, kPigeon, kRapid, kChirp, kFalling, kFactory };
constexpr int kVariations = 6; // of each flutter: no two lifts sound the same

// The air let go as the throttle shuts. Firing Order's is a hiss chopped hard 27 times a second, and sounds like a turbo that
// has let go. These go by recordings of road cars': the levels by third octaves from 500 Hz, and how they swell and fade.
// A blow-off is one long soft rush. A flutter is puffs, soft at both ends and never quite apart. The soft one is all air; the deep
// one (Skylines' RB engines) has a note in it that slides down from 750 to 400 Hz; the pigeon's is that note and little else, at 8
// a second, with a roll in its throat; the rapid one chatters at 22 a second; the chirp is an RB25's, crisp puffs that each have
// a note of their own, a step below the last, from 700 to 330 Hz; the falling one is a long slide down over a second and a half. A factory's valve lets go back into the intake, under the bonnet: a short dull puff,
// gone in a quarter of a second.
constexpr int kBands = 14;
struct Puffs
{
    float rate, slows;    // a second, and how many fewer a second later
    float rise, low;      // the part of a puff that swells; what is left between two
    float fade, length;   // seconds
    float bright;         // dB an octave over 1 kHz, on top of the kind's levels
    float from, to, slide; // the note, in Hz, and the seconds it takes to fall most of the way; 0 none
    float note, roll;     // it to the air; the throat's roll
    float held = 0;       // each puff keeps to a note, this uneven, as are their times
    float late = 0;       // seconds of hiss before the note is all there
};
inline Puffs PuffsOf(int kind, int variation)
{
    static constexpr Puffs kSofts[] = {
        { 13.5f, 3.0f, 0.34f, 0.24f, 0.50f, 1.00f, 0, 0, 0, 1, 0, 0 },
        { 10.5f, 1.2f, 0.36f, 0.24f, 0.70f, 1.20f, 1.0f, 0, 0, 1, 0, 0 },      // (longer, airier)
        { 12.5f, 2.0f, 0.34f, 0.20f, 0.26f, 0.65f, -0.5f, 0, 0, 1, 0, 0 },     // (three puffs and gone)
        { 15.5f, 5.0f, 0.36f, 0.28f, 0.45f, 0.95f, 0.5f, 0, 0, 1, 0, 0 } };    // (quick, and slowing down)
    static constexpr Puffs kDeeps[] = {
        { 13.5f, 3.0f, 0.34f, 0.24f, 0.50f, 1.00f, 0, 740, 390, 0.40f, 0.8f, 0 },
        { 6.8f, 1.2f, 0.38f, 0.17f, 0.65f, 1.25f, 0, 500, 400, 0.60f, 0.8f, 0 }, // (slow chugs)
        { 11.0f, 0, 0.34f, 0.30f, 0.60f, 1.10f, 0, 700, 640, 0.80f, 1.0f, 0 },  // (its note stays up)
        { 12.0f, 2.5f, 0.34f, 0.22f, 0.30f, 0.70f, 0, 660, 420, 0.30f, 0.8f, 0 } };
    static constexpr Puffs kPigeons[] = {
        { 8.8f, 1.6f, 0.42f, 0.16f, 0.65f, 1.15f, 0, 720, 440, 0.40f, 1.5f, 0.28f },
        { 9.8f, 2.2f, 0.42f, 0.16f, 0.45f, 0.90f, 0, 760, 500, 0.35f, 1.5f, 0.28f },
        { 7.4f, 0.8f, 0.44f, 0.15f, 0.80f, 1.35f, 0, 620, 410, 0.50f, 1.5f, 0.32f } };
    static constexpr Puffs kRapids[] = {
        { 22.5f, 2.0f, 0.42f, 0.34f, 0.55f, 1.05f, 0, 480, 430, 0.50f, 0.5f, 0 },
        { 20.0f, 4.0f, 0.42f, 0.32f, 0.65f, 1.15f, 0, 520, 410, 0.50f, 0.5f, 0 },
        { 24.0f, 5.0f, 0.44f, 0.36f, 0.34f, 0.75f, 0.5f, 470, 430, 0.40f, 0.4f, 0 } };
    static constexpr Puffs kChirps[] = {
        { 13.0f, 0, 0.42f, 0.27f, 0.85f, 1.35f, 0, 725, 230, 0.95f, 1.9f, 0, 0.025f },
        { 12.6f, 0.4f, 0.42f, 0.27f, 0.45f, 0.72f, 0, 580, 300, 0.60f, 1.7f, 0, 0.03f },       // (lifted early: short, and lower)
        { 13.4f, 0.6f, 0.42f, 0.25f, 0.60f, 1.05f, 0.5f, 680, 300, 0.60f, 1.8f, 0, 0.03f },
        { 13.0f, 0, 0.40f, 0.27f, 0.70f, 1.20f, 0, 760, 270, 0.75f, 1.6f, 0, 0.035f, 0.12f } }; // (out of a hiss)
    static constexpr Puffs kFallings[] = {
        { 11.8f, 2.6f, 0.40f, 0.26f, 0.85f, 1.45f, 0, 740, 290, 0.95f, 1.6f, 0 },
        { 11.0f, 2.2f, 0.40f, 0.26f, 0.65f, 1.15f, 0, 610, 330, 0.70f, 1.5f, 0 },
        { 12.4f, 3.2f, 0.40f, 0.28f, 0.75f, 1.30f, 0, 690, 340, 0.60f, 1.6f, 0 } };
    switch (kind)
    {
    case kDeep: return kDeeps[variation % 4];
    case kPigeon: return kPigeons[variation % 3];
    case kRapid: return kRapids[variation % 3];
    case kChirp: return kChirps[variation % 4];
    case kFalling: return kFallings[variation % 3];
    default: return kSofts[variation % 4];
    }
}
inline std::vector<float> Air(int kind, int variation, std::minstd_rand& rng)
{
    const bool factory = kind == kFactory, flutter = kind >= kSoft && !factory;
    static constexpr float kHz[kBands] = { 560, 720, 900, 1140, 1440, 1790, 2240, 2830, 3580, 4470, 5700, 7200, 8900, 11400 };
    static constexpr float kPuff[kBands] = { -3, 0, 0, 0, 0, 0, -2, -6, -8, -11, -14, -17, -20, -26 };
    static constexpr float kLow[kBands] = { 0, 0, -4, -5, -6, -7, -9, -11, -12, -14, -17, -20, -23, -29 };
    static constexpr float kCoo[kBands] = { -3, -3, -8, -13, -17, -21, -25, -29, -33, -36, -40, -44, -48, -54 };
    static constexpr float kPatter[kBands] = { 0, 0, -3, -3, -4, -7, -11, -14, -15, -17, -20, -23, -26, -32 };
    static constexpr float kCrisp[kBands] = { -3, -2, -1, -1, -2, -4, -5, -7, -8, -9, -10, -12, -15, -21 };
    static constexpr float kFall[kBands] = { 0, -1, -7, -10, -11, -12, -13, -13, -14, -17, -21, -25, -29, -35 };
    static constexpr float kRush[kBands] = { -4, -2, -2, -1, 0, 0, 0, 0, 1, 0, -4, -7, -9, -13 };
    static constexpr float kBox[kBands] = { 0, 0, -1, -2, -4, -6, -9, -13, -17, -21, -26, -31, -36, -42 };
    static constexpr const float* kLevels[] = { kRush, kRush, kPuff, kLow, kCoo, kPatter, kCrisp, kFall, kBox };
    const auto rnd = [&](float a, float b) { return a + (b - a) * float(rng() % 10000) / 9999; };
    const float* const levels = kLevels[kind];
    const Puffs puffs = PuffsOf(kind, variation);
    const float quicker = rnd(0.95f, 1.05f), higher = rnd(0.96f, 1.04f);
    const int n = int(48000 * (flutter ? puffs.length : factory ? 0.4f : 0.95f));
    std::vector<float> swell(size_t(n), 0.0f), out(size_t(n), 0.0f), held(puffs.held > 0 ? size_t(n) : 0, 0.0f); // (held: its note, to the first)
    if (flutter)
    {
        double at = 0;
        for (int k = 0; at < n; k++)
        {
            const float t = float(at) / 48000, uneven = puffs.held > 0 ? 0.10f : 0.06f, every = 48000 / (quicker * std::min(puffs.rate - puffs.slows * t, puffs.slows < 0 ? 15.5f : 99.0f)) * rnd(1 - uneven, 1 + uneven), rise = every * puffs.rise;
            const float top = std::exp(-t / puffs.fade) * rnd(0.88f, 1.0f), low = puffs.low;
            const float own = held.empty() ? 0 : (puffs.to + (puffs.from - puffs.to) * std::exp(-t / puffs.slide)) * rnd(1 - puffs.held, 1 + puffs.held);
            for (int i = 0; i < int(every) && int(at) + i < n; i++)
            {
                const float x = float(i) < rise ? 0.5f - 0.5f * std::cos(3.14159f * float(i) / rise) : 0.5f + 0.5f * std::cos(3.14159f * (float(i) - rise) / (every - rise));
                swell[size_t(at) + size_t(i)] = top * (low * (k || float(i) > rise ? 1.0f : float(i) / rise) + (1 - low) * x);
                if (own > 0)
                    held[size_t(at) + size_t(i)] = own * (1.03f - 0.08f * float(i) / every); // (sagging a little as it goes)
            }
            at += int(every);
        }
        for (int i = 0; i < 2400; i++) // (the end of the last one)
            swell[size_t(n - 1 - i)] *= float(i) / 2400;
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
        const float level = std::pow(10.0f, (levels[b] + (flutter ? puffs.bright * std::log2(kHz[b] / 1000) : 0)) / 20) / std::sqrt(kHz[b]);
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
    if (flutter && puffs.note > 0)
    {
        // The note. A pure one would ring like metal: this one wavers, and is as much breath as tone
        double air = 0, note = 0;
        for (const float x : out)
            air += x * x;
        std::vector<float> tone(size_t(n), 0.0f);
        float phase = 0, drift = 0, breath = 0, slow = 0, step = held.empty() ? 0 : held[0];
        for (int i = 0; i < n; i++)
        {
            const float t = float(i) / 48000, s = swell[size_t(i)];
            drift += (rnd(-1, 1) - drift) * 0.004f, breath += (rnd(-1, 1) - breath) * 0.02f, slow += (s - slow) * 0.002f;
            if (!held.empty())
                step += (held[size_t(i)] - step) * 0.004f;
            const float hz = step > 0 ? higher * step * (1 + 0.6f * drift) : higher * (puffs.to + (puffs.from - puffs.to) * std::exp(-t / puffs.slide)) * (0.95f + 0.1f * slow * std::exp(t / std::max(puffs.fade, 0.65f))) * (1 + 0.5f * drift);
            phase += 6.28318f * hz / 48000;
            if (phase > 6.28318f)
                phase -= 6.28318f;
            const float roll = 1 - puffs.roll * (0.5f + 0.5f * std::sin(6.28318f * 27 * t));
            const float x = (std::sin(phase) + (held.empty() ? 0.2f : 0.38f) * std::sin(2 * phase) + 0.06f * std::sin(3 * phase)) * s * roll * (1 + 3.0f * breath) * std::min(1.0f, puffs.late > 0 ? t / puffs.late : 1.0f);
            tone[size_t(i)] = x, note += x * x;
        }
        const float k = float(std::sqrt(air / (note + 1e-12))) * puffs.note;
        for (int i = 0; i < n; i++)
            out[size_t(i)] += k * tone[size_t(i)];
    }
    return out;
}
// A flutter begins with a rush too: how much of one
inline float RushOf(int kind) { return kind == 1 ? 0.65f : kind == kPigeon || kind == kFalling ? 0.3f : 0.5f; }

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
