// Rygar Edition's changes to the menus' scripts and layouts (script_patch.h), and what the scripts ask of it: the game's
// GetFormatString with "@rygar" (MUtility__GetFormatString.cpp) comes to gt4_rygar_text.
#include "hal/rygar/scripts.h"

#include <cstdlib>
#include <cstring>

#include "hal/challenge.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/modules.h"
#include "hal/rygar/auction_page.h"
#include "hal/rygar/circuit_page.h"
#include "hal/rygar/dealer.h"
#include "hal/rygar/event_page.h"
#include "hal/rygar/features.h"
#include "hal/rygar/forecast.h"
#include "hal/rygar/gearbox.h"
#include "hal/rygar/texts.h"
#include "hal/rygar/snow_tyres.h"
#include "hal/rygar/tips.h"
#include "hal/rygar/weather.h"
#include "hal/script_patch.h"
#include "hal/vspec.h"
#include "host/log.h"

// the game's side (src/game/runtime/rygar_qualify.c)
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_asked();
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_due();
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_shown();
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_time(int place);
extern "C" int GT4_GAME_ABI gt4_rygar_qualify_place();

namespace
{
using namespace hal::script;
using hal::rygar::Say;

// The menu before a race (RaceEventRoot, ChampionshipRoot): Start says what it does now, and the grid has a lap time a row
// once there was a session, also GT4's own Free Qualify where the mod asks for none. The rows of a grid of more
// than six scroll: src/game/runtime/grid_list.c writes theirs.
const char kStartText[] = R"~(
    rygarTip = main::menu::MUtility::GetFormatString("@rygar", "start");
    if (rygarTip != "") {
        PAGE::Buttons::Start.tooltip_key = rygarTip;
        if (PAGE::Buttons::RaceNow.visible) {
            rygarFace = PAGE::Buttons::Start["Normal"];
            rygarFace.from_disk = 1;
            rygarFace.cache = 0;
            rygarFace.image_path = "piece/rygar/qualify_button.img";
            rygarFace.doInitialize(context);
        }
        PAGE::Buttons::Spectator.tooltip_key = main::menu::MUtility::GetFormatString("@rygar", "bspec");
    }
    rygarRow = 1;
    while (rygarRow <= 6) {
        rygarTime = PAGE["Grid" + rygarRow]["Time"];
        rygarTime.text = main::menu::MUtility::GetFormatString("@rygar", "time:" + rygarRow);
        if (rygarRow == quick_work.playerGridNumber + 1) { rygarTime.color = PAGE::Hidden::MyGridColor.color; }
        rygarRow = rygarRow + 1;
    }
)~";
// and at the top right the hour and the weather it starts in, in icons: the sky, the road, what may come later. The course's name
// goes to the left for them.
const char kForecastIcons[] = R"~(
    rygarHour = main::menu::MUtility::GetFormatString("@rygar", "forecast:hour");
    rygarBox = PAGE::RygarWeather;
    rygarBox.visible = rygarHour != "";
    if (rygarHour != "") {
        PAGE::Title.x = 40;
        PAGE::Title.w = 358;
        PAGE::Title.align = 3;
        PAGE::Title.adjustScale();
        rygarBox["Hour"].text = rygarHour;
        rygarIcon = 0;
        while (rygarIcon < 4) {
            rygarFile = main::menu::MUtility::GetFormatString("@rygar", "forecast:" + rygarIcon);
            rygarFace = rygarBox["Icon" + rygarIcon];
            rygarFace.visible = rygarFile != "";
            if (rygarFile != "") {
                rygarFace.from_disk = 1;
                rygarFace.cache = 0;
                rygarFace.image_path = "piece/rygar/" + rygarFile + ".img";
                rygarFace.doInitialize(context);
            }
            rygarIcon = rygarIcon + 1;
        }
        if (rygarFile == "") { rygarBox.x = 470; }
    }
)~";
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
    const auto wheel = Node("ImageFace", "name string {\"Normal\"}\nimage_path string {\"image/quick/quick_start.png\"}");
    if (!AddChild(now, { page, "Buttons" }, Node("Composite", Box("RaceNow", "0 0 72 68",
            "visible digit {0}\ncan_focus digit {1}\ntooltip digit {1}\nhas_script digit {1}\n" + Children({ wheel })))))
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
// Insert the wheel into GT4's own list so setIconPosition centres the visible buttons and
// getIconIndex still finds Settings and Options when returning from their pages.
bool RaceButton(std::string& d, const char* project, const char* page)
{
    Function root;
    if (!Find(d, "", "icon_name_tbl", root))
        return false;
    const size_t at = After(d, root, kStringConst, Text("Start"), kStringConst);
    if (at >= root.list.size() || d.compare(root.list[at].operands, Text("Spectator").size(), Text("Spectator")))
        return false;
    size_t end = at;
    while (end < root.list.size() && root.list[end].op == kStringConst)
        ++end;
    if (end == root.list.size() || root.list[end].op != kArrayPush || d.compare(root.list[end].operands, 4, Word(end - at + 1)))
        return false;
    d.replace(root.list[end].operands, 4, Word(end - at + 2));
    if (!Insert(d, root, at, [](uint32_t, uint32_t) { return Lines{ Line(kStringConst, Text("RaceNow")) }; }, 0))
        return false;

    // Both actions use Start's licence check and transition. Only the stopwatch requests Free Qualify.
    Function start;
    const char* known = "IsASpec|COMMAND_START";
    if (!Find(d, "onActivate", known, start))
        return false;
    const size_t command = After(d, start, kStringConst, Text("COMMAND_START"), kPop);
    const uint32_t work = SlotOf(d, start, "quick_work");
    return command < start.list.size() && work != ~0u &&
        InsertText(d, "onActivate", known, command, { { "quick_work", work } }, For(R"~(
            if (PAGE::Buttons::RaceNow.visible) {
                if (PAGE.getFocusedWidget() == PAGE::Buttons::Start) { quick_work.selectedCommand = "COMMAND_FREE_QUALIFY"; }
            }
        )~", page).c_str()) &&
        AddFunctions(d, { project, page, "Buttons", "RaceNow" },
            { FunctionText("onActivate", { "context" }, For("PAGE::Buttons::Start::onActivate(context);", page).c_str()) },
            true, { project, page, "Buttons", "Spectator" });
}
bool StartPage(std::string& d, const char* project, const char* page, const char* known)
{
    std::string now = d;
    Function f;
    if (!RaceButton(now, project, page) || !InsertText(now, "onInitialize", known, 0, {}, For(R"~(
        rygarRace = main::menu::MUtility::GetFormatString("@rygar", "skip");
        PAGE::Buttons::RaceNow.visible = rygarRace != "";
        PAGE::Buttons::RaceNow.tooltip_key = rygarRace;
    )~", page).c_str()) || !Find(now, "onInitialize", known, f))
        return false;
    const uint32_t work = SlotOf(now, f, "quick_work");
    if (work == ~0u || !InsertText(now, "onInitialize", known, f.list.size() - 1, { { "quick_work", work }, { "context", 0 } }, For(kStartText, page).c_str()))
        return false;
    d.swap(now);
    return true;
}
bool EventTimes(std::string& t) { return TimeColumn(t, "RaceEventRoot", "450 0 110 32"); }
bool EventStart(std::string& d) { return StartPage(d, "RaceEventProject", "RaceEventRoot", "BestScore"); }
// (just before the points, which begin at 468, and as wide as a lap of ten minutes: the names have the rest, grid_list.c)
bool ChampTimes(std::string& t) { return TimeColumn(t, "ChampionshipRoot", "396 0 72 32"); }
// (GT4's own Free Qualify is what Start does first here)
bool ChampStart(std::string& d)
{
    return StartPage(d, "ChampionshipProject", "ChampionshipRoot", "startStreamEx|ColorChip|ChampionshipRoot") &&
        InsertText(d, "onInitialize", "startStreamEx|ColorChip|ChampionshipRoot", 0, {}, R"~(
            if (main::menu::MUtility::GetFormatString("@rygar", "start") != "") { ChampionshipRoot::Buttons::FreeQualify.visible = 0; }
        )~");
}

bool ForecastIcons(std::string& t, const char* page)
{
    Lines faces = { Node("TextFace", Box("Hour", "0 0 62 28", "visible_compare digit {8}\nfont string {\"hb_24\"}\nalign digit {5}\nshadow digit {1}\nshadow_color RGBA {0 0 0 178}\n")) };
    for (const auto& [name, box] : { std::pair{ "Icon0", "70 1 28 26" }, { "Icon1", "102 1 28 26" }, { "Icon2", "134 5 18 17" }, { "Icon3", "154 1 28 26" } }) // sky, road, an arrow, later
        faces.push_back(Node("ImageFace", Box(name, box, "")));
    return AddChild(t, { page }, Node("Composite", Box("RygarWeather", "418 66 182 28", Children(faces))));
}
bool ForecastPage(std::string& d, const char* page, const char* known)
{
    Function f;
    return Find(d, "onInitialize", known, f) && InsertText(d, "onInitialize", known, f.list.size() - 1, { { "context", 0 } }, For(kForecastIcons, page).c_str());
}
bool EventWeather(std::string& t) { return ForecastIcons(t, "RaceEventRoot"); }
bool EventForecast(std::string& d) { return ForecastPage(d, "RaceEventRoot", "BestScore"); }
bool ChampWeather(std::string& t) { return ForecastIcons(t, "ChampionshipRoot"); }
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
    { "projects/gtmode/gtmode.mproject", "The Auction's cars on the dealer's cards", hal::rygar::AuctionCards, "dealer" },
    { "projects/gtmode/gtmode.adc", "The Auction on the dealer's cards", hal::rygar::AuctionScript, "dealer" },
    { "projects/gtmode/gtmode.mproject", "Buy Used on an event's page, its button", hal::rygar::BuyUsedLayout, "dealer" },
    { "projects/gtmode/gtmode.adc", "Buy Used on an event's page", hal::rygar::BuyUsedScript, "dealer" },
    { "projects/gtmode/gtmode.mproject", "An event's rules on its page, their icons", hal::rygar::EventRulesLayout, "" },
    { "projects/gtmode/gtmode.adc", "An event's rules on its page", hal::rygar::EventRulesScript, "" },
    { "projects/gtmode/gtmode.adc", "Tips as an event is entered and left", hal::rygar::TipsScript, "" },
    { "projects/gtmode/gtmode.adc", "Snow tyres in every race", hal::rygar::SnowTyresEnter, "snow_tyres" },
    { "projects/setting/setting.adc", "Snow tyres in the settings before every race", hal::rygar::SnowTyresSettings, "snow_tyres" },
    { "projects/arcade/arcade.adc", "Snow tyres in Arcade mode", hal::rygar::SnowTyresArcade, "snow_tyres" },
    { "projects/gtmode/gtmode.mproject", "The Circuit Experience, its pages", hal::rygar::CircuitLayout, "circuit" },
    { "projects/gtmode/gtmode.adc", "The Circuit Experience", hal::rygar::CircuitScript, "circuit" },
    { "projects/gtmode/gtmode.mproject", "A new clutch at GT Auto, its button", hal::rygar::ClutchLayout, "gearbox" },
    { "projects/gtmode/gtmode.adc", "A new clutch at GT Auto", hal::rygar::ClutchScript, "gearbox" },
    { "projects/quick-license/quick-license.mproject", "The Circuit Experience, the page of its credits", hal::rygar::TrialMenuLayout, "circuit" },
    { "projects/quick-license/quick-license.adc", "The Circuit Experience, the menu before a run", hal::rygar::TrialMenuScript, "circuit" },
};
}

bool hal::rygar::MenuFile(const char* path, std::string& text)
{
    return ModuleOn(kId) && Apply(path, text, kPatches, "rygar", kId, [](const Patch& p) -> std::string {
        if (*p.feature && !ModuleFeatureOn(kId, p.feature))
            return std::string(p.feature) + " is off";
        if (!strcmp(p.feature, "dealer") && hal::RunOn()) // (its cars are put into GT4's own used car lot, which this takes the place of: LotScript)
            return "a Carzlocke run has its own used cars";
        const bool auction = p.apply == hal::rygar::AuctionCards || p.apply == hal::rygar::AuctionScript; // (Z-tune's page: on this file already)
        return auction && !(VspecOn() && VspecFeature("auction")) ? "there is no Auction" : "";
    });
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
    if (what && !strncmp(what, "auction|", 8))
        return hal::GameString(hal::rygar::AuctionPageText(what + 8).c_str());
    if (what && !strncmp(what, "circuit|", 8))
        return hal::GameString(hal::rygar::CircuitText(what + 8).c_str());
    if (what && !strncmp(what, "clutch|", 7))
        return hal::GameString(hal::rygar::ClutchText(what + 7).c_str());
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
    else if (!strncmp(what, "forecast:", 9))
    {
        const hal::rygar::WeatherShown w = hal::rygar::Weather();
        const hal::rygar::ForecastShown f = w.on ? hal::rygar::Forecast(w.plan) : hal::rygar::ForecastShown{};
        const std::string of = what + 9;
        snprintf(b, sizeof b, "%s", of == "hour" ? f.hour.c_str() : of == "0" ? f.sky.c_str() : of == "1" ? f.road.c_str() : of == "3" ? f.later.c_str() : f.later.empty() ? "" : "later");
    }
    else if (!strcmp(what, "skip") && due)
        snprintf(b, sizeof b, "%s", Say("start.skip"));
    else if (!strcmp(what, "bspec") && asked)
        snprintf(b, sizeof b, "%s", Say("bspec.last"));
    else if (!strncmp(what, "time:", 5) && gt4_rygar_qualify_shown())
        snprintf(b, sizeof b, "%s", lap(gt4_rygar_qualify_time(atoi(what + 5))).c_str());
    return hal::GameString(b);
}
