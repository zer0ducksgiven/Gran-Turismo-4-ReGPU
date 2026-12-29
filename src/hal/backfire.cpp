// backfire.h: the flames' pictures, and which kind of backfire a car has.
//
// A sheet is 1024 x 1024: four fireballs and, below them, a glow, a flash and two puffs of smoke, in cells of 256; then eight
// jets of 512 x 128, the nozzle at the left (0-3 ragged tongues, 4-7 smooth spears). src/game/runtime/backfire.c has the
// same places. There is a sheet for each palette: warm, blue and lilac. Flames are added to the picture, so their colour is
// in RGB and black is nothing; smoke is blended by its alpha.
#include "hal/backfire.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>

#include "hal/game_abi.h"
#include "hal/kernel.h"
#include "host/log.h"

namespace
{
using hal::GsTexture;
constexpr int kSize = 1024;

float Hash(int x, int y, int seed)
{
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}
float Noise(float x, float y, int seed)
{
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = int(fx), iy = int(fy);
    float tx = x - fx, ty = y - fy;
    tx = tx * tx * (3 - 2 * tx), ty = ty * ty * (3 - 2 * ty);
    const float a = Hash(ix, iy, seed), b = Hash(ix + 1, iy, seed), c = Hash(ix, iy + 1, seed), d = Hash(ix + 1, iy + 1, seed);
    return (a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty;
}
float Fbm(float x, float y, int seed, int octaves = 5)
{
    float sum = 0, amp = 0.5f, all = 0;
    for (int i = 0; i < octaves; i++, amp *= 0.5f, x *= 2.03f, y *= 2.03f)
        sum += amp * Noise(x, y, seed + i * 17), all += amp;
    return sum / all;
}
float Smooth(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

struct Rgb { float r, g, b; };
// how hot (0..1) to colour, by palette
Rgb Ramp(int palette, float i)
{
    struct Stop { float at; Rgb c; };
    static const Stop kRamps[3][6] = {
        { { 0, { 0, 0, 0 } }, { 0.22f, { 0.42f, 0.07f, 0.005f } }, { 0.45f, { 0.95f, 0.32f, 0.03f } }, { 0.68f, { 1, 0.62f, 0.14f } }, { 0.88f, { 1, 0.88f, 0.48f } }, { 1, { 1, 0.98f, 0.86f } } },
        { { 0, { 0, 0, 0 } }, { 0.22f, { 0.03f, 0.05f, 0.34f } }, { 0.45f, { 0.12f, 0.22f, 0.86f } }, { 0.68f, { 0.38f, 0.56f, 1 } }, { 0.88f, { 0.78f, 0.88f, 1 } }, { 1, { 1, 1, 1 } } },
        { { 0, { 0, 0, 0 } }, { 0.22f, { 0.22f, 0.05f, 0.34f } }, { 0.45f, { 0.68f, 0.22f, 0.62f } }, { 0.68f, { 1, 0.52f, 0.62f } }, { 0.88f, { 1, 0.84f, 0.80f } }, { 1, { 1, 1, 0.98f } } },
    };
    const Stop* s = kRamps[palette];
    i = std::clamp(i, 0.0f, 1.0f);
    int k = 0;
    while (k < 4 && i > s[k + 1].at)
        k++;
    const float t = (i - s[k].at) / (s[k + 1].at - s[k].at);
    const Rgb &a = s[k].c, &b = s[k + 1].c;
    return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t };
}
uint32_t Byte(float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); }

// x, y in -1..1
float Fireball(float x, float y, int seed)
{
    const float wx = Fbm(x * 1.7f + 5, y * 1.7f, seed) - 0.5f, wy = Fbm(x * 1.7f, y * 1.7f + 9, seed + 50) - 0.5f;
    const float px = x + wx * 0.9f, py = y + wy * 0.9f, r = std::hypot(px, py);
    const float body = Smooth(0.86f, 0.12f, r), lick = Fbm(px * 3.4f, py * 3.4f, seed + 90);
    return body * (0.35f + 1.15f * lick) * Smooth(1.0f, 0.78f, std::hypot(x, y));
}
// u 0..1 from the nozzle, v -1..1 across
float Jet(float u, float v, int seed, bool spear)
{
    const float rough = spear ? 0.10f + 0.25f * u : 0.25f + 0.75f * u;
    const float n = Fbm(u * (spear ? 5.0f : 6.5f), v * 1.6f + 3, seed) - 0.5f;
    const float y = v + n * rough * 1.1f;
    const float w = spear ? 0.16f + 0.44f * std::sin(3.14159f * std::pow(u, 0.62f)) * (1 - 0.35f * u) : 0.20f + 0.62f * std::pow(std::sin(3.14159f * std::pow(u, 0.75f)), 0.8f);
    float i = Smooth(1.0f, 0.0f, std::fabs(y) / w) * (spear ? 1.25f : 0.55f + 1.05f * Fbm(u * 9, v * 3, seed + 31));
    if (spear) // (the shock diamonds of a hard jet)
        i *= 1 + 0.22f * std::cos(u * 34) * (1 - u);
    return i * Smooth(1.0f, spear ? 0.25f : 0.55f, u + (spear ? 0 : n * 0.35f)) * Smooth(0.0f, 0.03f, u) * Smooth(1.0f, 0.82f, std::fabs(v)) * Smooth(1.0f, 0.93f, u);
}

std::shared_ptr<GsTexture> Make(int palette)
{
    auto t = std::make_shared<GsTexture>();
    t->w = t->h = kSize;
    t->pixels.assign(size_t(kSize) * kSize, 0xFF000000u);
    const auto put = [&](int x, int y, float hot) {
        const Rgb c = Ramp(palette, hot);
        t->pixels[size_t(y) * kSize + x] = Byte(c.r) | Byte(c.g) << 8 | Byte(c.b) << 16 | 0xFF000000u;
    };
    for (int cell = 0; cell < 8; cell++)
        for (int j = 0; j < 256; j++)
            for (int i = 0; i < 256; i++)
            {
                const float x = (float(i) + 0.5f) / 128 - 1, y = (float(j) + 0.5f) / 128 - 1, r = std::hypot(x, y);
                const int px = cell % 4 * 256 + i, py = cell / 4 * 256 + j;
                if (cell < 4)
                    put(px, py, Fireball(x, y, 100 + cell * 211));
                else if (cell == 4) // the glow: one hue, so that it can be laid over anything faintly
                {
                    const float k = std::pow(std::max(0.0f, 1 - r), 2.2f);
                    const Rgb c = Ramp(palette, 0.6f);
                    t->pixels[size_t(py) * kSize + px] = Byte(c.r * k) | Byte(c.g * k) << 8 | Byte(c.b * k) << 16 | 0xFF000000u;
                }
                else if (cell == 5) // the flash: a hot middle with uneven rays
                {
                    const float a = std::atan2(y, x), ray = 0.45f + 0.75f * Noise(std::cos(a) * 4 + 9, std::sin(a) * 4 + 9, 7);
                    put(px, py, Smooth(ray, 0.0f, r) * 1.25f * Smooth(1.0f, 0.8f, r));
                }
                else // smoke
                {
                    const float d = r + (Fbm(x * 2.2f + 4, y * 2.2f + 4, 300 + cell) - 0.5f) * 0.9f;
                    const float k = Smooth(0.85f, 0.1f, d) * (0.45f + 0.75f * Fbm(x * 4, y * 4, 340 + cell)) * Smooth(1.0f, 0.75f, r);
                    const uint32_t g = Byte(0.72f + 0.2f * Fbm(x * 3, y * 3, 380 + cell));
                    t->pixels[size_t(py) * kSize + px] = g | g << 8 | g << 16 | Byte(k) << 24;
                }
            }
    for (int jet = 0; jet < 8; jet++)
        for (int j = 0; j < 128; j++)
            for (int i = 0; i < 512; i++)
                put(jet % 2 * 512 + i, 512 + jet / 2 * 128 + j, Jet((float(i) + 0.5f) / 512, (float(j) + 0.5f) / 64 - 1, 500 + jet * 37, jet >= 4));
    hal::HashTexture(*t);
    return t;
}

std::mutex g_mu;
std::shared_ptr<const GsTexture> g_sheets[3];
bool g_asked = false;
}

std::shared_ptr<const GsTexture> hal::FlameTexture(uint64_t tex0)
{
    static const std::shared_ptr<const GsTexture> none = [] {
        auto t = std::make_shared<GsTexture>();
        t->w = t->h = 4;
        t->pixels.assign(16, 0);
        HashTexture(*t);
        return t;
    }();
    std::lock_guard lock(g_mu);
    if (!g_asked)
    {
        g_asked = true;
        std::thread([] {
            hal::BackgroundThread();
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < 3; i++)
            {
                auto t = Make(i);
                std::lock_guard made(g_mu);
                g_sheets[i] = t;
            }
            Log("backfire: pictures made, %.0f ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        }).detach();
    }
    const auto& t = g_sheets[std::min<uint32_t>(uint32_t(tex0 >> 3) & 3, 2)];
    return t ? t : none;
}

// Which kind (backfire.c's kKinds) a car has: by its engine's layout as the tables write it (L4, Boxer6, V8, Rotor2), whether
// it is a race car, has a turbo, and how strong GT4 rates its backfires (0 to 75 %). seed: what else tells one car from another.
extern "C" int GT4_GAME_ABI gt4_backfire_kind(const char* label, const char* layout, int race, int turbo, int level, unsigned* seed)
{
    enum { kPop, kCrackle, kFireball, kSpear, kAntilag, kRotary, kFlash, kBlue, kSix };
    const std::string name = label ? label : "", l = layout ? layout : "";
    unsigned h = 2166136261u;
    for (const char c : name)
        h = (h ^ uint8_t(c)) * 16777619u;
    *seed = h ^ h >> 15;
    const auto has = [&](const char* s) { return name.find(s) != std::string::npos; };
    const size_t digit = l.find_first_of("0123456789");
    const int cylinders = digit == std::string::npos ? 0 : atoi(l.c_str() + digit);
    int kind;
    if (l.compare(0, 3, "Rot") == 0)
        kind = kRotary;
    else if (has("wrc") || has("rally") || has("pikes") || has("escudo"))
        kind = kAntilag;
    else if (turbo && (cylinders == 6 || has("skyline") || has("supra")))
        kind = kSix;
    else if (turbo && race)
        kind = cylinders <= 4 && cylinders ? kAntilag : kFlash;
    else if (turbo)
        kind = kFireball; // (however tuned: the flash is the race cars')
    else if (race)
        kind = cylinders >= 8 ? kSpear : kBlue;
    else if (cylinders >= 10)
        kind = kSpear;
    else if (cylinders >= 6 || level >= 50)
        kind = kCrackle;
    else
        kind = kPop;
    Log("backfire: %s (%s%s%s, %d%%) kind %d", name.c_str(), l.c_str(), race ? ", race" : "", turbo ? ", turbo" : "", level, kind);
    return kind;
}

// a race has begun: the pictures take a moment to make
extern "C" void GT4_GAME_ABI gt4_backfire_prepare() { hal::FlameTexture(0), hal::BackfireSoundPrepare(); }
