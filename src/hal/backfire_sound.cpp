// Z-tune's backfire sounds (docs/BACKFIRE.md): made here, none recorded. GT4 has two bangs for every car, played at one pitch
// and level; these differ by the kind of backfire, and no two of a kind are the same. src/game/runtime/backfire.c asks for one
// for each hit of the flames, with the level and side GT4 gives the car's exhaust.
//
// A bang: a pressure front of a millisecond or two, a few more just behind it as the rest of the charge goes, and noise in
// five bands, each with its level and its own time to die, the high ones first. The levels and times go by measurements of real
// ones (rotary and turbo six: even from 300 Hz to 12 kHz as it starts, 10 dB down after about 0.13 s). Then a thump for the
// big engines, the pipe's ring, and the ground's echo.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

#include "hal/backfire.h"
#include "hal/game_abi.h"
#include "hal/spu2.h"
#include "hal/vspec_features.h"
#include "host/log.h"


namespace
{
constexpr int kRate = 48000, kKinds = 10, kTakes = 10; // (kinds: backfire.c's, the last the small faint lick)
constexpr float kPi = 3.14159265f;

struct Recipe
{
    float band[5];  // dB: 120-300, 300-800, 800-2k, 2-5k, 5-12k
    float die[5];   // s to 1/e
    float thump, thumpHz, thumpDie; // dB, Hz, s
    float front;    // the first front's share
    int after;      // how many more just behind it
    float spread;   // within this many seconds
    float ring, ringHz; // the pipe's: share, Hz
    float drive;    // how hard it is pushed (the loud ones flatten)
    float level;    // against the others
    float room = 0; // the bigger ones': how much of the street is heard after them
};
constexpr Recipe kRecipes[kKinds] = {
    // pop: a light, dry tap
    { { -12, -4, -1, -4, -9 }, { .030f, .026f, .020f, .013f, .009f }, -14, 150, .030f, .9f, 1, .008f, .25f, 420, 1.2f, .50f },
    // crackle (the Z-tune 350Z's): sharp and thin, quick to go
    { { -12, -3, 0, -2, -5 }, { .034f, .030f, .024f, .017f, .012f }, -14, 140, .035f, 1.0f, 2, .012f, .22f, 460, 1.8f, .62f },
    // fireball: a soft-edged whump
    { { -2, 0, -4, -9, -14 }, { .052f, .045f, .030f, .019f, .012f }, -4, 95, .055f, .6f, 3, .025f, .20f, 260, 1.6f, .57f, .13f },
    // spear: a big engine's deep bark
    { { 0, 0, -4, -8, -12 }, { .058f, .048f, .032f, .020f, .013f }, 0, 78, .065f, .8f, 2, .020f, .35f, 190, 2.0f, .64f, .15f },
    // anti-lag: a hard bang, like a shot
    { { -7, -1, 0, -1, -3 }, { .050f, .045f, .038f, .028f, .020f }, -7, 120, .045f, 1.3f, 2, .008f, .20f, 380, 2.8f, .69f, .12f },
    // rotary: a loud bright crack that hangs on
    { { -4, 0, -2, -3, -5 }, { .050f, .052f, .044f, .030f, .021f }, -8, 110, .045f, 1.2f, 3, .024f, .28f, 330, 2.3f, .71f, .14f },
    // flash: the great one of a turbo race car
    { { 0, 0, -2, -4, -6 }, { .062f, .055f, .040f, .026f, .017f }, 1, 70, .075f, 1.1f, 4, .028f, .20f, 240, 2.8f, .75f, .17f },
    // blue: a race engine's tight snap
    { { -14, -4, 0, 0, -3 }, { .030f, .030f, .026f, .020f, .014f }, -16, 160, .030f, 1.2f, 1, .006f, .35f, 620, 2.0f, .72f },
    // six: a fat bang, the middle ringing on
    { { -7, 0, -1, -4, -6 }, { .046f, .058f, .040f, .021f, .013f }, -7, 105, .050f, 1.1f, 3, .020f, .32f, 410, 2.0f, .68f, .14f },
    // lick: a muffled tick
    { { -8, -2, -4, -10, -17 }, { .026f, .024f, .017f, .010f, .007f }, -16, 170, .025f, .5f, 1, .010f, .25f, 380, 1.0f, .30f },
};

struct Filter // a biquad band-pass
{
    float b0, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    Filter(float hz, float q)
    {
        const float w = 2 * kPi * hz / kRate, al = std::sin(w) / (2 * q), a0 = 1 + al;
        b0 = al / a0, b2 = -b0, a1 = -2 * std::cos(w) / a0, a2 = (1 - al) / a0;
    }
    float operator()(float x)
    {
        const float y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1, x1 = x, y2 = y1, y1 = y;
        return y;
    }
};

std::vector<int16_t> Make(const Recipe& r, unsigned seed)
{
    std::mt19937 rng(seed);
    const auto rnd = [&](float a, float b) { return a + (b - a) * float(rng() >> 8) / float(1 << 24); };
    const auto db = [](float v) { return std::pow(10.0f, v / 20); };
    const int n = int(kRate * (r.room > 0 ? 1.1f : 0.55f));
    std::vector<float> out(n);
    // when the charge goes: the first front, then the rest
    std::vector<std::pair<float, float>> goes{ { 0.0f, 1.0f } };
    for (int i = 0; i < r.after; i++)
        goes.push_back({ rnd(0.15f, 1) * r.spread, rnd(0.25f, 0.75f) });
    static const float kHz[5] = { 190, 490, 1260, 3160, 7700 };
    for (int b = 0; b < 5; b++)
    {
        Filter one(kHz[b] * rnd(0.88f, 1.14f), 0.9f), two(kHz[b] * rnd(0.8f, 1.25f), 0.9f);
        // equal noise power in each band before the recipe's level
        const float gain = db(r.band[b] + rnd(-1.5f, 1.5f)) * std::sqrt(7700 / kHz[b]) * 0.9f, die = r.die[b] * rnd(0.85f, 1.2f);
        for (int i = 0; i < n; i++)
        {
            const float t = float(i) / kRate;
            float e = 0;
            for (const auto& g : goes)
                if (t >= g.first)
                    e += g.second * std::exp(-(t - g.first) / die) * std::min(1.0f, (t - g.first) / 0.0006f);
            const float x = rnd(-1, 1);
            out[i] += (one(x) + 0.6f * two(x)) * e * gain;
        }
    }
    // the fronts: up at once, down through nothing and back (a blast's shape)
    for (const auto& g : goes)
    {
        const float w = rnd(0.0007f, 0.0013f), s = rnd(0, 1) < 0.8f ? 1.0f : -1.0f;
        for (int i = int(g.first * kRate), k = 0; k < int(w * 7 * kRate) && i < n; i++, k++)
        {
            const float t = float(k) / kRate / w;
            out[i] += s * g.second * r.front * 0.8f * (1 - t) * std::exp(-t);
        }
    }
    // the thump: falls in pitch as it dies
    const float hz = r.thumpHz * rnd(0.88f, 1.14f), low = db(r.thump) * 0.75f;
    float phase = 0;
    for (int i = 0; i < n; i++)
    {
        const float t = float(i) / kRate;
        phase += 2 * kPi * hz * (1 + 0.9f * std::exp(-t / 0.018f)) / kRate;
        out[i] += low * std::sin(phase) * std::exp(-t / r.thumpDie) * std::min(1.0f, t / 0.0015f);
    }
    // the pipe
    Filter p1(r.ringHz * rnd(0.9f, 1.12f), 7), p2(r.ringHz * rnd(2.0f, 2.3f), 8);
    for (int i = 0; i < n; i++)
    {
        const float x = out[i];
        out[i] = x + r.ring * 2.2f * (p1(x) + 0.6f * p2(x));
    }
    // pushed, then the ground and a wall, each duller than the bang
    for (float& v : out)
        v = std::tanh(v * r.drive);
    std::vector<float> dry = out;
    for (int k = 0; k < 3; k++)
    {
        const int late = int(rnd(0.007f, 0.016f) * float(1 << k) * kRate);
        const float g = 0.30f / float(k + 1);
        float lp = 0;
        for (int i = late; i < n; i++)
            lp += 0.28f * (dry[i - late] - lp), out[i] += g * lp;
    }
    if (r.room > 0) // a short soft tail: four combs that lose their highs, then two all-passes to smear them
    {
        static const int kComb[4] = { 1693, 1999, 2281, 2609 }, kPass[2] = { 613, 211 };
        std::vector<float> wet(n, 0.0f);
        for (const int d : kComb)
        {
            std::vector<float> line(d, 0.0f);
            const float back = std::pow(10.0f, -3.0f * float(d) / kRate / 0.75f); // (gone in 0.75 s)
            float lp = 0;
            for (int i = 0, k = 0; i < n; i++, k = (k + 1) % d)
            {
                const float y = line[k];
                lp += 0.35f * (y - lp), line[k] = dry[i] + back * lp, wet[i] += 0.5f * y;
            }
        }
        for (const int d : kPass)
        {
            std::vector<float> line(d, 0.0f);
            for (int i = 0, k = 0; i < n; i++, k = (k + 1) % d)
            {
                const float y = line[k] - 0.6f * wet[i];
                line[k] = wet[i] + 0.6f * y, wet[i] = y;
            }
        }
        for (int i = 0; i < n; i++)
            out[i] += r.room * wet[i];
    }
    float peak = 1e-6f, dc = 0, last = 0;
    for (float& v : out) // no rumble below 30 Hz
    {
        const float x = v;
        dc = x - last + 0.996f * dc, last = x, v = dc;
        peak = std::max(peak, std::abs(v));
    }
    std::vector<int16_t> s(n);
    for (int i = 0; i < n; i++)
        s[i] = int16_t(out[i] / peak * 32000 * std::min(1.0f, float(n - i) / (0.06f * kRate)));
    return s;
}

std::vector<int16_t> g_takes[kKinds][kTakes];
std::atomic<bool> g_ready{ false };

struct Shot
{
    const std::vector<int16_t>* take = nullptr;
    float at = 0, step = 1, left = 0, right = 0, dull = 1, lp = 0;
};
constexpr int kShots = 56;
Shot g_shots[kShots];
std::mutex g_m;
std::atomic<int> g_mode{ -1 };

void Pull(int16_t* out, uint32_t frames) // the mixer's (spu2.cpp)
{
    static std::vector<float> sum;
    sum.assign(size_t(frames) * 2, 0.0f);
    {
        std::lock_guard lock(g_m);
        for (Shot& s : g_shots)
        {
            if (!s.take)
                continue;
            const auto& t = *s.take;
            for (uint32_t i = 0; i < frames; i++)
            {
                const uint32_t k = uint32_t(s.at);
                if (k + 1 >= t.size())
                {
                    s.take = nullptr;
                    break;
                }
                const float f = s.at - float(k), v = float(t[k]) * (1 - f) + float(t[k + 1]) * f;
                s.lp += s.dull * (v - s.lp);
                sum[i * 2] += s.lp * s.left, sum[i * 2 + 1] += s.lp * s.right;
                s.at += s.step;
            }
        }
    }
    for (size_t i = 0; i < sum.size(); i++)
        out[i] = int16_t(std::clamp(sum[i], -32000.0f, 32000.0f));
}
}

void hal::BackfireSoundPrepare()
{
    static std::once_flag once;
    std::call_once(once, [] {
        std::thread([] {
            const auto t0 = std::chrono::steady_clock::now();
            for (int k = 0; k < kKinds; k++)
                for (int i = 0; i < kTakes; i++)
                    g_takes[k][i] = Make(kRecipes[k], unsigned(k * 100 + i + 1));
            g_ready = true;
            spu2::SetShots(Pull);
            Log("backfire: sounds made, %.0f ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            if (const char* path = getenv("GT4_BACKFIRE_WAV")) // a test: every sound, one after another
                if (FILE* f = fopen(path, "wb"))
                {
                    for (const auto& kind : g_takes)
                        for (const auto& t : kind)
                            fwrite(t.data(), 2, t.size(), f);
                    fclose(f);
                }
        }).detach();
    });
}

// 0: GT4's own, one bang a backfire. 1: GT4's bangs, one a flash. 2: the new ones. (1 is for comparing, by the debug panel.)
int hal::BackfireSoundMode()
{
    int m = g_mode;
    if (m < 0)
    {
        const char* e = getenv("GT4_BACKFIRE_SOUND");
        g_mode = m = e ? std::clamp(atoi(e), 0, 2) : hal::VspecFeature("backfire_sounds") ? 2 : 0;
    }
    return m;
}
void hal::BackfireSoundSetMode(int mode) { g_mode = mode; }
extern "C" int GT4_GAME_ABI gt4_backfire_sound_mode() { return hal::BackfireSoundMode(); }

// one bang: left and right in 1/10000, the pitch in 1/1000; near: how loud GT4 hears the exhaust, 1/10000 (the far ones are dull)
extern "C" void GT4_GAME_ABI gt4_backfire_shot(int kind, unsigned seed, int left, int right, int pitch, int near)
{
    if (!g_ready || kind < 0 || kind >= kKinds)
        return;
    std::lock_guard lock(g_m);
    Shot* to = nullptr;
    for (Shot& s : g_shots)
        if (!s.take)
        {
            to = &s;
            break;
        }
    if (!to) // the quietest gives way
    {
        to = std::min_element(std::begin(g_shots), std::end(g_shots), [](const Shot& a, const Shot& b) { return a.left + a.right < b.left + b.right; });
        if (to->left + to->right > float(left + right) / 10000)
            return;
    }
    const float level = kRecipes[kind].level * 0.75f / 10000; // (0.75: over the engine as real ones are, short of drowning it)
    to->take = &g_takes[kind][seed % kTakes];
    to->at = 0, to->lp = 0, to->step = float(pitch) / 1000;
    to->left = float(left) * level, to->right = float(right) * level;
    to->dull = std::clamp(0.12f + float(near) / 10000 * 2.2f, 0.12f, 1.0f);
}
