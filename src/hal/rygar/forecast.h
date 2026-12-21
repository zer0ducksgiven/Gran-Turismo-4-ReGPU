#pragma once
// The weather of a race in one line, for the menu before it: how it starts, and in words how likely rain or snow is after that.
// Read from the race's own plan, so it says the same after Retry; never minutes or percentages (a race should keep something).
#include <algorithm>
#include <cstdio>
#include <string>

#include "game/include/rygar_weather.h"
#include "hal/rygar/texts.h"

namespace hal::rygar
{
inline std::string Forecast(RygarWeatherPlan p)
{
    if (p.count < 1)
        return {};
    rygar_weather_at(&p, 0);
    const RygarWeatherRow& now = p.now;
    const int minute = int(now.minute + .5f) % 1440;
    const float worst = std::max(now.rain, p.heavy_rain);
    const char* sky = now.snow > 0 ? "sky.snow" : worst > .7f && now.clouds > 1.5f ? "sky.storm" : worst > 0 ? "sky.rain" : now.fog > .35f ? "sky.fog" : now.clouds > 1.4f ? "sky.grey" : now.clouds > .6f ? "sky.clouds" : "sky.clear";
    const char* road = now.cover > .02f ? "road.snow" : now.wet > .02f ? "road.wet" : "road.dry";
    // later: how many of the rows after the first it falls in
    int falls = 0, snows = 0, dark = 0;
    for (int i = 1; i < p.count; i++)
        falls += p.rows[i].rain + p.rows[i].snow > 0, snows += p.rows[i].snow > 0, dark += p.rows[i].clouds > 1.2f;
    const bool starts = now.rain + now.snow > 0;
    const char* later = nullptr;
    if (p.count > 1 && starts)
        later = falls < p.count - 1 ? "later.stops" : nullptr;
    else if (p.count > 1)
        later = falls * 5 >= (p.count - 1) * 3 ? "later.certain" : falls * 4 >= p.count - 1 ? "later.likely" : falls || dark ? "later.possible" : "later.none";
    char b[200];
    int n = snprintf(b, sizeof b, Say("forecast"), minute / 60, minute % 60, Say(sky), Say(road));
    if (later)
        snprintf(b + n, sizeof b - size_t(n), Say(later), Say(snows || (!falls && rygar_weather_winter(p.month, p.day) > .5f) ? "snow" : "rain"));
    return b;
}
}
