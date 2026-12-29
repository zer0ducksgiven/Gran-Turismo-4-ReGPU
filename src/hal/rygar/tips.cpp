#include "hal/rygar/tips.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <cstring>
#include <vector>

#include "game/include/rygar_rules.h"
#include "hal/game_abi.h"
#include "hal/modules.h"
#include "hal/rygar/event_page.h"
#include "hal/rygar/features.h"
#include "hal/rygar/storage.h"
#include "hal/rygar/texts.h"
#include "hal/script_patch.h"
#include "host/log.h"
#include "host/settings.h"

extern "C" void GT4_GAME_ABI gt4_rygar_rules(const char* race, Gt4RygarRules* to);

namespace
{
using namespace hal::script;
using hal::rygar::Say;

constexpr const char* kLater[] = { "penalty", "night" };
std::array<std::atomic<bool>, std::size(kLater)> g_due{};

bool Wanted() // (GT4_RYGAR_TIPS=0: the tests, which know the way)
{
    static const bool on = [] { char v[4]; return !GetEnvironmentVariableA("GT4_RYGAR_TIPS", v, sizeof v) || v[0] != '0'; }();
    return on;
}
// The launcher's "Reset tips" puts another number into gt4.ini: those shown before it no longer count
std::string Round()
{
    const auto at = GetSettings().moduleValues.find("rygar_tips_reset");
    return at == GetSettings().moduleValues.end() || at->second.empty() ? "0" : at->second;
}
bool First(const std::string& key) // and from now on it is not
{
    if (!Wanted())
        return false;
    const std::string shown = hal::rygar::Kept("tips", key);
    if (!shown.empty() && shown == Round())
        return false;
    hal::rygar::Keep("tips", key, Round());
    Log("rygar: tip: %s", key.c_str());
    return true;
}
std::string With(std::string text, const char* what, const std::string& value)
{
    if (const size_t at = text.find(what); at != text.npos)
        text.replace(at, strlen(what), value);
    return text;
}
}

void hal::rygar::TipDue(const char* key)
{
    for (size_t i = 0; i < std::size(kLater); i++)
        if (!strcmp(kLater[i], key))
            g_due[i] = true;
}

std::string hal::rygar::TipText(const char* what)
{
    if (!strcmp(what, "dealer"))
        return First("dealer") ? Say("tip.dealer") : "";
    if (!strcmp(what, "circuit"))
        return First("circuit") ? With(With(Say("tip.circuit"), "%s", ModuleOptionWord(kId, "restart_button")), "%s", ModuleOptionWord(kId, "restart_key")) : std::string();
    if (!strcmp(what, "event"))
    {
        Gt4RygarRules r{};
        gt4_rygar_rules(EventLookedAt().c_str(), &r);
        return r.qualifying && First("qualifying") ? Say("tip.qualifying") : "";
    }
    if (!strcmp(what, "back"))
        for (size_t i = 0; i < std::size(kLater); i++)
            if (g_due[i].exchange(false) && First(kLater[i]))
                return Say((std::string("tip.") + kLater[i]).c_str());
    return "";
}

namespace
{
// `result` is the event window's answer, 1: enter it
const char kEnter[] = R"~(
    if (result == 1) {
        rygarTip = main::menu::MUtility::GetFormatString("@rygar", "tip|event");
        if (rygarTip != "") {
            openConfirmDialog(context, 0, rygarTip);
            rygarTipSave(context, EventHallRoot);
        }
    }
)~";
const char kBack[] = R"~(
    rygarTip = main::menu::MUtility::GetFormatString("@rygar", "tip|back");
    if (rygarTip != "") { rygarDelayTip(context, EventHallRoot, rygarTip); }
)~";
// Save the career after a tip is confirmed so rygar.ini keeps [tips] across sessions even without another save.
// Clear major_menu_page around doAutoSave so a reload always opens TopRoot, even if Rygar Edition is later turned off.
const char kTipSave[] = R"~(
    saved = 0;
    if (main::game.option.auto_save) {
        page = main::game.major_menu_page;
        main::game.major_menu_page = "";
        saved = doAutoSave(context, root, nil, 0);
        main::game.major_menu_page = page;
    }
    if (!saved) { main::game.setNeedSave(); }
)~";
const char kTipOpen[] = R"~(
    main::sound.play("ok");
    openConfirmDialog(context, 0, message);
    rygarTipSave(context, root);
)~";
const char kDelayTip[] = R"~(
    context.pushEvent(main::menu::MScriptEvent(context, GTmodeProject, "rygarTipOpen", [root, message]));
)~";
}

bool hal::rygar::TipsScript(std::string& d)
{
    std::string now = d;
    const Lines helpers{
        FunctionText("rygarTipSave", { "context", "root" }, kTipSave),
        FunctionText("rygarTipOpen", { "context", "root", "message" }, kTipOpen),
        FunctionText("rygarDelayTip", { "context", "root", "message" }, kDelayTip),
    };
    Function hall;
    if (!AddFunctions(now, { "GTmodeProject" }, helpers, false) ||
        !Find(now, "onActivate", "you cannot play GTW", hall))
        return false;
    const size_t answered = After(now, hall, kVariablePush, Word(1) + Text("result") + Word(18), kPop); // result = EventInfoDialog::open(context, event_info);
    if (!InsertText(now, "onActivate", "you cannot play GTW", answered, { { "context", 0 }, { "result", 18 } }, kEnter) ||
        !Find(now, "onInitialize", "page_title|last_select_index", hall) ||
        !InsertText(now, "onInitialize", "page_title|last_select_index", hall.list.size() - 1, { { "context", 0 } }, kBack))
        return false;
    d.swap(now);
    return true;
}
