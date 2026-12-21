#pragma once
// Which races each of Rygar Edition's rules is for (docs/RYGAR-EDITION-PLAN.md, 4.5)
#include "hal/event_info.h"

namespace hal::rygar
{
inline bool RaceHall(const EventInfo& e) // the seven halls of races, GT4's and Spec II's own events
{
    return (e.origin == EventOrigin::GT4 || e.origin == EventOrigin::SpecII) && e.hall >= Hall::Beginner && e.hall <= Hall::European;
}
inline bool QualifyingFor(const EventInfo& e) { return RaceHall(e); }
inline bool PayoutFor(const EventInfo& e) { return RaceHall(e); }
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
}
