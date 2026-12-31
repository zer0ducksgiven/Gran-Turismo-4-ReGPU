// The testing panel (debug_panel.h). The buttons only leave requests here; the game takes them on its own thread
// (gt4_debug_take, from src/game/runtime/used_lots.c, once a frame; gold cheats via synthetic keysym 0xF801..0xF805
// handled in GTmodeProject's script) and reports its credits and day back.
#include "hal/debug_panel.h"
#include "hal/backfire.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "hal/auction.h"
#include "hal/game_abi.h"
#include "hal/script_patch.h"
#include "hal/used_lots.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
std::mutex g_m;
bool g_open = false;
char g_note[96] = "Click a button. F8 closes this.";
int g_flash = -1;
ULONGLONG g_flashUntil = 0;
std::atomic<uint32_t> g_version{ 1 };
std::atomic<int> g_money{ 0 }, g_days{ 0 };
std::atomic<int> g_credits{ -1 }, g_day{ -1 };
std::atomic<int> g_goldKey{ 0 };
// where the renderer put the panel
struct Placed { int x = 0, y = 0, w = 0, h = 0, backW = 0, backH = 0; float scale = 1; } g_at;

enum : int
{
    kKeyGoldRace = 0xF801,
    kKeyGoldChamp = 0xF802,
    kKeyGoldEvent = 0xF803,
    kKeyGoldLicenseTest = 0xF804,
    kKeyGoldLicenseAll = 0xF805,
};

void Note(const char* text)
{
    snprintf(g_note, sizeof g_note, "%s", text);
    g_version++;
}

// 1 234 567 as "1,234,567"
void Commas(char* out, size_t n, long long v)
{
    char d[32];
    snprintf(d, sizeof d, "%lld", v < 0 ? -v : v);
    const int len = int(strlen(d));
    size_t o = 0;
    if (v < 0 && o + 1 < n)
        out[o++] = '-';
    for (int i = 0; i < len && o + 1 < n; i++)
    {
        if (i && (len - i) % 3 == 0 && o + 1 < n)
            out[o++] = ',';
        out[o++] = d[i];
    }
    out[o] = 0;
}

void Press(int button)
{
    char b[96];
    switch (button)
    {
    case 0:
    case 1:
    {
        const int add = button ? 1000000 : 100000;
        g_money += add;
        char c[32];
        Commas(c, sizeof c, add);
        snprintf(b, sizeof b, "Adding %s Cr (shows on the next page)", c);
        Note(b);
        break;
    }
    case 2:
        g_days += 1;
        Note("A day passes (shows on the next page)");
        break;
    case 3:
        g_days += 7;
        Note("A week passes (shows on the next page)");
        break;
    case 4:
        Note(hal::UsedLotsReroll() ? "New used car mix: leave and re-enter the lot"
                                   : "The used lots are GT4's own (Z-tune's random lots are off)");
        break;
    case 5:
    {
        static const int odds[] = { 1, 2, 4, 8, 16 };
        const int now = hal::UsedLotsTunedOdds();
        int next = odds[0];
        for (int i = 0; i < 5; i++)
            if (odds[i] == now)
                next = odds[(i + 1) % 5];
        hal::UsedLotsSetTunedOdds(next);
        snprintf(b, sizeof b, next == 1 ? "Every used car comes tuned (re-enter the lot)" : "1 used car in %d comes tuned (re-enter the lot)", next);
        Note(b);
        break;
    }
    case 6:
        hal::AuctionReroll();
        Note("New Auction mix: leave and re-enter the Auction");
        break;
    case 7:
    {
        const int next = (hal::AuctionRivals() + 1) % 3;
        hal::AuctionSetRivals(next);
        Note(next == 0 ? "Auction rivals: none (every first bid wins)" : next == 1 ? "Auction rivals: as normal" : "Auction rivals: keen");
        break;
    }
    case 8:
    {
        static const char* const names[] = { "Backfires: GT4's own, one bang each", "Backfires: GT4's bangs, one a flash", "Backfires: the new sounds" };
        const int next = (hal::BackfireSoundMode() + 1) % 3;
        hal::BackfireSoundSetMode(next);
        Note(names[next]);
        break;
    }
    case 9:
        hal::AuctionSetDealAlways(!hal::AuctionDealAlways());
        Note(hal::AuctionDealAlways() ? "A good deal every week: leave and re-enter the Auction" : "Good deals as normal: leave and re-enter the Auction");
        break;
    case 10:
        g_goldKey.store(kKeyGoldRace, std::memory_order_release);
        Note("Applying...");
        break;
    case 11:
        g_goldKey.store(kKeyGoldChamp, std::memory_order_release);
        Note("Applying...");
        break;
    case 12:
        g_goldKey.store(kKeyGoldEvent, std::memory_order_release);
        Note("Applying...");
        break;
    case 13:
        g_goldKey.store(kKeyGoldLicenseTest, std::memory_order_release);
        Note("Applying...");
        break;
    case 14:
        g_goldKey.store(kKeyGoldLicenseAll, std::memory_order_release);
        Note("Applying...");
        break;
    case 15:
        g_open = false;
        g_version++;
        break;
    }
    Log("debug panel: button %d", button);
}

// the panel's rows, in its own pixels at scale 1 (boot_screen.cpp draws it to the same numbers)
constexpr float kTop = 74, kRow = 38, kButtonH = 31;

// Adhoc script hooks for the five gold actions (GTmodeProject). Uses GT4's own race_record, MRaceData::getPrize /
// getPrizeGC, calendar, and PresentRoot::makeEntitledPresentListByProject so credits, trophies, total prize money,
// license certificates and prize cars are all awarded normally and immediately.
bool GoldScript(std::string& d)
{
    using namespace hal::script;
    const Lines helpers{
        FunctionText("debugFinishGold", { "context", "page", "msg" }, R"AD(
            global cached_achievement = nil;
            global cached_aspec_score = nil;
            main::menu::MUtility::GetFormatString("@debug", "note|" + msg);
            main::sound.play("ok");
            list = PresentRoot::makeEntitledPresentListByProject();
            if (list != nil) {
                if (list.size > 0) {
                    PresentRoot::current_list = list;
                    PresentRoot::from_page = page;
                    start_page(context, PresentRoot);
                    return 1;
                }
            }
            start_page(context, page);
            return 1;
        )AD"),
        FunctionText("debugPay", { "cr" }, R"AD(
            if (cr > 0) {
                main::game.incMoney(cr);
                main::menu::MUtility::GetFormatString("@debug", "prize|" + cr.toString());
            }
            return cr;
        )AD"),
        FunctionText("debugGoldSub", { "code", "spotNow" }, R"AD(
            unit = main::game.race_record.getUnit(code);
            if (unit == nil) { return 0; }
            unit.update("event", "1");
            if (spotNow == 1) {
                unit.spot_result = "1";
                unit.present_result = "NONE";
            } else {
                unit.present_result = "1";
            }
            main::game.calendar.putRunRaceEvent(code, unit.result, nil, 10000);
            race = main::menu::MRaceData(code);
            return debugPay(race.getPrize(0));
        )AD"),
        FunctionText("debugGoldChampCode", { "context", "page", "champ" }, R"AD(
            total = 0;
            subs = extractSubRaceCode(champ);
            if (subs != nil) {
                i = 0;
                while (i < subs.size) {
                    total = total + debugGoldSub(subs[i], 1);
                    i = i + 1;
                }
            }
            cunit = main::game.race_record.getUnit(champ);
            if (cunit != nil) {
                cunit.update("event", "1");
                cunit.present_result = "1";
                main::game.calendar.putRunRaceEvent(champ, cunit.result, nil, 10000);
                gc = main::menu::MRaceData(champ).getPrizeGC();
                total = total + debugPay(gc);
            }
            msg = "Golded championship (+" + main::menu::MUtility::GetMoneyString(total) + " Cr)";
            global cached_achievement = nil;
            global cached_aspec_score = nil;
            main::menu::MUtility::GetFormatString("@debug", "note|" + msg);
            main::sound.play("ok");
            list = PresentRoot::makeEntitledPresentListByProject();
            if (cunit != nil) { cunit.present_result = "NONE"; }
            if (list != nil) {
                if (list.size > 0) {
                    PresentRoot::current_list = list;
                    PresentRoot::from_page = page;
                    start_page(context, PresentRoot);
                    return 1;
                }
            }
            start_page(context, page);
            return 1;
        )AD"),
        FunctionText("debugGoldEventCode", { "context", "page", "ev" }, R"AD(
            if (isChampionship(ev)) { return debugGoldChampCode(context, page, ev); }
            subs = extractSubRaceCode(ev);
            if (subs == nil) {
                main::sound.play("disable");
                main::menu::MUtility::GetFormatString("@debug", "note|No races found for event");
                return 1;
            }
            if (subs.size == 0) {
                main::sound.play("disable");
                main::menu::MUtility::GetFormatString("@debug", "note|No races found for event");
                return 1;
            }
            total = 0;
            i = 0;
            while (i < subs.size) {
                total = total + debugGoldSub(subs[i], 0);
                i = i + 1;
            }
            msg = "Golded event (+" + main::menu::MUtility::GetMoneyString(total) + " Cr)";
            global cached_achievement = nil;
            global cached_aspec_score = nil;
            main::menu::MUtility::GetFormatString("@debug", "note|" + msg);
            main::sound.play("ok");
            list = PresentRoot::makeEntitledPresentListByProject();
            i = 0;
            while (i < subs.size) {
                u = main::game.race_record.getUnit(subs[i]);
                if (u != nil) {
                    u.spot_result = "1";
                    u.present_result = "NONE";
                }
                i = i + 1;
            }
            if (list != nil) {
                if (list.size > 0) {
                    PresentRoot::current_list = list;
                    PresentRoot::from_page = page;
                    start_page(context, PresentRoot);
                    return 1;
                }
            }
            start_page(context, page);
            return 1;
        )AD"),
        FunctionText("debugCourseFocus", {}, R"AD(
            code = nil;
            if (EventCourseRoot::menu_mode == 0) {
                item = EventCourseRoot.getFocusedWidget();
                if (item != nil) {
                    if (item.defined("racecode")) { code = item["racecode"]; }
                }
            } else {
                code = EventCourseRoot::last_select_race;
            }
            if (code == nil) { code = main::game.menuRef(1); }
            return code;
        )AD"),
        FunctionText("debugHallFocus", {}, R"AD(
            item = EventHallRoot.getFocusedWidget();
            if (item != nil) {
                if (item.defined("event_info")) {
                    ei = item["event_info"];
                    if (ei != nil) { return ei.race_code; }
                }
            }
            return nil;
        )AD"),
        FunctionText("debugGold", { "context", "key", "page" }, R"AD(
            if (key == 63489) {
                if (page != EventCourseRoot) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|Gold race: open an event and point at a race");
                    return 1;
                }
                code = debugCourseFocus();
                if (code == nil) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|No race under cursor");
                    return 1;
                }
                if (isChampionship(code)) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|Cursor is on championship; use Gold championship");
                    return 1;
                }
                cr = debugGoldSub(code, 0);
                msg = "Golded race (+" + main::menu::MUtility::GetMoneyString(cr) + " Cr)";
                global cached_achievement = nil;
                global cached_aspec_score = nil;
                main::menu::MUtility::GetFormatString("@debug", "note|" + msg);
                main::sound.play("ok");
                list = PresentRoot::makeEntitledPresentListByProject();
                u = main::game.race_record.getUnit(code);
                if (u != nil) {
                    u.spot_result = "1";
                    u.present_result = "NONE";
                }
                if (list != nil) {
                    if (list.size > 0) {
                        PresentRoot::current_list = list;
                        PresentRoot::from_page = page;
                        start_page(context, PresentRoot);
                        return 1;
                    }
                }
                start_page(context, page);
                return 1;
            }
            if (key == 63490) {
                champ = nil;
                if (page == EventCourseRoot) {
                    code = debugCourseFocus();
                    if (code != nil) {
                        if (isChampionship(code)) {
                            champ = code;
                        } else {
                            if (getSeriesRaceCount(code) > 0) {
                                champ = code.substr(0, code.size - 2) + "00";
                            }
                        }
                    }
                }
                if (page == EventHallRoot) {
                    code = debugHallFocus();
                    if (code != nil) {
                        if (isChampionship(code)) { champ = code; }
                    }
                }
                if (champ == nil) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|Cursor is not on a championship");
                    return 1;
                }
                return debugGoldChampCode(context, page, champ);
            }
            if (key == 63491) {
                ev = nil;
                if (page == EventHallRoot) { ev = debugHallFocus(); }
                if (page == EventCourseRoot) { ev = main::game.menuRef(1); }
                if (ev == nil) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|Gold event: point cursor at an event");
                    return 1;
                }
                return debugGoldEventCode(context, page, ev);
            }
            if (key == 63492) {
                if (page != LicenseDetailRoot) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|Gold license test: open a license and point at a test");
                    return 1;
                }
                fw = LicenseDetailRoot.getFocusedWidget();
                code = nil;
                if (fw != nil) {
                    if (fw.defined("license")) { code = fw["license"]; }
                }
                if (code == nil) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|No license test under cursor");
                    return 1;
                }
                unit = main::game.race_record.getUnit(code);
                if (unit == nil) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|No license record for test");
                    return 1;
                }
                unit.update("license", "gold");
                main::game.calendar.putRunLicenseEvent("jp" + code, unit.result, "", 10000);
                return debugFinishGold(context, LicenseDetailRoot, "Golded license test " + code);
            }
            if (key == 63493) {
                cat = nil;
                if (page == LicenseRoot) {
                    fw = LicenseRoot.getFocusedWidget();
                    if (fw != nil) { cat = fw.name; }
                }
                if (page == LicenseDetailRoot) { cat = LicenseDetailRoot::current_category; }
                ok = 0;
                if (cat == "l0b") { ok = 1; }
                if (cat == "l0a") { ok = 1; }
                if (cat == "lib") { ok = 1; }
                if (cat == "lia") { ok = 1; }
                if (cat == "l0s") { ok = 1; }
                if (ok == 0) {
                    main::sound.play("disable");
                    main::menu::MUtility::GetFormatString("@debug", "note|Gold whole license: point cursor at a license");
                    return 1;
                }
                i = 0;
                while (i < 16) {
                    code = cat + "%04d".format(i + 1);
                    unit = main::game.race_record.getUnit(code);
                    if (unit != nil) {
                        unit.update("license", "gold");
                        main::game.calendar.putRunLicenseEvent("jp" + code, unit.result, "", 10000);
                    }
                    i = i + 1;
                }
                return debugFinishGold(context, page, "Golded whole license (" + cat + ")");
            }
            return 0;
        )AD"),
    };
    for (const std::string& fn : helpers)
        if (fn.empty())
            return false;
    std::string now = d;
    Function root;
    if (!Find(now, "", "GTmodeProject::HomeRoot", root) || !Insert(now, root, 2, [&](uint32_t, uint32_t) { return helpers; }, 0))
        return false;
    // Fallback hook on craft() (e.g. TopRoot, MissionRoot) so pressing a gold button elsewhere shows its helpful hint.
    if (!InsertText(now, "craft", "craft_index", 0, { { "context", 0 }, { "event", 1 }, { "func", 3 } }, R"AD(
            if (event.keysym >= 63489) {
                if (event.keysym <= 63493) {
                    return debugGold(context, event.keysym, nil);
                }
            })AD"))
        return false;
    const auto makeCraftKey = [](const char* pageName) {
        const std::string body =
            "if (event.keysym >= 63489) {\n"
            "    if (event.keysym <= 63493) {\n"
            "        debugGold(context, event.keysym, " + std::string(pageName) + ");\n"
            "        return 2;\n"
            "    }\n"
            "}\n"
            "if (craft(context, event, craft_command, doCraft)) { return 2; }\n"
            "return 0;\n";
        return FunctionText("onKeyPress", { "context", "event" }, body.c_str());
    };
    const std::string raceSelectKey = makeCraftKey("EventCourseRoot");
    const std::string licRootKey = makeCraftKey("LicenseRoot");
    const std::string licDetailKey = makeCraftKey("LicenseDetailRoot");
    // EventCourseRoot (catches ModeSelect and single-race events that skip RaceSelect)
    const std::string courseKey = FunctionText("onKeyPress", { "context", "event" }, R"AD(
            if (event.keysym >= 63489) {
                if (event.keysym <= 63493) {
                    debugGold(context, event.keysym, EventCourseRoot);
                    return 2;
                }
            }
            return 0;
        )AD");
    // EventHallRoot::ScrollBox::SelectBox (its stock onKeyPress is a bare "return 0;"; placing ours at its module end replaces it)
    const std::string hallKey = FunctionText("onKeyPress", { "context", "event" }, R"AD(
            if (event.keysym >= 63489) {
                if (event.keysym <= 63493) {
                    debugGold(context, event.keysym, EventHallRoot);
                    return 2;
                }
            }
            return 0;
        )AD");
    if (raceSelectKey.empty() || licRootKey.empty() || licDetailKey.empty() || courseKey.empty() || hallKey.empty() ||
        !AddFunctions(now, { "GTmodeProject", "EventCourseRoot" }, { courseKey }, false))
        return false;
    const auto insertBefore = [&](const char* known, std::initializer_list<const char*> nextMod, const std::string& fn) {
        Function all;
        if (!Find(now, "", known, all))
            return false;
        const size_t next = ModuleAt(now, all, nextMod);
        if (next >= all.list.size() || next < 2 || all.list[next - 1].op != kSetState)
            return false;
        const size_t at = next - (all.list[next - 2].op == kNop ? 2 : 1);
        return Insert(now, all, at, [&](uint32_t, uint32_t) { return Lines{ fn }; }, 0);
    };
    if (!insertBefore("GTmodeProject::EventHallRoot::ScrollBox::SelectBox", { "GTmodeProject", "EventHallRoot", "hidden", "EventItem" }, hallKey) ||
        !insertBefore("GTmodeProject::EventCourseRoot::RaceSelect::ScrollBox::SelectBox", { "GTmodeProject", "EventCourseRoot", "ModeSelect", "ScrollBox", "SelectBox" }, raceSelectKey) ||
        !insertBefore("GTmodeProject::LicenseRoot", { "GTmodeProject", "LicenseRoot", "l0b" }, licRootKey) ||
        !insertBefore("GTmodeProject::LicenseDetailRoot", { "GTmodeProject", "LicenseDetailRoot", "Pane", "l0001" }, licDetailKey))
        return false;
    d.swap(now);
    return true;
}

constexpr hal::script::Patch kDebugPatches[] = {
    { "projects/gtmode/gtmode.adc", "Debug panel gold cheats", GoldScript, "" },
};
}

bool hal::DebugPanelEnabled()
{
    static const bool on = [] {
        const char* e = getenv("GT4_DEBUG_PANEL");
        const bool v = e ? atoi(e) != 0 : GetSettings().debugPanel;
        if (v)
            Log("debug panel: on (F8)");
        return v;
    }();
    return on;
}

bool hal::DebugPanelOpen()
{
    std::lock_guard lock(g_m);
    return g_open;
}

void hal::DebugPanelToggle()
{
    if (!DebugPanelEnabled())
        return;
    std::lock_guard lock(g_m);
    g_open = !g_open;
    g_version++;
    Log("debug panel: %s", g_open ? "open" : "closed");
}

void hal::DebugPanelGet(DebugPanelView& v)
{
    std::lock_guard lock(g_m);
    const int credits = g_credits, day = g_day;
    if (credits < 0)
        snprintf(v.status, sizeof v.status, "Credits and day show once a GT Mode page loads");
    else
    {
        char c[32];
        Commas(c, sizeof c, credits);
        snprintf(v.status, sizeof v.status, "%s Cr   Day %d (week %d)", c, day, day / 7);
    }
    snprintf(v.note, sizeof v.note, "%s", g_note);
    const int odds = UsedLotsTunedOdds();
    const char* labels[kDebugButtons] = {
        "+100,000 Cr", "+1,000,000 Cr", "Next day", "Next week", "New used car mix", nullptr, "New Auction mix",
        nullptr, nullptr, nullptr,
        "Gold race (cursor)", "Gold championship (cursor)", "Gold event (cursor)",
        "Gold license test (cursor)", "Gold whole license (cursor)",
        "Close (F8)"
    };
    for (int i = 0; i < kDebugButtons; i++)
        if (labels[i])
            snprintf(v.labels[i], sizeof v.labels[i], "%s", labels[i]);
    if (odds == 1)
        snprintf(v.labels[5], sizeof v.labels[5], "Tuned used cars: all");
    else
        snprintf(v.labels[5], sizeof v.labels[5], "Tuned used cars: 1 in %d", odds);
    static const char* const rivals[] = { "none", "normal", "keen" };
    snprintf(v.labels[7], sizeof v.labels[7], "Auction rivals: %s", rivals[AuctionRivals()]);
    static const char* const sounds[] = { "Backfire sound: GT4", "Backfire sound: GT4 synced", "Backfire sound: new" };
    snprintf(v.labels[8], sizeof v.labels[8], "%s", sounds[BackfireSoundMode()]);
    snprintf(v.labels[9], sizeof v.labels[9], "Auction deal: %s", AuctionDealAlways() ? "every week" : "1 week in 10");
    if (g_flash >= 0 && GetTickCount64() > g_flashUntil)
        g_flash = -1, g_version++;
    v.flash = g_flash;
    v.version = g_version;
}

void hal::DebugPanelPlaced(int x, int y, int w, int h, float scale, int backW, int backH)
{
    std::lock_guard lock(g_m);
    g_at = { x, y, w, h, backW, backH, scale };
}

namespace
{
// the button under (x, y) of a w x h client area: -1 off the buttons, -2 off the panel
int ButtonAt(int x, int y, int w, int h)
{
    if (!g_open || !g_at.w || !w || !h)
        return -2;
    const float bx = float(x) * g_at.backW / w, by = float(y) * g_at.backH / h;
    if (bx < g_at.x || by < g_at.y || bx >= g_at.x + g_at.w || by >= g_at.y + g_at.h)
        return -2;
    const float ly = (by - g_at.y) / g_at.scale - kTop;
    if (ly < 0)
        return -1;
    const int row = int(ly / kRow);
    if (row >= hal::kDebugButtons || ly - row * kRow > kButtonH)
        return -1;
    return row;
}
}

bool hal::DebugPanelHit(int x, int y, int w, int h)
{
    std::lock_guard lock(g_m);
    return ButtonAt(x, y, w, h) != -2;
}

bool hal::DebugPanelClick(int x, int y, int w, int h)
{
    std::lock_guard lock(g_m);
    const int b = ButtonAt(x, y, w, h);
    if (b == -2)
        return false;
    if (b >= 0)
    {
        g_flash = b, g_flashUntil = GetTickCount64() + 250;
        Press(b);
    }
    return true;
}

bool hal::DebugPanelPress(int button)
{
    if (!DebugPanelEnabled() || button < 0 || button >= kDebugButtons)
        return false;
    std::lock_guard lock(g_m);
    g_flash = button, g_flashUntil = GetTickCount64() + 250;
    Press(button);
    return true;
}

int hal::DebugPanelTakeKey()
{
    if (!DebugPanelEnabled())
        return 0;
    return g_goldKey.exchange(0, std::memory_order_acq_rel);
}

bool hal::DebugPanelScript(const char* path, std::string& text)
{
    if (!DebugPanelEnabled())
        return false;
    return script::Apply(path, text, kDebugPatches, "debug panel", nullptr, [](const script::Patch&) { return std::string(); });
}

std::vector<std::string> hal::DebugPanelFiles()
{
    if (!DebugPanelEnabled())
        return {};
    return { "projects/gtmode/gtmode.adc" };
}

// The game's side (src/game/runtime/used_lots.c): credits to add and days to pass, each taken once;
// and what it has now, for the panel's top line.
extern "C" int GT4_GAME_ABI gt4_debug_take(int which)
{
    if (!hal::DebugPanelEnabled())
        return 0;
    return (which ? g_days : g_money).exchange(0);
}
extern "C" void GT4_GAME_ABI gt4_debug_status(int credits, int day)
{
    if (!hal::DebugPanelEnabled())
        return;
    const bool changed = g_credits.exchange(credits) != credits;
    if (g_day.exchange(day) != day || changed)
        g_version++;
}
extern "C" void GT4_GAME_ABI gt4_debug_note_host(const char* text)
{
    if (!hal::DebugPanelEnabled() || !text)
        return;
    std::lock_guard lock(g_m);
    Note(text);
    Log("debug panel: %s", text);
}
