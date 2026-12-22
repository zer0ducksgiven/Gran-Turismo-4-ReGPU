#pragma once
// What a race is, from its code in the RACE table ("am_sunday_0003"), whoever added it: GT4's own, Spec II's from the
// player's image (am_zzs2fourcylx_0001, src/hal/vspec.cpp), a mod event (am_zz<file>x_0001, src/hal/mod_events.cpp), the
// Event Synthesizer or the Championship Builder. Words only: no table is read here.
#include <string>
#include <string_view>

namespace hal
{
enum class Hall { None, Beginner, Professional, Extreme, Endurance, Japanese, American, European, OneMake, Rally };
enum class EventOrigin { None, GT4, SpecII, ModEvent, Synthesizer, Builder, Arcade };
struct EventInfo
{
    Hall hall = Hall::None;
    EventOrigin origin = EventOrigin::None; // None: a licence test, a mission, a demo
    std::string series;                     // "am_sunday"; one of Spec II's by Spec II's name ("am_fourcyl")
    int round = 0;                          // from 1; 0 for the event as a whole (am_sunday_0000)
};

inline EventInfo EventOf(std::string_view code)
{
    EventInfo e;
    // Arcade's single race has one row for all its courses, in the layouts for one, two and six cars
    if (code == "sample_entry_6")
        return e.origin = EventOrigin::Arcade, e.series = code, e;
    // the round: four digits behind the last "_"
    const size_t at = code.rfind('_');
    if (at == code.npos || code.size() - at != 5 || code.find_first_not_of("0123456789", at + 1) != code.npos || at < 4 || code[2] != '_' && code.compare(0, 3, "jpr") && code.compare(0, 3, "usr") && code.compare(0, 3, "eur"))
        return e;
    e.round = std::stoi(std::string(code.substr(at + 1)));
    std::string s(code.substr(0, at));
    e.origin = EventOrigin::GT4;
    if (!s.compare(2, 3, "_zz"))
    {
        e.origin = !s.compare(0, 10, "am_zzsynth") ? EventOrigin::Synthesizer : !s.compare(0, 7, "am_zzcb") ? EventOrigin::Builder :
            !s.compare(5, 2, "s2") ? EventOrigin::SpecII : EventOrigin::ModEvent;
        if (e.origin == EventOrigin::SpecII)
            s = s.substr(0, 3) + s.substr(7, s.size() - 8);
    }
    e.series = s;
    const std::string p = s.substr(0, 3);
    if (p == "am_") e.hall = Hall::Beginner;
    else if (p == "pr_") e.hall = Hall::Professional;
    else if (p == "ex_") e.hall = Hall::Extreme;
    else if (p == "en_") e.hall = Hall::Endurance;
    else if (p == "rh_") e.hall = Hall::Rally;
    else if (p == "jpr" || !s.compare(0, 7, "jp_jgtc")) e.hall = Hall::Japanese; // (Spec II names its two JGTC cups as a maker's)
    else if (p == "usr") e.hall = Hall::American;
    else if (p == "eur") e.hall = Hall::European;
    else if (p == "jp_" || p == "us_" || p == "uk_" || p == "de_" || p == "fr_" || p == "it_" || p == "kr_") e.hall = Hall::OneMake;
    else e.origin = EventOrigin::None;
    return e;
}
}
