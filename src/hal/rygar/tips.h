#pragma once
// Rygar Edition's tips (docs/RYGAR-EDITION-PLAN.md, 6.8): one short message the first time each feature turns up, on a page
// of GT Mode, never on the track. Which were shown goes with the save (rygar.ini, [tips]).
#include <string>

namespace hal::rygar
{
// What a page asks as it opens or is left: "dealer", "circuit", "event" (the one looked at is entered), "back" (from one).
// "": nothing to say, or it was said before
std::string TipText(const char* what);
void TipDue(const char* key); // "penalty", "night": it happened in this race, said at the next "back"

bool TipsScript(std::string& script); // GT Mode's: an event entered, and the hall opened again after it
}
