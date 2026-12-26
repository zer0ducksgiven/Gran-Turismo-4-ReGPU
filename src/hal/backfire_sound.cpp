// Z-tune's backfire sounds (docs/BACKFIRE.md): made here, none recorded. GT4 has two bangs for every car, played at one pitch
// and level; these differ by the kind of backfire, and no two of a kind are the same. src/game/runtime/backfire.c asks for one
// for each hit of the flames, with the level and side GT4 gives the car's exhaust.
//
// A bang: a pressure front of a millisecond or two, a few more just behind it as the rest of the charge goes, and noise in
// five bands, each with its level and its own time to die, the high ones first. The levels and times go by measurements of real
// ones (rotary and turbo six: even from 300 Hz to 12 kHz as it starts, 10 dB down after about 0.13 s). Then a thump for the
// big engines, the pipe's ring, and the ground's echo.
#define NOMINMAX
#include <windows.h>
#undef near
#undef far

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
#include "hal/kernel.h"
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
    float room;     // how much of the echo is heard: the bigger the bang, the more
};
constexpr Recipe kRecipes[kKinds] = {
    // pop: a light, dry tap
    { { -12, -4, -1, -4, -9 }, { .030f, .026f, .020f, .013f, .009f }, -14, 150, .030f, .9f, 1, .008f, .25f, 420, 1.2f, .68f, .12f },
    // crackle (the Z-tune 350Z's): sharp and thin, quick to go
    { { -12, -3, 0, -2, -5 }, { .034f, .030f, .024f, .017f, .012f }, -14, 140, .035f, 1.0f, 2, .012f, .22f, 460, 1.8f, .82f, .17f },
    // fireball: a soft-edged whump
    { { -2, 0, -4, -9, -14 }, { .052f, .045f, .030f, .019f, .012f }, -4, 95, .055f, .6f, 3, .025f, .20f, 260, 1.6f, .57f, .30f },
    // spear: a big engine's deep bark
    { { 0, 0, -4, -8, -12 }, { .058f, .048f, .032f, .020f, .013f }, 0, 78, .065f, .8f, 2, .020f, .35f, 190, 2.0f, .64f, .35f },
    // anti-lag: a hard bang, like a shot
    { { -7, -1, 0, -1, -3 }, { .050f, .045f, .038f, .028f, .020f }, -7, 120, .045f, 1.3f, 2, .008f, .20f, 380, 2.8f, .69f, .26f },
    // rotary: a loud bright crack that hangs on
    { { -4, 0, -2, -3, -5 }, { .050f, .052f, .044f, .030f, .021f }, -8, 110, .045f, 1.2f, 3, .024f, .28f, 330, 2.3f, .71f, .32f },
    // flash: the great one of a turbo race car
    { { 0, 0, -2, -4, -6 }, { .062f, .055f, .040f, .026f, .017f }, 1, 70, .075f, 1.1f, 4, .028f, .20f, 240, 2.8f, .75f, .36f },
    // blue: a race engine's tight snap
    { { -14, -4, 0, 0, -3 }, { .030f, .030f, .026f, .020f, .014f }, -16, 160, .030f, 1.2f, 1, .006f, .35f, 620, 2.0f, .84f, .20f },
    // six: a fat bang, the middle ringing on
    { { -7, 0, -1, -4, -6 }, { .046f, .058f, .040f, .021f, .013f }, -7, 105, .050f, 1.1f, 3, .020f, .32f, 410, 2.0f, .68f, .32f },
    // lick: a muffled tick
    { { -8, -2, -4, -10, -17 }, { .026f, .024f, .017f, .010f, .007f }, -16, 170, .025f, .5f, 1, .010f, .25f, 380, 1.0f, .43f, .07f },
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

// A bang's way through the open: heard back off what stands around, later, duller and wider each time, over a long
// dark roll. dry: the bang; two sides that differ, so that it is all round and not where the car is.
std::vector<float> Echo(const std::vector<float>& dry, float share, std::mt19937& rng)
{
    const auto rnd = [&](float a, float b) { return a + (b - a) * float(rng() >> 8) / float(1 << 24); };
    const float gone = std::min(3.0f, 1.0f + 6.5f * share); // s: a small one's is short
    const int n = int(kRate * std::min(2.8f, 0.4f + gone)), m = int(dry.size());
    std::vector<float> both(size_t(n) * 2, 0.0f);
    static const float kAt[5] = { 0.085f, 0.170f, 0.290f, 0.450f, 0.680f }, kLoud[5] = { 0.50f, 0.42f, 0.32f, 0.21f, 0.12f },
                       kDull[5] = { 0.34f, 0.25f, 0.18f, 0.13f, 0.09f };
    static const int kComb[2][6] = { { 2473, 2917, 3331, 3767, 4273, 4801 }, { 2591, 3037, 3463, 3907, 4397, 4943 } };
    static const int kPass[2][3] = { { 1051, 557, 241 }, { 1117, 509, 271 } };
    for (int side = 0; side < 2; side++)
    {
        std::vector<float> wet(n, 0.0f), roll(n, 0.0f);
        for (int k = 0; k < 5; k++)
        {
            const int late = int(kAt[k] * rnd(0.86f, 1.16f) * kRate);
            const float g = kLoud[k] * rnd(0.75f, 1.2f);
            float a = 0, b = 0;
            for (int i = 0; i < m && late + i < n; i++)
                a += kDull[k] * (dry[i] - a), b += kDull[k] * (a - b), wet[late + i] += g * (a + b);
        }
        const int first = int(0.055f * kRate);
        for (const int d : kComb[side])
        {
            std::vector<float> line(d, 0.0f);
            const float back = std::pow(10.0f, -3.0f * float(d) / kRate / gone); // (the highs go long before)
            float lp = 0;
            for (int i = first, k = 0; i < n; i++, k = (k + 1) % d)
            {
                const float y = line[k];
                lp += 0.22f * (y - lp), line[k] = (i - first < m ? dry[i - first] : 0) + back * lp, roll[i] += 0.26f * y;
            }
        }
        for (int i = 0; i < n; i++)
            wet[i] += roll[i];
        for (const int d : kPass[side]) // smeared: a hillside, not a wall
        {
            std::vector<float> line(d, 0.0f);
            for (int i = 0, k = 0; i < n; i++, k = (k + 1) % d)
            {
                const float y = line[k] - 0.55f * wet[i];
                line[k] = wet[i] + 0.55f * y, wet[i] = y;
            }
        }
        float dc = 0, last = 0;
        for (int i = 0; i < n; i++) // without the lowest, which would only boom
        {
            dc = wet[i] - last + 0.988f * dc, last = wet[i];
            both[size_t(i) * 2 + side] = share * dc * std::min(1.0f, float(n - i) / (0.4f * kRate));
        }
    }
    return both;
}

struct Take { std::vector<int16_t> dry, echo; }; // (the echo in stereo)
Take Make(const Recipe& r, unsigned seed, bool echoes)
{
    std::mt19937 rng(seed);
    const auto rnd = [&](float a, float b) { return a + (b - a) * float(rng() >> 8) / float(1 << 24); };
    const auto db = [](float v) { return std::pow(10.0f, v / 20); };
    const int n = int(kRate * 0.55f);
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
    std::vector<float> echo;
    if (echoes)
        echo = Echo(dry, r.room, rng);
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
    Take take;
    take.dry = std::move(s);
    for (const float v : echo)
        take.echo.push_back(int16_t(std::clamp(v / peak * 32000, -32000.0f, 32000.0f)));
    return take;
}

constexpr int kEchoes = 4; // (enough: no one tells an echo's takes apart)
Take g_takes[kKinds][kTakes];
std::atomic<bool> g_ready{ false };

struct Shot
{
    const Take *take = nullptr, *far = nullptr;
    float at = 0, step = 1, left = 0, right = 0, dull = 1, lp = 0, wide = 0;
    float Now() const { return (left + right) * std::exp(-at / (0.35f * kRate)); } // how much it is still worth
};
constexpr int kShots = 80;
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
            const auto &t = s.take->dry, &e = s.far->echo;
            for (uint32_t i = 0; i < frames; i++)
            {
                const uint32_t k = uint32_t(s.at);
                const bool dry = k + 1 < t.size(), echo = size_t(k) * 2 + 3 < e.size();
                if (!dry && !echo)
                {
                    s.take = nullptr;
                    break;
                }
                const float f = s.at - float(k);
                if (dry)
                {
                    s.lp += s.dull * (float(t[k]) * (1 - f) + float(t[k + 1]) * f - s.lp);
                    sum[i * 2] += s.lp * s.left, sum[i * 2 + 1] += s.lp * s.right;
                }
                if (echo)
                    for (int c = 0; c < 2; c++)
                        sum[i * 2 + c] += (float(e[k * 2 + c]) * (1 - f) + float(e[k * 2 + 2 + c]) * f) * s.wide;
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
            hal::BackgroundThread();
            const auto t0 = std::chrono::steady_clock::now();
            for (int k = 0; k < kKinds; k++)
                for (int i = 0; i < kTakes; i++)
                    g_takes[k][i] = Make(kRecipes[k], unsigned(k * 100 + i + 1), i < kEchoes);
            g_ready = true;
            spu2::SetShots(Pull);
            Log("backfire: sounds made, %.0f ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            char path[MAX_PATH]; // a test: every sound, one after another
            const DWORD len = GetEnvironmentVariableA("GT4_BACKFIRE_WAV", path, sizeof path);
            const HANDLE f = len && len < sizeof path ? CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr) : INVALID_HANDLE_VALUE;
            if (f != INVALID_HANDLE_VALUE)
            {
                DWORD done;
                for (const auto& kind : g_takes)
                    for (const auto& t : kind)
                        for (const auto* part : { &t.dry, &t.echo })
                            WriteFile(f, part->data(), DWORD(part->size() * 2), &done, nullptr);
                CloseHandle(f);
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
        char text[8];
        const DWORD n = GetEnvironmentVariableA("GT4_BACKFIRE_SOUND", text, sizeof text);
        const char* e = n && n < sizeof text ? text : nullptr;
        g_mode = m = e ? std::clamp(atoi(e), 0, 2) : hal::VspecFeature("backfire_sounds") ? 2 : 0;
    }
    return m;
}
void hal::BackfireSoundSetMode(int mode) { g_mode = mode; }
extern "C" int GT4_GAME_ABI gt4_backfire_sound_mode() { return hal::BackfireSoundMode(); }

// one bang. what: its kind, and above the low byte its size in 1/1000 (1000: a full one). left and right in 1/10000, the pitch in 1/1000; near: how loud GT4 hears the exhaust, 1/10000 (the far ones are dull)
extern "C" void GT4_GAME_ABI gt4_backfire_shot(int what, unsigned seed, int left, int right, int pitch, int near)
{
    const int kind = what & 255;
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
        to = std::min_element(std::begin(g_shots), std::end(g_shots), [](const Shot& a, const Shot& b) { return a.Now() < b.Now(); });
        if (to->Now() > float(left + right) * kRecipes[kind].level * 0.75f / 10000)
            return;
    }
    const float level = kRecipes[kind].level * 0.75f / 10000; // (0.75: over the engine as real ones are, short of drowning it)
    to->take = &g_takes[kind][seed % kTakes], to->far = &g_takes[kind][seed / kTakes % kEchoes];
    to->at = 0, to->lp = 0, to->step = float(pitch) / 1000;
    to->left = float(left) * level, to->right = float(right) * level;
    // the echo is all round: as loud on both sides, and a far car's falls away less than its bang
    to->wide = std::sqrt((to->left * to->left + to->right * to->right) / 2) * std::clamp(1.5f - float(near) / 10000 * 1.5f, 1.0f, 1.5f);
    to->wide *= std::clamp((float(what >> 8) / 1000 - 0.5f) / 0.6f, 0.25f, 1.25f); // more of it the bigger this one is
    to->dull = std::clamp(0.12f + float(near) / 10000 * 2.2f, 0.12f, 1.0f);
}
