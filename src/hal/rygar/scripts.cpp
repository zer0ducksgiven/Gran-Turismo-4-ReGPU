// Rygar Edition's changes to the menus' scripts and layouts (script_patch.h), and what the scripts ask of it: the game's
// GetFormatString with "@rygar" (MUtility__GetFormatString.cpp) comes to gt4_rygar_text.
#include "hal/rygar/scripts.h"

#include <cstdlib>
#include <cstring>

#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/modules.h"
#include "hal/rygar/circuit_page.h"
#include "hal/rygar/dealer.h"
#include "hal/rygar/event_page.h"
#include "hal/rygar/features.h"
#include "hal/rygar/forecast.h"
#include "hal/rygar/texts.h"
#include "hal/rygar/tips.h"
#include "hal/rygar/weather.h"
#include "hal/script_patch.h"
#include "host/log.h"

// the game's side (src/game/runtime/rygar_qualify.c)
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_asked();
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_due();
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_time(int place);
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_place();

namespace
{
using namespace hal::script;
using hal::rygar::Say;

// The menu before a race (RaceEventRoot, ChampionshipRoot): Start says what it does now, and the grid has a lap time a row
// once there was a session. The rows of a grid of more than six scroll: src/game/runtime/grid_list.c writes theirs.
const char kStartText[] = R"~(
    rygarTip = main::menu::MUtility::GetFormatString("@rygar", "start");
    if (rygarTip != "") {
        PAGE::Buttons::Start.tooltip_key = rygarTip;
        PAGE::Buttons::Spectator.tooltip_key = main::menu::MUtility::GetFormatString("@rygar", "bspec");
        rygarRow = 1;
        while (rygarRow <= 6) {
            rygarTime = PAGE["Grid" + rygarRow]["Time"];
            rygarTime.text = main::menu::MUtility::GetFormatString("@rygar", "time:" + rygarRow);
            if (rygarRow == quick_work.playerGridNumber + 1) { rygarTime.color = PAGE::Hidden::MyGridColor.color; }
            rygarRow = rygarRow + 1;
        }
    }
)~";
// and the weather it starts in, under the grid
const char kForecastText[] = R"~(PAGE::RygarWeather.text = main::menu::MUtility::GetFormatString("@rygar", "forecast");)~";
std::string For(std::string text, const std::string& page)
{
    for (size_t at; (at = text.find("PAGE")) != text.npos;)
        text.replace(at, 4, page);
    return text;
}
bool TimeColumn(std::string& t, const char* page, const char* rect)
{
    std::string now = t;
    for (const char* row : { "Grid1", "Grid2", "Grid3", "Grid4", "Grid5", "Grid6" })
        if (!AddChild(now, { page, row }, Node("TextFace", Box("Time", rect, "visible_compare digit {8}\nfont string {\"hm_16\"}\nscale_x digit {0.875}\nscale_y digit {0.875}\n"))))
            return false;
    t.swap(now);
    return true;
}
uint32_t SlotOf(const std::string& d, const Function& f, const char* name) // a function's own variable
{
    const std::string own = Word(1) + Text(name);
    for (const Instruction& i : f.list)
        if (i.op == kVariablePush && !d.compare(i.operands, own.size(), own))
        {
            uint32_t slot;
            memcpy(&slot, &d[i.operands + own.size()], 4);
            return slot;
        }
    return ~0u;
}
bool StartPage(std::string& d, const char* page, const char* known)
{
    Function f;
    if (!Find(d, "onInitialize", known, f))
        return false;
    const uint32_t work = SlotOf(d, f, "quick_work");
    return work != ~0u && InsertText(d, "onInitialize", known, f.list.size() - 1, { { "quick_work", work } }, For(kStartText, page).c_str());
}
bool EventTimes(std::string& t) { return TimeColumn(t, "RaceEventRoot", "450 0 110 32"); }
bool EventStart(std::string& d) { return StartPage(d, "RaceEventRoot", "BestScore"); }
bool ChampTimes(std::string& t) { return TimeColumn(t, "ChampionshipRoot", "360 0 110 32"); }
// (GT4's own Free Qualify is what Start does first here)
bool ChampStart(std::string& d)
{
    return InsertText(d, "onInitialize", "startStreamEx|ColorChip|ChampionshipRoot", 0, {}, R"~(
        if (main::menu::MUtility::GetFormatString("@rygar", "start") != "") { ChampionshipRoot::Buttons::FreeQualify.visible = 0; }
    )~") && StartPage(d, "ChampionshipRoot", "startStreamEx|ColorChip|ChampionshipRoot");
}

bool ForecastLine(std::string& t, const char* page)
{
    return AddChild(t, { page }, Node("TextFace", Box("RygarWeather", "40 344 560 18", "visible_compare digit {64}\nfont string {\"hm_16\"}\nscale_x digit {0.8}\nscale_y digit {0.8}\n")));
}
bool ForecastPage(std::string& d, const char* page, const char* known)
{
    Function f;
    return Find(d, "onInitialize", known, f) && InsertText(d, "onInitialize", known, f.list.size() - 1, {}, For(kForecastText, page).c_str());
}
bool EventWeather(std::string& t) { return ForecastLine(t, "RaceEventRoot"); }
bool EventForecast(std::string& d) { return ForecastPage(d, "RaceEventRoot", "BestScore"); }
bool ChampWeather(std::string& t) { return ForecastLine(t, "ChampionshipRoot"); }
bool ChampForecast(std::string& d) { return ForecastPage(d, "ChampionshipRoot", "startStreamEx|ColorChip|ChampionshipRoot"); }

constexpr Patch kPatches[] = {
    { "projects/quick-event/quick-event.mproject", "Lap times on the grid before a race", EventTimes, "qualifying" },
    { "projects/quick-event/quick-event.adc", "Start: qualifying, then the race", EventStart, "qualifying" },
    { "projects/quick-championship/quick-championship.mproject", "Lap times on the grid before a round", ChampTimes, "qualifying" },
    { "projects/quick-championship/quick-championship.adc", "Start: qualifying, then the round", ChampStart, "qualifying" },
    { "projects/quick-event/quick-event.mproject", "The weather before a race", EventWeather, "weather" },
    { "projects/quick-event/quick-event.adc", "The weather before a race", EventForecast, "weather" },
    { "projects/quick-championship/quick-championship.mproject", "The weather before a round", ChampWeather, "weather" },
    { "projects/quick-championship/quick-championship.adc", "The weather before a round", ChampForecast, "weather" },
    { "projects/gtmode/gtmode.mproject", "The used car dealer, its page", hal::rygar::DealerLayout, "dealer" },
    { "projects/gtmode/gtmode.adc", "The used car dealer", hal::rygar::DealerScript, "dealer" },
    { "projects/gtmode/gtmode.mproject", "Buy Used on an event's page, its button", hal::rygar::BuyUsedLayout, "dealer" },
    { "projects/gtmode/gtmode.adc", "Buy Used on an event's page", hal::rygar::BuyUsedScript, "dealer" },
    { "projects/gtmode/gtmode.mproject", "An event's rules on its page, their icons", hal::rygar::EventRulesLayout, "" },
    { "projects/gtmode/gtmode.adc", "An event's rules on its page", hal::rygar::EventRulesScript, "" },
    { "projects/gtmode/gtmode.adc", "Tips as an event is entered and left", hal::rygar::TipsScript, "" },
    { "projects/gtmode/gtmode.mproject", "The Circuit Experience, its pages", hal::rygar::CircuitLayout, "circuit" },
    { "projects/gtmode/gtmode.adc", "The Circuit Experience", hal::rygar::CircuitScript, "circuit" },
    { "projects/quick-license/quick-license.adc", "The Circuit Experience, the menu before a run", hal::rygar::TrialMenuScript, "circuit" },
};
}

bool hal::rygar::MenuFile(const char* path, std::string& text)
{
    return ModuleOn(kId) && Apply(path, text, kPatches, "rygar", kId, [](const Patch& p) { return *p.feature && !ModuleFeatureOn(kId, p.feature) ? std::string(p.feature) + " is off" : std::string(); });
}
std::vector<std::string> hal::rygar::MenuFiles()
{
    std::vector<std::string> files;
    for (const Patch& p : kPatches)
        files.push_back(p.file);
    return files;
}

extern "C" const char* GT4_GAME_ABI gt4_rygar_say(const char* key)
{
    return hal::GameString(Say(key));
}

extern "C" const char* GT4_GAME_ABI gt4_rygar_text(const char* what)
{
    static const char* const kPlace[] = { "st", "nd", "rd" };
    if (what && !strncmp(what, "dealer|", 7))
        return hal::GameString(hal::rygar::DealerText(what + 7).c_str());
    if (what && !strncmp(what, "circuit|", 8))
        return hal::GameString(hal::rygar::CircuitText(what + 8).c_str());
    if (what && !strncmp(what, "tip|", 4))
        return hal::GameString(hal::rygar::TipText(what + 4).c_str());
    if (what && !strncmp(what, "rules|", 6))
        return hal::GameString(hal::rygar::EventRulesText(what + 6).c_str());
    char b[160] = "";
    const bool asked = gt4_rygar_qualify_asked(), due = gt4_rygar_qualify_due();
    const auto lap = [](int ms) {
        char t[32];
        snprintf(t, sizeof t, "%d'%02d.%03d", ms / 60000, ms / 1000 % 60, ms % 1000);
        return ms > 0 ? std::string(t) : std::string("--'--.---");
    };
    if (!what)
        ;
    else if (!strcmp(what, "start") && asked)
    {
        const int place = gt4_rygar_qualify_place(), ms = due ? 0 : gt4_rygar_qualify_time(place);
        const int last = place / 10 % 10 == 1 ? 0 : place % 10; /* (11th, but 21st) */
        const std::string n = std::to_string(place) + (last >= 1 && last <= 3 ? kPlace[last - 1] : "th");
        snprintf(b, sizeof b, Say(due ? "start.qualify" : ms ? "start.race" : "start.last"), n.c_str(), lap(ms).c_str());
    }
    else if (!strcmp(what, "forecast"))
    {
        const hal::rygar::WeatherShown w = hal::rygar::Weather();
        if (w.on)
            return hal::GameString(hal::rygar::Forecast(w.plan).c_str());
    }
    else if (!strcmp(what, "bspec") && asked)
        snprintf(b, sizeof b, "%s", Say("bspec.last"));
    else if (!strncmp(what, "time:", 5) && asked && !due)
        snprintf(b, sizeof b, "%s", lap(gt4_rygar_qualify_time(atoi(what + 5))).c_str());
    return hal::GameString(b);
}
