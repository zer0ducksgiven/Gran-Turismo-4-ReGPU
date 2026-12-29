#pragma once
// The weather of a race in a few icons (icons.h), for the menu before it: the hour it starts at, the sky and the road then, and what may
// come later. Read from the race's own plan, so it says the same after Retry; never minutes or percentages (a race should keep something).
#include <algorithm>
#include <cstdio>
#include <string>

#include "game/include/rygar_weather.h"

namespace hal::rygar
{
struct ForecastShown
{
    std::string hour, sky, road; // "19:00", and the names of two icons
    std::string later;           // an icon's name, "" when nothing else is to come; "..._maybe": it may not
};
inline ForecastShown Forecast(RygarWeatherPlan p)
{
    ForecastShown f;
    if (p.count < 1)
        return f;
    rygar_weather_at(&p, 0);
    const RygarWeatherRow& now = p.now;
    const int minute = int(now.minute + .5f) % 1440;
    char hour[8];
    snprintf(hour, sizeof hour, "%02d:%02d", minute / 60, minute % 60);
    f.hour = hour;
    const float worst = std::max(now.rain, p.heavy_rain);
    const bool night = (p.way >= 4 ? rygar_weather_night_at(now.minute, 370.0f, 1100.0f) : rygar_weather_night(now.minute)) > .5f;
    f.sky = now.snow > 0 && now.snow >= now.rain ? "snow" : worst > .7f && now.clouds > 1.5f ? "storm" : worst > 0 ? "rain" : now.fog > .35f ? "fog" : now.clouds > 1.4f ? "clouds" : now.clouds > .6f ? night ? "night_clouds" : "sun_clouds" : night ? "night" : "clear";
    f.road = now.cover > .02f ? "road_snow" : now.wet > .02f ? "road_wet" : "road_dry";
    // later: how many of the rows after the first it falls in
    int falls = 0, snows = 0, dark = 0;
    if (p.way >= 5 && !p.climate.scripted) // (its sky has no rows: looked at 24 times)
    {
        constexpr int kLooks = 24;
        for (int i = 1; i <= kLooks; i++)
        {
            RygarWeatherRow then = now;
            rygar_climate_sky(&p, p.climate.whole * float(i) / kLooks, &then);
            falls += then.rain + then.snow > .02f, snows += then.snow > .02f && then.snow > then.rain, dark += then.clouds > 1.2f;
        }
        if (now.rain + now.snow > 0)
            f.later = falls < kLooks - 2 ? "clouds_maybe" : "";
        else if (falls || dark > kLooks / 4)
            f.later = std::string(snows || (!falls && rygar_climate_snows(rygar_climate_degrees(&p.climate, now.minute)) > .5f) ? "snow" : "rain") + (falls * 4 >= kLooks ? "" : "_maybe");
        return f;
    }
    for (int i = 1; i < p.count; i++)
        falls += p.rows[i].rain + p.rows[i].snow > 0, snows += p.rows[i].snow > 0, dark += p.rows[i].clouds > 1.2f;
    if (now.rain + now.snow > 0)
        f.later = p.count > 1 && falls < p.count - 1 ? "clouds_maybe" : ""; // (it may stop)
    else if (falls || dark)
        f.later = std::string(snows || (!falls && rygar_weather_winter(p.month, p.day) > .5f) ? "snow" : "rain") + (falls * 4 >= p.count - 1 ? "" : "_maybe");
    return f;
}
}
