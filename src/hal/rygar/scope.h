#pragma once
// Which races each of Rygar Edition's rules is for (docs/RYGAR-EDITION-PLAN.md, 4.5)
#include "game/include/rygar_weather.h"
#include "hal/event_info.h"
#include "hal/rygar/weather_data.h"

namespace hal::rygar
{
inline bool RaceHall(const EventInfo& e) // the seven halls of races, GT4's and Spec II's own events
{
    return (e.origin == EventOrigin::GT4 || e.origin == EventOrigin::SpecII) && e.hall >= Hall::Beginner && e.hall <= Hall::European;
}
inline bool MadeByPlayer(const EventInfo& e) { return e.origin == EventOrigin::Synthesizer || e.origin == EventOrigin::Builder; } // in Z-tune's Synthesizers
inline bool QualifyingFor(const EventInfo& e) { return RaceHall(e) || MadeByPlayer(e); } // (on tarmac only: gt4_rygar_qualify_reset asks the course)
inline bool PayoutFor(const EventInfo& e) { return RaceHall(e) || MadeByPlayer(e); }
inline bool WearOffFor(const EventInfo& e) { return RaceHall(e) && e.hall == Hall::Beginner; }
// penalties and disqualification (on tarmac only: the race's side asks the course)
inline bool PenaltiesFor(const EventInfo& e) { return e.origin != EventOrigin::None && e.hall != Hall::Rally; }
// 0 the course's own, 1 rolling, 2 standing (GT4_START_*)
inline int StartFor(const EventInfo& e)
{
    if (!WearOffFor(e))
        return 0;
    for (const char* s : { "am_4wd", "am_ff", "am_fourcyl", "am_fr", "am_kcar", "am_mr", "am_pickup", "am_sunday" })
        if (e.series == s)
            return 2;
    for (const char* s : { "am_spider", "am_wagon", "am_sixcyl" })
        if (e.series == s)
            return 1;
    return 0;
}
// A start that rolls does so in two files, whoever made the race and whatever made it roll: the course, the cup or the player. The
// circuits' Family Cup and Arcade's races for two, on the stages and the snow, have no other rule of the mod's.
inline bool TwoFilesFor(std::string_view race) { return EventOf(race).origin != EventOrigin::None || race == "family" || race == "sample_entry_2"; }
// Its weather: the author's table for GT4's and Spec II's series, else by the hall. Rally, licences and missions keep GT4's own.
struct WeatherOf
{
    int category = RW_NONE, minutes = 4, laps = 0; // laps: the clock goes by them (endurance races)
    bool anyDay = false;                           // a random day of the year instead of the career's
};
inline WeatherOf WeatherFor(const EventInfo& e)
{
    if (e.origin == EventOrigin::None || e.hall == Hall::Rally)
        return {};
    if (e.origin == EventOrigin::Arcade)
        return { RW_EXTREME, 22, 0, true };
    if (e.origin == EventOrigin::Synthesizer)
        return { RW_LIGHT_IA, 92, 0, true };
    if (e.origin == EventOrigin::Builder || e.origin == EventOrigin::ModEvent)
        return { RW_LIGHT_IB, 20, 0, false };
    for (const SeriesWeather& s : kSeriesWeather)
        if (e.series == s.series)
            return { s.category, s.minutes, s.laps, false };
    switch (e.hall)
    {
    case Hall::Beginner: return { RW_BEGINNER };
    case Hall::Extreme: return { RW_EXTREME, 20 };
    case Hall::Endurance: return { RW_ENDURANCE, 240 };
    default: return { RW_LIGHT, 10 };
    }
}
}
