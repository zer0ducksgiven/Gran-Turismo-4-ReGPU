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
