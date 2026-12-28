// GT4's event window (EventInfoDialog) with Rygar Edition's rules: a row of icons under the prizes, one for each
// rule its races have, each with its line at the bottom of the screen; and the Buy Used button.
#include "hal/rygar/event_page.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "game/include/race_options.h"
#include "game/include/rygar_rules.h"
#include "hal/game_abi.h"
#include "hal/event_info.h"
#include "hal/low_memory.h"
#include "hal/rygar/scope.h"
#include "hal/rygar/texts.h"
#include "hal/rygar/weather.h"
#include "hal/script_patch.h"
#include "host/log.h"

extern "C" void GT4_GAME_ABI gt4_rygar_rules(const char* race, Gt4RygarRules* to);
extern "C" int GT4_GAME_ABI gt4_rygar_start_of(const char* race); // the game's side: src/game/runtime/rygar_race.c

namespace
{
using namespace hal::script;
using hal::rygar::Say;

constexpr int kRules = 5, kWide = 76, kStep = 81, kTall = 24, kRoom = 32; // kRoom: what the regulations give up for the row
struct Rule
{
    std::string icon, words, tip;
};
template <class... A> std::string With(const char* key, A... a)
{
    char b[200];
    snprintf(b, sizeof b, Say(key), a...);
    return b;
}
// How an event's races start. Most go by their course, so that one of them may roll and the next stand
void AddStart(std::vector<Rule>& all, const std::vector<std::string>& races)
{
    int rolling = 0, standing = 0;
    std::string said;
    for (const std::string& race : races)
    {
        const int start = gt4_rygar_start_of(hal::GameString(race.c_str()));
        standing += start == GT4_START_STANDING;
        rolling += start == GT4_START_ROLLING;
        said += (said.empty() ? "" : " ") + race;
    }
    Log("rygar: event page: %d roll, %d stand: %.900s", rolling, standing, said.c_str());
    if (rolling && standing)
        all.push_back({ "mixed", Say("rule.mixed"), With("rule.mixed.tip", rolling, rolling + standing) });
    else if (rolling)
        all.push_back({ "rolling", Say("rule.rolling"), Say("rule.rolling.tip") });
    else if (standing)
        all.push_back({ "standing", Say("rule.standing"), Say("rule.standing.tip") });
}
// Those an event has, in the page's order: its races share them all but the start
std::vector<Rule> RulesOf(const std::vector<std::string>& races)
{
    std::vector<Rule> all;
    if (races.empty())
        return all;
    const std::string& race = races[0];
    Gt4RygarRules r{};
    gt4_rygar_rules(race.c_str(), &r);
    if (r.qualifying)
        all.push_back({ "qualifying", Say("rule.qualifying"), Say("rule.qualifying.tip") });
    if (r.files) // (the start types are on)
        AddStart(all, races);
    if (r.penalties)
        all.push_back({ "penalty", With("rule.penalties", r.penalties), With("rule.penalties.tip", r.penalties) });
    if (r.dq)
    {
        char g[16];
        snprintf(g, sizeof g, r.dq % 10 ? "%d.%d" : "%d", r.dq / 10, r.dq % 10);
        all.push_back({ "dq", With("rule.dq", g), With("rule.dq.tip", g) });
    }
    if (hal::rygar::WeatherOdds() >= 0 && hal::rygar::WeatherPossible() && hal::rygar::WeatherFor(hal::EventOf(race)).category != RW_NONE)
        all.push_back({ "clouds", Say("rule.weather"), Say("rule.weather.tip") });
    return all;
}

std::string N(int n) { return std::to_string(n); }
std::string Asking(std::string text) // RULES("x")  ->  main::menu::MUtility::GetFormatString("@rygar", "rules|x")
{
    for (const auto& [was, now] : { std::pair<std::string, std::string>{ "RULES(\"", "main::menu::MUtility::GetFormatString(\"@rygar\", \"rules|" }, { "DEALER(\"", "main::menu::MUtility::GetFormatString(\"@rygar\", \"dealer|" } })
        for (size_t at; (at = text.find(was)) != text.npos;)
            text.replace(at, was.size(), now);
    return text;
}
// The rules' row, and the regulations as tall as it leaves them (as tall as GT4's when there is none): the prizes move with them
const char kFill[] = R"~(
    code = extractSubRaceCode(EventInfoDialog::event.race_code);
    RULES("event");
    i = 0;
    while (i < code.size) {
        RULES("race|" + code[i]);
        i = i + 1;
    }
    n = RULES("of").toInt();
    row = EventInfoDialog::Pane::Rules;
    row.visible = n > 0;
    i = 0;
    while (i < 5) {
        rule = row["Rule" + i];
        rule.visible = i < n;
        rule.can_focus = i < n;
        if (i < n) {
            rule["icon"].from_disk = 1;
            rule["icon"].cache = 0;
            rule["icon"].image_path = "piece/rygar/" + RULES("icon|" + i) + ".img";
            rule["icon"].doInitialize(context);
            rule["words"].text = RULES("words|" + i);
            rule["words"].adjustScale();
        }
        i = i + 1;
    }
    tall = 220.0;
    if (n > 0) { tall = TALL.0; }
    box = EventInfoDialog::Pane::VBox::Regulation;
    box.h = tall;
    box["clip"].h = tall;
    box["clip"]["space"].minimum_height = tall;
    box["vbar"].h = tall;
    box["vbar"]["base"].h = tall;
)~";
// Up from the buttons, with the regulations at their top: the icons; down from them: back. The line at the bottom is the
// event's again then.
const char kKeys[] = R"~(
    tip = EventHallRoot["Common"]["ToolTip"]["tip"];
    f = EventInfoDialog.getFocusedWidget();
    if (f != nil) {
        if (EventInfoDialog::Pane::Rules.visible) {
            if (f.name.substr(0, 4) == "Rule") {
                n = f.name.substr(4).toInt();
                if (event.keysym == 65361) { if (n > 0) { n = n - 1; } }
                if (event.keysym == 65363) { if (n < 4) { if (EventInfoDialog::Pane::Rules["Rule" + (n + 1)].visible) { n = n + 1; } } }
                to = EventInfoDialog::Pane::Rules["Rule" + n];
                if (event.keysym == 65364) { to = EventInfoDialog::Pane::Buttons::OK; }
                if (event.keysym >= 65361) {
                    if (event.keysym <= 65364) {
                        if (to != f) {
                            main::sound.play("cursor");
                            EventInfoDialog.setFocus(to);
                            if (event.keysym == 65364) { tip.value = EventInfoDialog::rygarTip; } else { tip.value = RULES("tip|" + n); }
                        }
                        return 2;
                    }
                }
            } else {
                if (event.keysym == 65362) {
                    if (EventInfoDialog::Pane::VBox::Regulation::clip::space.actor.destinationY >= 0) {
                        main::sound.play("cursor");
                        EventInfoDialog::rygarTip = tip.value;
                        EventInfoDialog.setFocus(EventInfoDialog::Pane::Rules::Rule0);
                        tip.value = RULES("tip|0");
                        return 2;
                    }
                }
            }
        }
    }
)~";
const char kBuyUsed[] = R"~(
    main::sound.play("ok");
    DEALER("event|start|" + EventInfoDialog::event.race_code + "|" + EventInfoDialog::Pane::Title::label.text);
    EventInfoDialog::result = 0;
    close(context);
    return 2;
)~";
const char kGo[] = R"~(
    if (DEALER("event|go") == "1") {
        context.cursor_visible = 1;
        start_page(context, UsedCarRoot);
        return 2;
    }
)~";
// back from the dealer: the event's window again
const char kBack[] = R"~(
    if (DEALER("event|back") == "1") { context.pushEvent(main::menu::MScriptEvent(context, EventHallRoot, "rygarAgain", [])); }
)~";
}

bool hal::rygar::EventRulesLayout(std::string& t)
{
    Lines rules;
    for (int i = 0; i < kRules; i++)
        rules.push_back(Node("Composite", Box(("Rule" + N(i)).c_str(), N(i * kStep) + " 0 " + N(i == kRules - 1 ? 400 - i * kStep : kWide) + " " + N(kTall), "cursor_align digit {4}\n" + Children({
            Node("ColorFace", Box("bg", "0 0 " + N(kWide) + " " + N(kTall), "color [1] {\nRGBA {255 255 255 102}\n}\n")),
            Node("ColorFace", Box("bgf", "0 0 " + N(kWide) + " " + N(kTall), "visible_condition digit {2}\nvisible_compare digit {2}\ncolor [1] {\nRGBA {184 132 46 222}\n}\n")),
            Node("ImageFace", Box("icon", "2 2 20 20", "")),
            Node("TextFace", Box("words", "25 4 49 20", "text_color RGBA {0 0 0 255}\nfont string {\"hm_16\"}\nalign digit {3}\nscale_x digit {0.75}\nscale_y digit {0.75}\n")) }))));
    // (the prizes end 32 above where GT4 has them)
    return AddChild(t, { "EventInfoDialog", "Pane" }, Node("Composite", Box("Rules", "22 356 400 " + N(kTall), Children(rules))));
}
bool hal::rygar::EventRulesScript(std::string& d)
{
    std::string fill = Asking(kFill), now = d;
    fill.replace(fill.find("TALL"), 4, N(220 - kRoom));
    if (!InsertText(now, "onInitialize", "SingleRace|ChampionshipRace", 0, { { "context", 0 } }, "EventInfoDialog::rygarRules(context);") ||
        !InsertText(now, "onKeyPress", "Regulation|space|destinationY", 0, { { "context", 0 }, { "event", 1 } }, Asking(kKeys).c_str()) ||
        !AddFunctions(now, { "GTmodeProject", "EventInfoDialog" }, { FunctionText("rygarRules", { "context" }, fill.c_str()) }, false) ||
        !AddStatic(now, { "GTmodeProject", "EventInfoDialog" }, "GTmodeProject::EventInfoDialog", "rygarTip"))
        return false;
    d.swap(now);
    return true;
}

bool hal::rygar::BuyUsedLayout(std::string& t)
{
    return AddButton(t, { "EventInfoDialog", "Buttons" }, "BuyUsed", Say("buy.used"));
}
bool hal::rygar::BuyUsedScript(std::string& d)
{
    std::string now = d;
    Function hall;
    if (!Find(now, "onActivate", "you cannot play GTW", hall))
        return false;
    const size_t answered = After(now, hall, kVariablePush, Word(1) + Text("result") + Word(18), kPop); // result = EventInfoDialog::open(context, event_info);
    if (!InsertText(now, "onActivate", "you cannot play GTW", answered, { { "context", 0 } }, Asking(kGo).c_str()) ||
        !Find(now, "onInitialize", "page_title|last_select_index", hall) ||
        !InsertText(now, "onInitialize", "page_title|last_select_index", hall.list.size() - 1, { { "context", 0 } }, Asking(kBack).c_str()) ||
        !AddFunctions(now, { "GTmodeProject", "EventHallRoot" }, { FunctionText("rygarAgain", { "context" }, "EventHallRoot::onActivate(context, nil, EventHallRoot);") }, false) ||
        !AddFunctions(now, { "GTmodeProject", "EventInfoDialog", "Pane", "Buttons", "BuyUsed" }, { FunctionText("onActivate", { "context" }, Asking(kBuyUsed).c_str()) }, true,
            { "GTmodeProject", "EventInfoDialog", "Pane", "Buttons", "OK" }))
        return false;
    d.swap(now);
    return true;
}

namespace
{
std::string g_shown; // the first race of the event last looked at
}
const std::string& hal::rygar::EventLookedAt() { return g_shown; }
std::string hal::rygar::EventRulesText(const char* what)
{
    static std::vector<Rule> rules;
    static std::vector<std::string> races;
    const std::string q = what;
    if (q == "event")
        return races.clear(), "";
    if (q.starts_with("race|"))
        return races.push_back(q.substr(5)), "";
    if (q == "of")
    {
        g_shown = races.empty() ? "" : races[0];
        return N(int((rules = RulesOf(races)).size()));
    }
    const size_t bar = q.find('|');
    const size_t i = bar == q.npos ? rules.size() : size_t(atoi(q.c_str() + bar + 1));
    if (i >= rules.size())
        return "";
    return q.starts_with("icon") ? rules[i].icon : q.starts_with("words") ? rules[i].words : rules[i].tip;
}
