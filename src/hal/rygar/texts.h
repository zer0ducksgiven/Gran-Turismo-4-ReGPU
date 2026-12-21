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
    // the used car dealer (dealer.cpp)
    { "dealer.country", { "Country" } },
    { "dealer.maker", { "Maker" } },
    { "dealer.train", { "Drivetrain" } },
    { "dealer.sort", { "Sort by" } },
    { "dealer.all", { "All" } },
    { "sort.cheap", { "Price: lowest" } },
    { "sort.dear", { "Price: highest" } },
    { "sort.powerful", { "Power: highest" } },
    { "sort.weak", { "Power: lowest" } },
    { "sort.newest", { "Year: newest" } },
    { "sort.oldest", { "Year: oldest" } },
    { "dealer.car", { " car" } },
    { "dealer.cars", { " cars" } },
    { "dealer.of", { " of " } },
    { "dealer.event", { "Cars for " } },
    { "dealer.none", { "There are no used cars this week." } },
    { "dealer.none.filter", { "No car matches these filters." } },
    { "dealer.none.event", { "None of this week's used cars can enter this event." } },
    { "dealer.tip.best", { ".  Best power to weight for its price" } },
    { "dealer.tip.owned", { ".  In your garage" } },
    { "dealer.tip.sold", { ".  Sold" } },
    // the event's page (event_page.cpp)
    { "buy.used", { "Buy Used" } },
    { "rule.qualifying", { "Qualify" } },
    { "rule.qualifying.tip", { "Qualifying: a session alone on the track sets the grid. Without a lap you start last." } },
    { "rule.rolling", { "Rolling" } },
    { "rule.rolling.tip", { "Rolling start: two files at 30 km/h." } },
    { "rule.standing", { "Standing" } },
    { "rule.standing.tip", { "Standing start from the grid." } },
    { "rule.penalties", { "%d s" } },
    { "rule.penalties.tip", { "Penalties: %d seconds for contact, walls, cones and leaving the track with all four wheels." } },
    { "rule.dq", { "%s g" } },
    { "rule.dq.tip", { "Disqualification: an impact above %s g ends your race." } },
    { "rule.weather", { "Weather" } },
    { "rule.weather.tip", { "Weather: each race has its own hour, sky and grip. The forecast is on the page before it." } },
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
