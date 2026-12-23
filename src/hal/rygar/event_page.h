#pragma once
// The event's page (docs/RYGAR-EDITION-PLAN.md 6.3): an icon a rule of its races, and Buy Used, the used car dealer with the
// cars it takes
#include <string>

namespace hal::rygar
{
bool EventRulesLayout(std::string& t);
bool EventRulesScript(std::string& d);
bool BuyUsedLayout(std::string& t);
bool BuyUsedScript(std::string& d);
const std::string& EventLookedAt(); // the first race of the event whose window was opened last
std::string EventRulesText(const char* what); // what the page asks (GetFormatString("@rygar", "rules|..."))
}
