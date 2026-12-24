#pragma once
// How much cloud is before the sun: the sky's clouds as envlight_hlsl.h draws them (Soft, Heaps, Clouds: the same numbers and the same
// steps, so what one sees is what dims the light), for one way to look, on the CPU.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace hal::rygar
{
// The random numbers behind them (the shader's `rough`)
constexpr int kRoughSide = 256;
inline const std::array<uint8_t, kRoughSide * kRoughSide>& Rough()
{
    static const auto all = [] {
        std::array<uint8_t, kRoughSide * kRoughSide> made;
        uint32_t x = 0x9E3779B9u;
        for (uint8_t& v : made)
            x ^= x << 13, x ^= x >> 17, x ^= x << 5, v = uint8_t(x >> 24);
        return made;
    }();
    return all;
}
inline float RoughSoft(float x, float y, uint32_t seed)
{
    const float ix = std::floor(x), iy = std::floor(y);
    float t = x - ix, u = y - iy;
    t = t * t * (3 - 2 * t), u = u * u * (3 - 2 * u);
    const auto at = [&](int a, int b) { return float(Rough()[((uint32_t(int(iy) + b) + seed * 151) & 255) * kRoughSide + ((uint32_t(int(ix) + a) + seed * 73) & 255)]) / 255; };
    const float up = at(0, 0) + (at(1, 0) - at(0, 0)) * t, down = at(0, 1) + (at(1, 1) - at(0, 1)) * t;
    return up + (down - up) * u;
}
// 0 open, 1 cloud. to: a unit vector; clouds: the weather's, 0..2; drift: how far the wind has carried them (the shader's cloudAt)
inline float CloudAt(const float to[3], float clouds, const float drift[2])
{
    if (clouds <= 0)
        return 0;
    const auto step = [](float a, float b, float v) { v = std::clamp((v - a) / (b - a), 0.0f, 1.0f); return v * v * (3 - 2 * v); };
    const float high = std::max(to[1], 0.0f), cover = std::min(clouds * .5f, 1.0f), wide = .0022f / (high + .06f);
    float x = to[0] / (high + .12f) * 1.1f + drift[0], y = to[2] / (high + .12f) * 1.1f + drift[1];
    const float bx = RoughSoft(x * .9f + 31, y * .9f + 31, 15), by = RoughSoft(x * .9f + 77, y * .9f + 77, 16);
    x += (bx - .5f) * .9f, y += (by - .5f) * .9f;
    float n = 0, all = 0, much = .5f, fine = 1;
    for (uint32_t k = 0; k < 7; k++)
    {
        const float a = RoughSoft(x, y, 11 + k), keep = much * std::clamp(2 - 4 * fine * wide, 0.0f, 1.0f);
        n += keep * (k < 2 ? a : 1 - std::fabs(2 * a - 1) * 1.1f);
        all += keep, much *= .52f, fine *= 2.1f;
        const float turned = (x * .8f + y * .6f) * 2.1f + 5.3f;
        y = (y * .8f - x * .6f) * 2.1f + 5.3f, x = turned;
    }
    const float c = step(0, .12f + .20f * cover, n / std::max(all, 1e-3f) - (.66f - cover * .62f));
    return cover * cover + (c - cover * cover) * step(0, .09f, to[1]);
}
// The same over the sun and what is close round it: where its light comes from, through a cloud's thin edge
inline float CloudBefore(const float sun[3], float clouds, const float drift[2])
{
    if (clouds <= 0)
        return 0;
    const float flat = std::max(std::hypot(sun[0], sun[2]), 1e-4f), side[2] = { -sun[2] / flat, sun[0] / flat };
    constexpr float kRound = .02f; // radians
    float sum = 0;
    for (int k = 0; k < 9; k++)
    {
        const float r = k ? kRound * (k % 2 ? 1 : .6f) : 0, a = float(k) * .7853982f, across = r * std::cos(a), up = r * std::sin(a);
        float to[3] = { sun[0] + side[0] * across - sun[0] / flat * sun[1] * up, sun[1] + flat * up, sun[2] + side[1] * across - sun[2] / flat * sun[1] * up };
        const float l = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        for (float& v : to)
            v /= l;
        sum += CloudAt(to, clouds, drift);
    }
    return std::clamp(sum / 9, 0.0f, 1.0f);
}
}
