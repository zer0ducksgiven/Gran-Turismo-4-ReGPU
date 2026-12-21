#pragma once
// Every text Rygar Edition shows in the game, one row each with a column a language (English first; the PS2 mod's Italian,
// French, German and Spanish go in the columns after it). %s, %d: filled in where it is used.
#include <cstring>

namespace hal::rygar
{
enum Language { kEnglish, kLanguages };
struct Said
{
    const char* key;
    const char* text[kLanguages];
};
inline constexpr Said kTexts[] = {
    // the menu before a race
    { "start.qualify", { "Qualifying: your best lap sets your place. No lap: you start last." } },
    { "start.race", { "Race: you start %s. Your lap: %s" } },
    { "start.last", { "Race: you start last, without a qualifying lap." } },
    { "bspec.last", { "B-Spec = Director's mode. No qualifying: your car starts last." } },
    // the weather there (forecast.h): when it starts, the sky, the road; then how likely rain or snow is
    { "forecast", { "Start %02d:%02d, %s, %s." } },
    { "sky.clear", { "clear" } },
    { "sky.clouds", { "cloudy" } },
    { "sky.grey", { "overcast" } },
    { "sky.fog", { "foggy" } },
    { "sky.rain", { "rain" } },
    { "sky.storm", { "heavy rain" } },
    { "sky.snow", { "snow" } },
    { "road.dry", { "dry road" } },
    { "road.wet", { "wet road" } },
    { "road.snow", { "snow on the road" } },
    { "later.none", { "  Later: dry." } },
    { "later.possible", { "  Later: %s possible." } },
    { "later.likely", { "  Later: %s likely." } },
    { "later.certain", { "  Later: %s certain." } },
    { "later.stops", { "  Later: it may stop." } },
    { "rain", { "rain" } },
    { "snow", { "snow" } },
    // under GT4's penalty message
    { "reason.contact", { "Contact" } },
    { "reason.wall", { "Wall" } },
    { "reason.cone", { "Cone" } },
    { "reason.limits", { "Track limits" } },
    { "dq", { "Disqualified!" } },
    { "dq.under", { "Impact %d.%d g, limit %d.%d g" } },
};
inline const char* Say(const char* key)
{
    for (const Said& s : kTexts)
        if (!strcmp(s.key, key))
            return s.text[kEnglish];
    return key;
}
}
