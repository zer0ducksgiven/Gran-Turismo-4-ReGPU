// Z-tune's Auction (docs/AUCTION.md): the room's sounds, made here, none recorded. A murmur of people that swells with each
// bid and dies away, and the gavel's knock when a car is sold.
//
// The murmur: twenty voices, each a buzz at its own pitch through three resonances that move from vowel to vowel a syllable at a
// time, in phrases with pauses between, so no word is ever said; all heard through a hall. Twelve seconds, its end faded into
// its start. The gavel: a click, the wood's own notes, each dying away faster the higher it is, the block's thump, the hall.
#define NOMINMAX
#include <windows.h>
#undef near
#undef far

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

#include "hal/auction_sound.h"
#include "hal/spu2.h"
#include "host/log.h"

namespace
{
constexpr int kRate = 48000, kLoop = 12 * kRate, kFade = kRate; // (the loop's end over its start)
constexpr float kPi = 3.14159265f;

std::vector<int16_t> g_murmur, g_gavel; // stereo
std::atomic<bool> g_ready{ false };
std::mutex g_m;
size_t g_at = 0, g_knock = SIZE_MAX;
float g_level = 0, g_target = 0; // the murmur's loudness, and what it is rising to
bool g_hush = false;

// the hall: heard from both sides, each its own. wet over dry
void Hall(std::vector<float>& both, float share, float seconds)
{
    static const int kComb[2][4] = { { 1687, 1933, 2251, 2503 }, { 1741, 1987, 2179, 2591 } }, kPass[2][2] = { { 563, 223 }, { 587, 211 } };
    const size_t n = both.size() / 2;
    std::vector<float> in(n), wet(n);
    for (size_t i = 0; i < n; i++)
        in[i] = (both[i * 2] + both[i * 2 + 1]) * 0.5f;
    for (int side = 0; side < 2; side++)
    {
        std::fill(wet.begin(), wet.end(), 0.0f);
        for (const int d : kComb[side])
        {
            std::vector<float> line(d, 0.0f);
            const float back = std::pow(10.0f, -3.0f * float(d) / kRate / seconds);
            float lp = 0;
            for (size_t i = 0, k = 0; i < n; i++, k = (k + 1) % size_t(d))
            {
                const float y = line[k];
                lp += 0.35f * (y - lp), line[k] = in[i] + back * lp, wet[i] += 0.25f * y;
            }
        }
        for (const int d : kPass[side])
        {
            std::vector<float> line(d, 0.0f);
            for (size_t i = 0, k = 0; i < n; i++, k = (k + 1) % size_t(d))
            {
                const float y = line[k] - 0.5f * wet[i];
                line[k] = wet[i] + 0.5f * y, wet[i] = y;
            }
        }
        for (size_t i = 0; i < n; i++)
            both[i * 2 + side] += share * wet[i];
    }
}

std::vector<int16_t> Finish(const std::vector<float>& both, size_t frames)
{
    float peak = 1e-6f;
    for (size_t i = 0; i < frames * 2; i++)
        peak = std::max(peak, std::abs(both[i]));
    std::vector<int16_t> out(frames * 2);
    for (size_t i = 0; i < out.size(); i++)
        out[i] = int16_t(both[i] / peak * 32000);
    return out;
}

std::vector<int16_t> Murmur()
{
    static const float kVowel[7][3] = { { 700, 1150, 2450 }, { 400, 1900, 2500 }, { 300, 2200, 2900 }, { 480, 880, 2400 }, { 330, 850, 2250 }, { 560, 1450, 2450 }, { 620, 1250, 2500 } };
    static const float kWide[3] = { 90, 120, 180 }, kLoud[3] = { 1.0f, 2.2f, 2.6f };
    std::mt19937 rng(41);
    const auto rnd = [&](float a, float b) { return a + (b - a) * float(rng() >> 8) / float(1 << 24); };
    const int n = kLoop + kFade;
    std::vector<float> both(size_t(n) * 2, 0.0f);
    for (int v = 0; v < 20; v++)
    {
        const bool high = v % 3 == 2;
        const float pitch = high ? rnd(170, 225) : rnd(92, 142), size = high ? 1.15f : rnd(0.94f, 1.04f);
        const float far = rnd(0.25f, 1.0f), side = rnd(0.15f, 0.85f), dull = 0.14f + 0.30f * far;
        float f[3] = { 500, 1400, 2450 }, to[3] = { 500, 1400, 2450 }, y1[3]{}, y2[3]{}, phase = rnd(0, 1), loud = 0, want = 0, tune = 1, lp = 0, hiss = 0;
        int left = int(rnd(0, 1.5f) * kRate), phrase = 0, dip = 0;
        float was = 0, base = 0;
        for (int i = 0; i < n; i++)
        {
            if (--left <= 0) // the next syllable, or a breath between phrases
            {
                if (phrase-- > 0)
                {
                    const float* vowel = kVowel[rng() % 7];
                    for (int k = 0; k < 3; k++)
                        to[k] = vowel[k] * size;
                    left = int(rnd(0.11f, 0.27f) * kRate), want = rnd(0.45f, 1.0f), tune = rnd(0.9f, 1.13f), dip = int(rnd(0.02f, 0.05f) * kRate);
                }
                else
                    left = int(rnd(0.3f, 1.6f) * kRate), want = 0, phrase = 4 + int(rng() % 10);
            }
            const bool closed = dip > 0 && dip-- > 0; // the consonant that starts it
            loud += ((closed ? want * 0.15f : want) - loud) * 0.0016f;
            if (loud < 1e-4f)
                continue;
            for (int k = 0; k < 3; k++)
                f[k] += (to[k] - f[k]) * 0.0007f;
            phase += pitch * tune * (1 + 0.012f * std::sin(float(i) * 0.00072f + float(v))) / kRate;
            phase -= std::floor(phase);
            const float noise = rnd(-1, 1);
            hiss += 0.6f * (noise - hiss);
            const float buzz = (phase < 0.6f ? 0.5f - 0.5f * std::cos(kPi * phase / 0.6f) : 0.5f + 0.5f * std::cos(kPi * (phase - 0.6f) / 0.04f) * (phase < 0.64f ? 1.0f : 0.0f) - (phase < 0.64f ? 0.0f : 0.5f)) - 0.38f;
            const float edge = (buzz - was) * 8; // (the throat's puffs as the ear gets them: their edges)
            was = buzz;
            const float in = edge * loud + (closed ? 0.10f : 0.02f) * (noise - hiss) * (loud + 0.1f * want);
            float sum = 0;
            for (int k = 0; k < 3; k++)
            {
                const float r = std::exp(-kPi * kWide[k] / kRate), c = 2 * r * std::cos(2 * kPi * f[k] / kRate);
                const float y = in * (1 - r) + c * y1[k] - r * r * y2[k];
                y2[k] = y1[k], y1[k] = y, sum += kLoud[k] * y;
            }
            base += 0.016f * (sum - base), sum -= base; // no rumble under the voices
            lp += dull * (sum - lp);
            both[size_t(i) * 2] += lp * (1 - side) * (0.35f + far), both[size_t(i) * 2 + 1] += lp * side * (0.35f + far);
        }
    }
    Hall(both, 1.3f, 1.1f);
    for (int i = 0; i < kFade * 2; i++)
    {
        const float t = float(i / 2) / kFade;
        both[i] = both[i] * std::sqrt(t) + both[size_t(kLoop) * 2 + i] * std::sqrt(1 - t);
    }
    return Finish(both, kLoop);
}

std::vector<int16_t> Gavel()
{
    static const float kNote[7][3] = { { 172, 0.90f, 0.055f }, { 418, 1.0f, 0.042f }, { 655, 0.55f, 0.034f }, { 1040, 0.75f, 0.024f }, { 1710, 0.42f, 0.015f }, { 2640, 0.26f, 0.010f }, { 4150, 0.14f, 0.006f } };
    std::mt19937 rng(7);
    const int n = int(1.7f * kRate);
    std::vector<float> both(size_t(n) * 2, 0.0f);
    const auto knock = [&](float at, float loud) {
        float hold = 0;
        for (int i = int(at * kRate); i < n; i++)
        {
            const float t = float(i) / kRate - at;
            if (t > 0.6f)
                break;
            float s = 0;
            for (const auto& note : kNote)
                s += note[1] * std::exp(-t / note[2]) * std::sin(2 * kPi * note[0] * t);
            const float noise = float(rng() >> 8) / float(1 << 23) - 1;
            hold += 0.5f * (noise - hold);
            s += hold * 1.6f * std::exp(-t / 0.0022f);
            both[size_t(i) * 2] += loud * s, both[size_t(i) * 2 + 1] += loud * s;
        }
    };
    knock(0.0f, 1.0f), knock(0.19f, 0.32f); // (it bounces once on its block)
    Hall(both, 0.45f, 0.9f);
    for (int i = 0; i < n; i++)
        for (int c = 0; c < 2; c++)
            both[size_t(i) * 2 + c] *= std::min(1.0f, float(n - i) / (0.3f * kRate));
    return Finish(both, size_t(n));
}

void Pull(int16_t* out, uint32_t frames) // the mixer's (spu2.cpp)
{
    std::lock_guard lock(g_m);
    for (uint32_t i = 0; i < frames; i++)
    {
        g_level += (g_target - g_level) * (g_target > g_level ? 1.0f / (0.25f * kRate) : g_hush ? 1.0f / (0.35f * kRate) : 1.0f / (0.6f * kRate));
        g_target *= g_hush ? 0.0f : 1.0f - 1.0f / (2.6f * kRate); // it dies away by itself
        float l = 0, r = 0;
        if (g_level > 0.0005f)
        {
            l = float(g_murmur[g_at * 2]) * g_level, r = float(g_murmur[g_at * 2 + 1]) * g_level;
            g_at = (g_at + 1) % (g_murmur.size() / 2);
        }
        if (g_knock < g_gavel.size() / 2)
            l += float(g_gavel[g_knock * 2]) * 0.55f, r += float(g_gavel[g_knock * 2 + 1]) * 0.55f, g_knock++;
        out[i * 2] = int16_t(std::clamp(l, -32000.0f, 32000.0f)), out[i * 2 + 1] = int16_t(std::clamp(r, -32000.0f, 32000.0f));
    }
}
}

void hal::AuctionSoundPrepare()
{
    static std::once_flag once;
    std::call_once(once, [] {
        std::thread([] {
            const auto t0 = std::chrono::steady_clock::now();
            g_murmur = Murmur(), g_gavel = Gavel();
            g_ready = true;
            spu2::SetPageSounds(Pull);
            Log("auction: the room's sounds made, %.0f ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            char path[MAX_PATH]; // a test: both, one after the other
            const DWORD len = GetEnvironmentVariableA("GT4_AUCTION_WAV", path, sizeof path);
            const HANDLE f = len && len < sizeof path ? CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr) : INVALID_HANDLE_VALUE;
            if (f != INVALID_HANDLE_VALUE)
            {
                DWORD done;
                WriteFile(f, g_murmur.data(), DWORD(g_murmur.size() * 2), &done, nullptr), WriteFile(f, g_gavel.data(), DWORD(g_gavel.size() * 2), &done, nullptr);
                CloseHandle(f);
            }
        }).detach();
    });
}

void hal::AuctionSoundPlay(AuctionSound what)
{
    if (!g_ready)
        return;
    std::lock_guard lock(g_m);
    if (what == kAuctionSold)
        g_knock = 0, g_hush = true;
    else
        g_hush = false, g_target = what == kAuctionStir ? 0.42f : 0.28f;
}
