#pragma once
// Where the sun stands with Rygar Edition's clock. GT4 has painted each course for one place of its sun: the day's way across the sky
// is turned so that it goes through that very place in the afternoon, the rest of the day is what follows from it. Up at 06:10, down
// at 18:20, as rygar_weather_sun has it.
#include <algorithm>
#include <cmath>

#include "game/include/rygar_weather.h"

namespace hal::rygar
{
struct SunPlace
{
    float to[3]{ 0, 1, 0 }; // the way to it (x east, y up, z south, as turned); below the horizon at night
    float strength = 0;     // of its light: how much there is for shadows to take away, 0..1
};
constexpr float kSunRise = 370, kSunSet = 1100; // minutes
// own: towards the course's own sun, a unit vector; all 0: it has none.
inline SunPlace SunAt(const float own[3], const RygarWeatherRow& now, int way = 0)
{
    constexpr float pi = 3.14159265f;
    SunPlace s;
    const bool has = own[1] > .05f;
    const float high = has ? std::asin(std::min(own[1], 1.0f)) : .5f, most = std::clamp(high + .07f, 52 * pi / 180, pi / 2);
    // the way is a half circle that leans from upright: angle 0 at its rise, pi at its set
    const auto at = [&](float a, float& x, float& y, float& z) { x = std::cos(a), y = std::sin(a) * std::sin(most), z = std::sin(a) * std::cos(most); };
    float turnSin = 0, turnCos = 1;
    if (has)
    {
        float x, y, z;
        at(pi - std::asin(std::min(own[1] / std::sin(most), 1.0f)), x, y, z);
        const float turn = std::atan2(own[2], own[0]) - std::atan2(z, x);
        turnSin = std::sin(turn), turnCos = std::cos(turn);
    }
    const float minute = std::fmod(now.minute, 1440.0f), a = (minute - kSunRise) / (kSunSet - kSunRise) * pi;
    float x, y, z;
    at(std::clamp(a, -.5f, pi + .5f), x, y, z);
    s.to[0] = x * turnCos - z * turnSin, s.to[1] = y, s.to[2] = x * turnSin + z * turnCos;
    const float low = std::clamp((y - .03f) / .12f, 0.0f, 1.0f);
    s.strength = (way >= 4 ? rygar_weather_sun_at(&now, kSunRise, kSunSet) : rygar_weather_sun(&now)) * low * low * (3 - 2 * low);
    return s;
}
}
