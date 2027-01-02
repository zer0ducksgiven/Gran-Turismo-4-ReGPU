// The challenge run's changes to the menus (script_patch.h). Every one does nothing while no run is on.
#include "hal/challenge.h"

#include <algorithm>
#include <cstring>
#include <tuple>

#include "hal/map_icon.h"
#include "hal/menu_text.h"
#include "hal/run_art.h"
#include "hal/course_photos.h"
#include "hal/mod_car4.h"
#include "hal/run_core.h"
#include "hal/run_models.h"
#include "hal/script_patch.h"
#include "hal/vspec.h"
#include "host/log.h"

namespace
{
using namespace hal::script;

// The title menu's entry, under Gran Turismo Mode and in its lettering
bool TitleEntry(std::string& t)
{
    return AddChild(t, { "TopRoot", "hidden" }, Node("Composite", Box("Challenge", "0 0 320 24", "has_script digit {1}\n" + Children({
        Node("TextFace", "name string {\"label\"}\nskew vector {-16 0}\nfont string {\"hb_24\"}\nscale_x digit {0.9}\nscale_y digit {0.9}\nshadow digit {2}\ntext string {\"Carzlocke\"}\n") }))));
}
bool TitleScript(std::string& d)
{
    std::string now = d;
    // coming to the title menu ends a run's hold on the career; then the entry goes in the list
    if (!InsertText(now, "onInitialize", "button_list|SelectBox", 0, {}, R"(
            main::menu::MUtility::GetFormatString("@synth", "run:leave");
            runHas = 0;
            runI = 0;
            runList = [];
            while (runI < button_list.size) {
                runButton = button_list[runI];
                runList.push(runButton);
                if (runButton.name == "Challenge") { runHas = 1; }
                if (runButton.name == "GTmode") { runList.push(hidden::Challenge); }
                runI = runI + 1;
            }
            if (runHas == 0) { global button_list = runList; }
        )"))
        return false;
    const Lines entry{
        FunctionText("onFocusEnter", { "context", "event" }, R"(
            event.widget.actor.out = 0;
            event.widget["label"].actor.out = 0;
        )"),
        FunctionText("onFocusLeave", { "context", "event" }, R"(
            event.widget.actor.out = 1;
            event.widget["label"].actor.out = 1;
        )"),
        FunctionText("onActivate", { "context", "event", "item" }, R"(
            global timeout_enable = 0;
            how = main::menu::MUtility::GetFormatString("@synth", "run:enter");
            if (how == "") {
                main::sound.play("disable");
                global timeout_enable = 1;
                return 2;
            }
            main::sound.play("return");
            if (how == "load") {
                manager = main::menu::MMemoryCardManager("MODE_LOAD_GAME");
                startMcWatcher(context, manager);
                setProgress(context, manager.progress);
                openProgressDialog(context, translateMc(context, "now_loading"));
                r = manager.getNewFile().load(manager);
                closeProgressDialog(context);
                endMcWatcher();
                if (r != "OK") {
                    main::menu::MUtility::GetFormatString("@synth", "run:leave");
                    openConfirmDialog(context, 2, "Your Carzlocke run can't be read.");
                    global timeout_enable = 1;
                    return 2;
                }
                manager.clearAutoSaveDisabled();
                main::menu::MMemoryCardManager::setExistValidGameData(1);
                main::menu::MUtility::GetFormatString("@synth", "run:loaded");
                main::game.next_menu_project = "gtmode";
                main::game.next_menu_arg = "";
                main::game.major_menu_project = "gtmode";
                main::game.major_menu_page = "RunMenu";
                start_page(context, nil);
                return 2;
            }
            manager = main::menu::MMemoryCardManager("MODE_SAVE_GAME");
            startMcWatcher(context, manager);
            setProgress(context, manager.progress);
            openProgressDialog(context, translateMc(context, "now_saving"));
            r = manager.getNewFile().saveNew(manager, translateMc(context, "FILENAME|game_data"));
            closeProgressDialog(context);
            endMcWatcher();
            if (r != "OK") {
                main::menu::MUtility::GetFormatString("@synth", "run:leave");
                openConfirmDialog(context, 2, "Your Carzlocke run can't be saved.");
                global timeout_enable = 1;
                return 2;
            }
            manager.clearAutoSaveDisabled();
            main::menu::MMemoryCardManager::setExistValidGameData(1);
            main::game.next_menu_project = "gtmode";
            main::game.next_menu_arg = "";
            main::game.major_menu_project = "gtmode";
            main::game.major_menu_page = "RunMenu";
            start_page(context, nil);
            return 2;
        )") };
    if (!AddFunctions(now, { "ArcadeProject", "TopRoot", "hidden", "Challenge" }, entry, true, { "ArcadeProject", "TopRoot", "hidden", "ReplayTheater" }))
        return false;
    d.swap(now);
    return true;
}

// No second try after a race: its result stands
bool NoRetry(std::string& d)
{
    const char* known = "AfterRoot|default_quick";
    Function f;
    return InsertText(d, "onInitialize", known, 0, {}, R"(
            AfterRoot::Buttons::Start.visible = main::menu::MUtility::GetFormatString("@synth", "run:on") != "1";
        )") && Find(d, "onInitialize", known, f) && InsertText(d, "onInitialize", known, f.list.size() - 1, {}, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "run:on") == "1") { AfterRoot.setFocus(AfterRoot::Buttons::Exit); }
        )");
}

#define ASK(x) "main::menu::MUtility::GetFormatString(\"@synth\", \"run:p|" x
#define ARG(n) "main::menu::MUtility::GetFormatString(\"@synth\", \"run:arg|" #n "\")"
#define RUNS "main::menu::MUtility::GetFormatString(\"@synth\", \"run:on\") == \"1\""
constexpr int kNodeCount = run::kSteps * run::kLanes + 1, kWayCount = int(std::size(run_art::kWays));

// ---- the run's pages: its map in the World Map's manner, the race's card over the course's photo, and the pop-ups
std::string Words(const std::string& name, int x, int y, int w, int h, int align, const char* colour, const char* font, double scale, const std::string& more = "")
{
    namespace m = menu_text;
    char size[80];
    snprintf(size, sizeof size, " scale_x digit {%.2f}\n scale_y digit {%.2f}\n", scale, scale);
    return m::Node("TextFace", m::Name(name) + m::Rect(x, y, w, h) + " text_color RGBA {" + colour + "}\n font string {\"" + font + "\"}\n align digit {" + std::to_string(align) + "}\n" + size + more);
}
std::string Round(const std::string& name, int x, int y, int w, int h, const char* colour)
{
    namespace m = menu_text;
    return m::Frame(m::Name(name) + m::Rect(x, y, w, h) + m::Color({ colour }), { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_L2", DW "4R_R2" }, 4, 4);
}
std::string Model(const char* path, const std::string& box, int turn) // a 3D icon, lit and seen as the World Map's
{
    const hal::MapIcon none{ "", "", kGavel, false };
    const hal::MapLook look{ box, path, turn };
    return hal::MapFace(none, look, look);
}
std::string MapPage()
{
    namespace m = menu_text;
    // GT4's World Map, all of it, a little darker towards the foot
    std::vector<std::string> in{ m::ColorFace("ground", m::Rect(0, 0, 640, 480), { "212 212 212 255" }) };
    for (int i = 0; i < 16; i++)
        in.push_back(m::Node("ImageFace", m::Name("land" + std::to_string(i)) + m::Rect(160 * (i % 4), 120 * (i / 4), 160, 120) + " image_path string {\"image/gtmode/map/2005map" + std::to_string(i + 1) + ".png\"}\n"));
    in.push_back(m::ColorFace("haze", m::Rect(0, 0, 640, 480), { "255 255 255 90", "255 255 255 90", "255 255 255 50", "255 255 255 50" }));
    // the ways: faint, or in ink where the run has been, or gold where it can go
    for (const auto& [kind, colour] : { std::pair{ "a", "60 60 66 105" }, std::pair{ "b", "46 44 48 255" }, std::pair{ "c", "214 138 0 255" } })
        for (const run_art::Way& w : run_art::kWays)
        {
            const std::string n = std::to_string(w.step) + std::to_string(w.from) + std::to_string(w.to);
            in.push_back(m::Node("ImageFace", m::Name("W" + n + kind) + " visible digit {0}\n" + m::Rect(w.x, w.y, w.w, w.h) + m::Color({ colour }) + " image_path string {\"image/run/way" + n + ".png\"}\n"));
        }
    const auto stop = [&](const std::string& name, run_art::Spot at, int w, int h, int foot) {
        in.push_back(m::Node("Composite", m::Name(name) + " can_focus digit {1}\n tooltip digit {1}\n" + m::Rect(at.x - w / 2, at.y - foot, w, h) + " tooltip_key string {\"Choose the next stop, or press SELECT to start a new run.\"}\n" +
            m::Children({ m::Node("ImageFace", m::Name("open") + " visible digit {0}\n" + m::Rect(w / 2 - w * 42 / 72, foot - w * 18 / 72, w * 84 / 72, w * 40 / 72) + m::Color({ "240 160 0 255" }) + " image_path string {\"image/run/ring.png\"}\n"),
                m::Node("ImageFace", m::Name("done") + " visible digit {0}\n" + m::Rect(w / 2 - w * 40 / 72, foot - w * 17 / 72, w * 80 / 72, w * 38 / 72) + m::Color({ "46 44 48 255" }) + " image_path string {\"image/run/done.png\"}\n"),
                Model("", "0 0 " + std::to_string(w) + " " + std::to_string(h), 25) })));
    };
    for (int s = 0; s < run::kSteps; s++)
        for (int l = 0; l < run::kLanes; l++)
            stop("N" + std::to_string(s) + std::to_string(l), run_art::kNodes[s][l], 72, 59, 48);
    stop("Boss", run_art::kBoss, 112, 92, 74);
    in.push_back(m::Node("Composite", m::Name("Garage") + " can_focus digit {1}\n tooltip digit {1}\n" + m::Rect(504, 326, 66, 82) + " tooltip_key string {\"Change cars, or sell one.\"}\n" +
        m::Children({ Model("", "-3 2 72 58.9", 30), Words("label", 0, 58, 66, 22, 4, "40 40 44 255", "hb_24", 0.62, " text string {\"Garage\"}\n") })));
    in.push_back(m::Node("Composite", m::Name("Memorial") + " can_focus digit {1}\n tooltip digit {1}\n" + m::Rect(570, 326, 66, 82) + " tooltip_key string {\"The cars that were lost, in every run.\"}\n" +
        m::Children({ Model("", "-3 2 72 58.9", 20), Words("label", 0, 58, 66, 22, 4, "40 40 44 255", "hb_24", 0.62, " text string {\"Memorial\"}\n") })));
    in.push_back(m::Node("Composite", m::Name("Pin") + m::Rect(0, 0, 44, 36) + m::Children({ Model("image/run/pin.mdl", "0 0 44 36", 0) })));
    // the head: stage, limit, how it goes
    in.push_back(m::ColorFace("head_back", m::Rect(0, 47, 640, 26), { "20 20 24 170", "20 20 24 170", "20 20 24 120", "20 20 24 120" }));
    in.push_back(Words("head0", 22, 49, 200, 22, 3, "255 255 255 255", "hb_24", 0.72));
    in.push_back(Words("head1", 220, 49, 200, 22, 4, "255 206 110 255", "hb_24", 0.72));
    in.push_back(Words("head2", 398, 49, 220, 22, 5, "226 226 230 255", "hm_16", 0.85));
    // the foot: the stop looked at, and the garage
    in.push_back(Round("foot", 14, 342, 486, 92, "20 20 24 205"));
    in.push_back(m::Node("ImageFace", m::Name("chart") + " visible digit {0}\n cache digit {0}\n" + m::Rect(24, 346, 86, 84)));
    in.push_back(Words("D0", 122, 347, 368, 26, 3, "255 206 110 255", "hb_24", 0.85));
    in.push_back(Words("D1", 122, 373, 368, 20, 3, "255 255 255 255", "hm_16", 1.0));
    in.push_back(Words("D2", 122, 392, 368, 18, 3, "226 226 230 255", "hm_16", 0.88));
    in.push_back(Words("D3", 122, 410, 368, 18, 3, "190 190 198 255", "hm_16", 0.85));
    return m::Node("Composite", m::Name("Pane") + m::Rect(0, 0, 640, 480) + m::Children(in));
}
std::string RacePage()
{
    namespace m = menu_text;
    std::vector<std::string> in{ m::ColorFace("ground", m::Rect(0, 0, 640, 480), { "28 30 36 255" }), m::Node("ImageFace", m::Name("photo") + m::Rect(0, 0, 640, 480) + " visible digit {0}\n cache digit {0}\n"),
        m::ColorFace("shade", m::Rect(0, 0, 640, 130), { "0 0 0 190", "0 0 0 190", "0 0 0 0", "0 0 0 0" }), m::ColorFace("shade2", m::Rect(0, 210, 640, 270), { "0 0 0 0", "0 0 0 0", "0 0 0 225", "0 0 0 225" }),
        Words("title", 24, 54, 592, 20, 3, "255 206 110 255", "hb_24", 0.8, " shadow digit {2}\n"), Words("course", 24, 74, 592, 34, 3, "255 255 255 255", "hb_24", 1.25, " shadow digit {2}\n"),
        Round("chart_back", 24, 246, 150, 146, "20 20 24 190"), m::Node("ImageFace", m::Name("chart") + " visible digit {0}\n cache digit {0}\n" + m::Rect(30, 252, 138, 134)), Round("facts", 182, 246, 434, 146, "20 20 24 190") };
    const char* const what[] = { "Race", "To survive", "Pays", "Cars", "Weather", "Twist" };
    for (int i = 0; i < 6; i++)
    {
        const int y = 247 + 15 * i;
        in.push_back(Words("K" + std::to_string(i), 194, y, 90, 18, 3, "168 168 178 255", "hm_16", 0.88, std::string(" text string {\"") + what[i] + "\"}\n"));
        in.push_back(Words("V" + std::to_string(i), 286, y, 322, 18, 3, i == 1 ? "255 206 110 255" : "255 255 255 255", "hm_16", 0.95));
    }
    in.push_back(m::ColorFace("rule", m::Rect(194, 345, 410, 1), { "255 255 255 60" }));
    in.push_back(Words("car", 194, 348, 412, 22, 3, "255 255 255 255", "hb_24", 0.75));
    in.push_back(Words("state", 194, 370, 230, 18, 3, "200 200 208 255", "hm_16", 0.85));
    in.push_back(Words("why", 404, 370, 204, 18, 5, "255 120 96 255", "hm_16", 0.85));
    in.push_back(m::Button("Start", "Start the race", "Win or lose, there is no second try.", 24, 402, 210));
    in.push_back(m::Button("Garage", "Garage", "Take another car.", 242, 402, 180));
    in.push_back(m::Button("Back", "Back to the map", "Look at the other ways.", 430, 402, 186));
    return m::Node("Composite", m::Name("Pane") + m::Rect(0, 0, 640, 480) + m::Children(in));
}
std::string PopPage()
{
    namespace m = menu_text;
    std::vector<std::string> in{ m::ColorFace("dim", m::Rect(0, 0, 640, 480), { "0 0 0 150" }), Round("shadow", 78, 62, 492, 344, "0 0 0 110"), Round("paper", 72, 54, 496, 346, "238 236 230 255"),
        m::Node("ImageFace", m::Name("left") + m::Rect(80, 62, 240, 220) + " cache digit {0}\n"), m::Node("ImageFace", m::Name("right") + m::Rect(320, 62, 240, 220) + " cache digit {0}\n"),
        Words("title", 88, 287, 464, 26, 3, "150 26 22 255", "hb_24", 0.95), Words("text0", 88, 313, 464, 20, 3, "44 44 50 255", "hm_16", 0.98), Words("text1", 88, 332, 464, 20, 3, "44 44 50 255", "hm_16", 0.98),
        m::Button("R0", "", "", 88, 359, 226), m::Button("R1", "", "", 326, 359, 226) };
    return m::Node("Composite", m::Name("Pane") + m::Rect(0, 0, 640, 480) + m::Children(in));
}
bool PageLayout(std::string& t)
{
    std::string pages;
    int count = 0;
    for (const auto& [name, page, music] : { std::tuple{ "RunMenu", MapPage(), "MAP" }, std::tuple{ "RunRace", RacePage(), "keep" }, std::tuple{ "RunPop", PopPage(), "keep" } })
        pages += "RootWindow {\nname string {\"" + std::string(name) + "\"}\nhas_script digit {1}\n" + Children({ page }) + "bgm string {\"" + music + "\"}\n}\n", count++;
    // before GT Mode's own WheelPopup, pages more in the project's list
    const size_t at = t.find("name string {\"WheelPopup\"}"), start = at == std::string::npos ? at : t.rfind("RootWindow {", at), list = t.find("children [");
    if (start == std::string::npos || list == std::string::npos || list > start)
        return false;
    const size_t number = list + 10, end = t.find(']', number);
    const int n = atoi(&t[number]);
    t.insert(start, pages);
    t.replace(number, end - number, std::to_string(n + count));
    return true;
}
bool PageScript(std::string& d)
{
    const std::string nodes = std::to_string(kNodeCount), ways = std::to_string(kWayCount);
    const Lines map{
        FunctionText("onInitialize", { "context" }, R"(
            runSync(context);
            enterPage(context, RunMenu, "Carzlocke", 1);
            global runPlace = main::menu::MUtility::GetFormatString("@synth", "run:p|place");
            runBuild(context);
            runShow(context);
            context.pushEvent(main::menu::MScriptEvent(context, RunMenu, "runNext"));
        )"),
        FunctionText("onFinalize", { "context" }, "leavePage(context, RunMenu);"),
        // what happened since: money made and spent, cars lost, bought and sold
        FunctionText("runSync", { "context" }, (R"(
            garage = main::game.garage;
            main::game.money = )" ASK("sync|") R"(" + main::game.money).toInt();
            p = )" ASK("dead") R"(");
            while (p != "") {
                garage.delCar(p.toInt());
                )" ASK("buried|") R"(" + p);
                p = )" ASK("dead") R"(");
                global runDirty = 1;
            }
            cars = garage.pickup("all", "all", "all");
            i = 0;
            while (i < cars.size) {
                p = cars[i].getGarageIndex().toString();
                if ()" ASK("seen|") R"(" + p + "|" + cars[i].getCarLabel().toString()) == "stranger") {
                    garage.delCar(p.toInt());
                    global runDirty = 1;
                }
                i = i + 1;
            }
            )" ASK("counted") R"(");
            if (!garage.hasRidingCar()) {
                p = )" ASK("spare") R"(");
                if (p != "") {
                    car = main::menu::MCarGarage();
                    if (garage.popGarageCar(p.toInt(), car, main::menu::MMemoryCardManager("MODE_SAVE_GAME")) == "OK") { garage.setRidingCar(p.toInt(), car); }
                }
            }
            if (garage.hasRidingCar()) {
                car = garage.riding_car;
                car.updateCurrentStatus();
                )" ASK("riding|") R"(" + car.getGarageIndex().toString() + "|" + car.getCurrentPower().toString() + "|" + car.getCurrentWeight().toString());
            }
        )")),
        FunctionText("runBuild", { "context" }, (R"(
            bg = Pane::Garage["bg"];
            bg.setModelSetPath("image/run/garage.mdl", 1, 0, 0);
            bg.doInitialize(context);
            bg = Pane::Memorial["bg"];
            bg.setModelSetPath("image/run/wreath.mdl", 1, 0, 0);
            bg.doInitialize(context);
            k = 0;
            while (k < )" + nodes + R"() {
                )" ASK("node|") R"(" + k.toString());
                bg = Pane[)" ARG(0) R"(]["bg"];
                bg.setModelSetPath()" ARG(1) R"(, 1, 0, 0);
                bg.doInitialize(context);
                k = k + 1;
            }
        )").c_str()),
        FunctionText("runShow", { "context" }, (R"(
            k = 0;
            while (k < )" + nodes + R"() {
                )" ASK("node|") R"(" + k.toString());
                n = )" ARG(0) R"(;
                m = )" ASK("mark|") R"(" + n);
                Pane[n]["open"].visible = m == "1";
                Pane[n]["done"].visible = m == "2";
                Pane[n]["bg"].visible = m != "3";
                k = k + 1;
            }
            k = 0;
            while (k < )" + ways + R"() {
                )" ASK("way|") R"(" + k.toString());
                n = )" ARG(0) R"(;
                m = )" ARG(1) R"(;
                Pane[n + "a"].visible = m == "";
                Pane[n + "b"].visible = m == "2";
                Pane[n + "c"].visible = m == "1";
                k = k + 1;
            }
            )" ASK("pin") R"(");
            Pane::Pin.x = )" ARG(0) R"(.toInt() - 22;
            Pane::Pin.y = )" ARG(1) R"(.toInt() - 62;
            Pane::head0.text = )" ASK("head|0") R"(");
            Pane::head1.text = )" ASK("head|1") R"(");
            Pane::head2.text = )" ASK("head|2") R"(");
            runLines(context);
        )").c_str()),
        FunctionText("runLines", { "context" }, R"(
            Pane::D0.text = )" ASK("line|0") R"(");
            Pane::D0.adjustScale();
            t = )" ASK("line|1") R"(");
            if (t != "") { if (t.substr(0, 1) == "@") { t = context.translate(GTmodeProject, "CourseNameCaption", t.substr(1)); } }
            Pane::D1.text = t;
            Pane::D1.adjustScale();
            Pane::D2.text = )" ASK("line|2") R"(");
            Pane::D2.adjustScale();
            Pane::D3.text = )" ASK("line|3") R"(");
            Pane::D3.adjustScale();
            t = )" ASK("chart") R"(");
            Pane::chart.visible = t != "";
            if (t != "") { if (t != Pane::chart.image_path) {
                Pane::chart.from_disk = 1;
                Pane::chart.cache = 0;
                Pane::chart.image_path = t;
                Pane::chart.doInitialize(context);
            } }
        )"),
        // what is due before a stop can be chosen: pop-ups here, the rest on pages of its own
        FunctionText("runNext", { "context" }, R"(
            v = )" ASK("state") R"(");
            while (v != "map") {
                if (v == "auction") {
                    start_page(context, AuctionMenu);
                    return;
                }
                if (v == "pop") {
                    does = RunPop::open(context);
                    if (does == "car") {
                        runCar(context);
                        return;
                    }
                    if (does == "again") {
                        main::menu::MUtility::GetFormatString("@synth", "run:renew");
                        start_page(context, RunMenu);
                        return;
                    }
                    if (does == "away") {
                        runLeave(context);
                        return;
                    }
                    main::game.money = )" ASK("sync|") R"(" + main::game.money).toInt();
                    refreshMoney(RunMenu);
                    global runDirty = 1;
                }
                if (v == "lot") {
                    start_page(context, UsedCarRoot);
                    return;
                }
                if (v == "race") {
                    start_page(context, RunRace);
                    return;
                }
                if (v == "parts") {
                    runParts(context);
                    if ()" ASK("none") R"(") == "") {
                        start_page(context, TuningApplyRoot);
                        return;
                    }
                }
                v = )" ASK("state") R"(");
            }
            if ()" ASK("place") R"(") != runPlace) {
                start_page(context, RunMenu);
                return;
            }
            runShow(context);
            RunMenu.setFocus(Pane[)" ASK("first") R"(")]);
            if (runDirty == 1) {
                global runDirty = 0;
                doAutoSave(context, RunMenu, nil, 0);
            }
        )"),
        FunctionText("runLeave", { "context" }, R"(
            main::sound.fadeOutMusic(0.3);
            context.sync(0.3);
            main::game.major_menu_project = "";
            main::game.major_menu_page = "";
            exit_kick_project(context, "arcade");
        )"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            if (!openConfirmDialog(context, 1, "Leave the run for now? It is saved.")) { return 2; }
            runLeave(context);
            return 2;
        )"),
        // Select: this run given up for a new one
        FunctionText("onKeyPress", { "context", "event" }, R"(
            if (event.keysym != 65379) { return 0; }
            if (event.repeat) { return 2; }
            main::sound.play("ok");
            if (!openConfirmDialog(context, 1, "Start a new run? This one ends here, and its cars and money are gone.")) { return 2; }
            if (!openConfirmDialog(context, 1, "Are you sure? You can't get this run back.")) { return 2; }
            main::menu::MUtility::GetFormatString("@synth", "run:renew");
            start_page(context, RunMenu);
            return 2;
        )"),
        FunctionText("onFocusEnter", { "context", "event" }, R"(
            w = event.widget;
            )" ASK("look|") R"(" + w.name);
            w["bg"].target_mode = 0;
            w["bg"].rotate_v = [0, 2, 0];
            runLines(context);
            return 0;
        )"),
        FunctionText("onFocusLeave", { "context", "event" }, R"(
            event.widget["bg"].target_mode = 1;
            event.widget["bg"].model_rotate_v = [0, 0, 0];
            return 0;
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            if (event.widget.name == "Garage") {
                if (!main::game.garage.hasRidingCar()) {
                    main::sound.play("disable");
                    return 2;
                }
                main::sound.play("ok");
                GarageRoot::resetCondition();
                GarageRoot::open(context);
                return 2;
            }
            if ()" ASK("press|") R"(" + event.widget.name) == "-") {
                main::sound.play("disable");
                return 2;
            }
            main::sound.play("ok");
            runNext(context);
            return 2;
        )"),
        // the first car, on GT4's own page for a new one
        FunctionText("runCar", { "context" }, R"(
            )" ASK("starter") R"(");
            car = main::menu::MCarGarage()" ARG(1) R"();
            car.makeUsed()" ARG(2) R"(.toInt(), 0, )" ARG(3) R"(.toInt());
            car.updateCurrentStatus();
            place = main::game.garage.addUsedCar(car);
            )" ASK("own|") R"(" + place.toString() + "|" + car.getCurrentPower().toString() + "|" + car.getCurrentWeight().toString());
            GetCarRoot::open(context, car.getCarLabel(), 0, car, 0, place);
        )"),
        FunctionText("runFit", { "car", "kind", "stage" }, R"(
            car.getParts(kind, stage);
            if (kind == 25) { car.getParts(26, stage); }
            TuningApplyRoot::set_parts_consistent(car, kind, stage);
            car.updateCurrentStatus();
        )"),
        // which of the parts drawn fit the car, tried on a copy of it (the garage's own has no figures until it is updated)
        FunctionText("runParts", { "context" }, R"(
            if ()" ASK("wants") R"(") == "") { return; }
            car = main::game.garage.riding_car;
            car.loadPartsInfo();
            try = main::menu::MCarGarage();
            try.copyFrom(car);
            try.updateCurrentStatus();
            hp = try.getCurrentPower().toString();
            kg = try.getCurrentWeight().toString();
            blown = "0";
            if (car.isTurbo()) { blown = "1"; }
            if (car.isSuperCharger()) { blown = "2"; }
            i = 0;
            c = )" ASK("cand|0") R"(");
            while (c != "") {
                kind = )" ARG(0) R"(.toInt();
                stage = )" ARG(1) R"(.toInt();
                if (car.isExistParts(kind, stage)) {
                    if (!car.isHavingParts(kind, stage)) {
                        try = main::menu::MCarGarage();
                        try.copyFrom(car);
                        runFit(try, kind, stage);
                        )" ASK("offer|") R"(" + kind.toString() + "|" + stage.toString() + "|" + try.getCurrentPower().toString() + "|" + try.getCurrentWeight().toString() + "|" + car.getEquipedParts(kind).toString() + "|" + hp + "|" + kg + "|" + blown);
                    }
                }
                i = i + 1;
                c = )" ASK("cand|") R"(" + i.toString());
            }
        )") };
    const Lines race{
        FunctionText("onInitialize", { "context" }, R"(
            enterPage(context, RunRace, "Carzlocke", 1);
            Pane::title.text = )" ASK("card|0") R"(");
            Pane::course.text = context.translate(GTmodeProject, "CourseNameCaption", )" ASK("card|1") R"(").substr(1));
            Pane::course.adjustScale();
            Pane::V0.text = )" ASK("card|2") R"(");
            Pane::V1.text = )" ASK("card|3") R"(");
            Pane::V2.text = )" ASK("card|4") R"(");
            Pane::V3.text = )" ASK("card|5") R"(");
            Pane::V2.adjustScale();
            Pane::V4.text = )" ASK("card|10") R"(");
            Pane::V5.text = )" ASK("card|6") R"(");
            Pane::V5.adjustScale();
            Pane::car.text = )" ASK("card|7") R"(");
            Pane::car.adjustScale();
            Pane::state.text = )" ASK("card|8") R"(");
            Pane::why.text = )" ASK("card|9") R"(");
            Pane::why.adjustScale();
            runPicture(context, Pane::photo, )" ASK("photo") R"("));
            runPicture(context, Pane::chart, )" ASK("chart") R"("));
            if ()" ASK("card|9") R"(") == "") { RunRace.setFocus(Pane::Start); } else { RunRace.setFocus(Pane::Garage); }
        )"),
        FunctionText("runPicture", { "context", "face", "path" }, R"(
            face.visible = path != "";
            if (path == "") { return; }
            face.from_disk = 1;
            face.cache = 0;
            face.image_path = path;
            face.doInitialize(context);
        )"),
        FunctionText("onFinalize", { "context" }, "leavePage(context, RunRace);"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            )" ASK("press|R1") R"(");
            start_page(context, RunMenu);
            return 2;
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            n = event.widget.name;
            if (n == "Back") { return onCancel(context); }
            if (n == "Garage") {
                main::sound.play("ok");
                GarageRoot::resetCondition();
                GarageRoot::open(context);
                return 2;
            }
            does = )" ASK("press|R0") R"(");
            if (does == "done") {
                start_page(context, RunMenu);
                return 2;
            }
            if (does != "start") {
                main::sound.play("disable");
                return 2;
            }
            main::sound.play("next");
            main::game.overwrite_enemy_num = 0;
            main::game.course_code = "";
            main::game.race_code = "am_zzrunx_0001";
            main::game.major_menu_project = "gtmode";
            main::game.major_menu_page = "RunMenu";
            while (main::game.menuRef() != nil) { main::game.menuPop(); }
            main::game.menuPush("RunMenu");
            main::game.saveMenuStack();
            exit_menu(context, "solo_event");
            return 2;
        )") };
    const Lines pop{
        FunctionText("open", { "context" }, R"(
            Pane.opacity = 0;
            Pane.y = 24;
            context.pushPage(RunPop);
            i = 1;
            while (i < 9) {
                Pane.opacity = i.toFloat() / 8.0;
                Pane.y = 24 - i * 3;
                context.sync();
                i = i + 1;
            }
            context.cursor_visible = 1;
            context.getUpdateContext().enterEventLoop();
            return runDid;
        )"),
        FunctionText("onInitialize", { "context" }, R"(
            global runDid = "";
            RunRace::runPicture(context, Pane::left, )" ASK("pop|0") R"("));
            RunRace::runPicture(context, Pane::right, )" ASK("pop|1") R"("));
            Pane::title.text = )" ASK("pop|2") R"(");
            Pane::text0.text = )" ASK("pop|3") R"(");
            Pane::text0.adjustScale();
            Pane::text1.text = )" ASK("pop|4") R"(");
            Pane::text1.adjustScale();
            Pane::R0["label"].text = )" ASK("pop|5") R"(");
            Pane::R1["label"].text = )" ASK("pop|6") R"(");
            Pane::R1.visible = )" ASK("pop|6") R"(") != "";
            RunPop.setFocus(Pane::R0);
        )"),
        FunctionText("shut", { "context", "did" }, R"(
            global runDid = did;
            i = 6;
            while (i > 0) {
                Pane.opacity = i.toFloat() / 7.0;
                context.sync();
                i = i - 1;
            }
            context.closePage(RunPop);
            context.getUpdateContext().leaveEventLoop();
        )"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            if (openConfirmDialog(context, 1, "Leave the run for now? It is saved.")) { shut(context, "away"); }
            return 2;
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            does = )" ASK("press|") R"(" + event.widget.name);
            if (does == "-") {
                main::sound.play("disable");
                return 2;
            }
            main::sound.play("ok");
            shut(context, does);
            return 2;
        )") };
    std::string now = d;
    if (!AddFunctions(now, { "GTmodeProject", "RunMenu" }, map, true, { "GTmodeProject", "WheelPopup" }) || !AddFunctions(now, { "GTmodeProject", "RunRace" }, race, true, { "GTmodeProject", "WheelPopup" }) ||
        !AddFunctions(now, { "GTmodeProject", "RunPop" }, pop, true, { "GTmodeProject", "WheelPopup" }) ||
        !AddStatic(now, { "GTmodeProject", "RunMenu" }, "GTmodeProject::RunMenu", "runPlace") || !AddStatic(now, { "GTmodeProject", "RunMenu" }, "GTmodeProject::RunMenu", "runDirty") ||
        !AddStatic(now, { "GTmodeProject", "RunPop" }, "GTmodeProject::RunPop", "runDid"))
        return false;
    d.swap(now);
    return true;
}

// ---- GT4's own pages while a run is on
// Whatever they go back to is the run's map; a lot that is done with too
bool WayBack(std::string& d)
{
    return InsertText(d, "start_page", "_start_page", 0, { { "context", 0 }, { "next_page", 1 } }, R"(
        if (next_page != nil) { if ()" RUNS R"() {
            runTo = next_page.name;
            if (runTo == "TopRoot") { next_page = RunMenu; }
            if (runTo == "HomeRoot") { next_page = RunMenu; }
            if (runTo == "UsedCarRoot") { if ()" ASK("state") R"(") != "lot") { next_page = RunMenu; } }
        } }
    )") && InsertText(d, "onActivate", "closeUsedCar", 0, { { "context", 0 } }, R"(
        if ()" RUNS R"() {
            main::sound.play("ok");
            if ()" ASK("state") R"(") == "auction") {
                main::menu::MUtility::GetFormatString("@synth", "au:afterwin");
                start_page(context, AuctionMenu);
                return 2;
            }
            BuyCarRoot::close(context);
            start_page(context, UsedCarRoot);
            return 2;
        }
    )");
}
bool LotScript(std::string& d)
{
    const Lines lot{ FunctionText("runLot", { "context" }, R"(
        hidden.visible = 0;
        Title.text = )" ASK("lot") R"(");
        Year.image_path = "image/gtmode/usedcar/90.png";
        Year.doInitialize(context);
        enterPage(context, UsedCarRoot, "Carzlocke", 1);
        UsedCarRoot["Common"]["ToolTip"]["tip"].remove();
        UsedCarRoot["Common"]["ToolTip"]["tip"].value = )" ASK("tip") R"(");
        i = 0;
        label = )" ASK("car|0") R"(");
        while (label != "") {
            item = hidden::Item.doCopy();
            car = main::menu::MCarGarage()" ARG(0) R"();
            car.makeUsed()" ARG(1) R"(.toInt(), 0, )" ARG(2) R"(.toInt());
            car.updateCurrentStatus();
            sold = )" ARG(4) R"( == "1";
            item["Price"].text = )" ARG(3) R"(;
            item["Price"].adjustScale();
            item["chip"].setData(car);
            item["Name"].text = car.short_name;
            item["Name"].adjustScale();
            item["Spec0"].text = context.translate(UsedCarRoot, "car_spec0").format(context.translate(UsedCarRoot, "DriveTrainName", car.getDTrainType()));
            item["Spec1"].text = context.translate(UsedCarRoot, "car_spec1").format(car.getCurrentPs("%d%s/%s%s"));
            item["Spec2"].text = context.translate(UsedCarRoot, "car_spec2").format(car.getCurrentTq("%.2t%s/%s%s"));
            item["Spec3"].text = context.translate(UsedCarRoot, "car_spec3").format(car.getOdometer("%.1t%s"));
            item["Spec3"].visible = 1;
            item["Spec3a"].visible = 0;
            note = )" ASK("note|") R"(" + i.toString());
            if (note != "") {
                track = )" ARG(0) R"(.substr(1);
                wins = )" ARG(1) R"(;
                if (track != "") { item["Spec2"].text = context.translate(GTmodeProject, "CourseNameCaption", track); } else { item["Spec2"].visible = 0; }
                item["Spec2"].adjustScale();
                item["Spec1"].text = wins;
            }
            item.defineStatic("gcar", car);
            item.defineStatic("week", 0);
            item.defineStatic("idx", i);
            item.defineStatic("soldout", sold);
            item["SoldOut"].visible = sold;
            ScrollBox::SelectBox.appendChild(context, item);
            i = i + 1;
            label = )" ASK("car|") R"(" + i.toString());
        }
        ScrollBox::SelectBox.callFocus(UsedCarRoot);
    )") };
    std::string now = d;
    if (!AddFunctions(now, { "GTmodeProject", "UsedCarRoot" }, lot, false) ||
        !InsertText(now, "onInitialize", "used cars updated", 0, { { "context", 0 } }, "if (" RUNS ") {\n runLot(context);\n return;\n }") ||
        !InsertText(now, "onCancel", "current_region|_widget", 0, { { "context", 0 } }, R"(
            if ()" RUNS R"() {
                main::sound.play("cancel");
                where = )" ASK("lot") R"(");
                back = where == "By the road";
                if (where == "Memorial") { back = 1; }
                if (back) { )" ASK("back") R"("); } else {
                    if (!openConfirmDialog(context, 1, "Leave the lot? You can't come back to it.")) { return 2; }
                    )" ASK("leave") R"(");
                }
                start_page(context, RunMenu);
                return 2;
            }
        )") ||
        !InsertText(now, "onActivate", "openUsedCar|soldout", 0, { { "context", 0 }, { "event", 1 } }, R"(
            if ()" RUNS R"() {
                if (event.widget["soldout"]) {
                    main::sound.play("disable");
                    return 2;
                }
                take = )" ASK("picked|") R"(" + event.widget["idx"].toString());
                if (take == "-") {
                    main::sound.play("disable");
                    return 2;
                }
                if (take == "full") {
                    main::sound.play("disable");
                    openConfirmDialog(context, 2, "Your garage is full: six cars. Sell one first.");
                    return 2;
                }
            }
        )"))
        return false;
    // bought: the run's books, instead of the week's list of sold cars
    Function f;
    if (!Find(now, "onActivate", "addUsedCar|putBuyUsedCarEvent", f))
        return false;
    const size_t at = After(now, f, kAttributePush, Text("putBuyUsedCarEvent"), kPop);
    uint32_t place = ~0u;
    const std::string own = Word(1) + Text("idx");
    for (const Instruction& i : f.list)
        if (i.op == kVariablePush && !now.compare(i.operands, own.size(), own))
            memcpy(&place, &now[i.operands + own.size()], 4);
    if (place == ~0u || at >= f.list.size() || !InsertText(now, "onActivate", "addUsedCar|putBuyUsedCarEvent", at, { { "idx", place } }, R"(
            if ()" RUNS R"() { )" ASK("own|") R"(" + idx.toString() + "|" + BuyCarRoot::current_gcar.getCurrentPower().toString() + "|" + BuyCarRoot::current_gcar.getCurrentWeight().toString()); }
        )"))
        return false;
    d.swap(now);
    return true;
}
bool TuneScript(std::string& d)
{
    const Lines shop{ FunctionText("runShop", { "context" }, R"(
        hidden.visible = 0;
        enterPage(context, TuningApplyRoot, "Carzlocke", 1);
        TuningApplyRoot["Common"]["ToolTip"]["tip"].remove();
        car = main::game.garage.riding_car;
        car.loadPartsInfo();
        TuningApplyRoot::current_car = car;
        dealer = main::menu::MCarData::GetTuner(car.car_code);
        tuners = car.getTunerList();
        if (tuners.size > 0) { dealer = tuners[0]; }
        dealer = DealerData::getSubTuner(dealer);
        tuner_bg.image_path = "/piece/tuneshop_left/" + dealer + ".img";
        tuner_bg.doInitialize(context);
        Logo::bg.image_path = "/piece/tuneshop_logo/" + dealer + ".img";
        Logo::bg.doInitialize(context);
        i = 0;
        c = )" ASK("part|0") R"(");
        while (c != "") {
            kind = )" ARG(0) R"(.toInt();
            stage = )" ARG(1) R"(.toInt();
            price = )" ARG(2) R"(.toInt();
            group = )" ARG(3) R"(;
            name = getPartsShopName(kind, stage);
            item = hidden::Item.doCopy();
            item["bg"].image_path = "image/gtmode/tuneshop/icon/" + pict_name[kind][stage] + ".png";
            item.defineStatic("parts_type", kind);
            item.defineStatic("parts_category", stage);
            item.defineStatic("parts_name", name);
            item.defineStatic("exist", 1);
            item.defineStatic("have", 0);
            item.defineStatic("allowed", 1);
            item.defineStatic("price", price);
            item["done"].visible = 0;
            item["none"].visible = 0;
            item["yet"].visible = 0;
            ScrollBox::SelectBox.appendChild(context, item);
            if (extra_info[kind] != nil) { if (extra_info[kind][stage] != nil) {
                chip = hidden::Chip[group].doCopy();
                item["Spec"].appendChild(context, chip);
                item["Spec"]["label"].text = context.translate(TuningApplyRoot, extra_info[kind][stage]);
                item["Spec"].movetoLast(item["Spec"]["label"]);
            } }
            item.defineStatic("index", i);
            pict = hidden::pict.doCopy();
            pict.image_path = "image/gtmode/tuneshop/parts/" + name + ".png";
            PartsPict::frame.appendChild(context, pict);
            pict.x = pict.w * (i * 2);
            i = i + 1;
            c = )" ASK("part|") R"(" + i.toString());
        }
        ScrollBox::SelectBox.callFocus(TuningApplyRoot);
        setPictShown(0);
        PartsPict::frame.actor.warp();
    )"), FunctionText("runTake", { "context", "item" }, R"(
        if (item["have"]) {
            main::sound.play("disable");
            return;
        }
        kind = item["parts_type"];
        stage = item["parts_category"];
        price = item["price"];
        main::sound.play("ok");
        if (!TuningDialog::open(context, kind, stage, price)) { return; }
        main::game.incMoney(0 - price);
        refreshMoney(TuningApplyRoot);
        car = TuningApplyRoot::current_car;
        car.getParts(kind, stage);
        if (kind == 25) { car.getParts(26, stage); }
        ScrollBox::SelectBox::dummyProgress(context, 700);
        set_parts_consistent(car, kind, stage);
        car.updateCurrentStatus();
        openConfirmDialog(context, 0, context.translate(TuningApplyRoot, "You have equipped this parts."));
        main::game.setNeedSave();
        only = )" ASK("fitted|") R"(" + kind.toString() + "|" + stage.toString() + "|" + car.getCurrentPower().toString() + "|" + car.getCurrentWeight().toString());
        doAutoSave(context, TuningApplyRoot, nil, 0);
        if (only == "1") {
            start_page(context, RunMenu);
            return;
        }
        item["have"] = 1;
        item["done"].visible = 1;
    )") };
    std::string now = d;
    if (!AddFunctions(now, { "GTmodeProject", "TuningApplyRoot" }, shop, false) ||
        !InsertText(now, "onInitialize", "getPartsCondition|extra_info", 0, { { "context", 0 } }, "if (" RUNS ") {\n runShop(context);\n return;\n }") ||
        !InsertText(now, "onActivate", "This parts will not be attached to this car.", 0, { { "context", 0 }, { "event", 1 } }, "if (" RUNS ") {\n TuningApplyRoot::runTake(context, event.widget);\n return 2;\n }"))
        return false;
    if (!InsertText(now, "onCancel", "start_page|TuningRoot", 0, { { "context", 0 } }, R"(
            if ()" RUNS R"() {
                main::sound.play("cancel");
                if (!openConfirmDialog(context, 1, "Go back to the map? You can't come back to these parts.")) { return 2; }
                )" ASK("leave") R"(");
                start_page(context, RunMenu);
                return 2;
            }
        )"))
        return false;
    // a part won costs nothing, and says so
    Function f;
    if (!Find(now, "onFocusEnter", "parts_name|doc_", f) || !InsertText(now, "onFocusEnter", "parts_name|doc_", After(now, f, kAttributePush, Text("value"), kPop), { { "event", 1 } }, R"(
            if (event.widget["price"] == 0) { if ()" RUNS R"() { Price::label.text = "Free"; } }
        )"))
        return false;
    if (!Find(now, "onInitialize", "current_price|Buy", f) || !InsertText(now, "onInitialize", "current_price|Buy", After(now, f, kAttributePush, Text("setFocus"), kPop), { { "context", 0 } }, R"(
            if ()" RUNS R"() { if (current_price == 0) {
                Pane::Price::price.text = "Free";
                Pane::Buttons::Buy["label"].text = "Fit it";
                TuningDialog.setFocus(Pane::Buttons::Buy);
            } }
        )"))
        return false;
    d.swap(now);
    return true;
}
#undef RUNS

constexpr Patch kPatches[] = {
    { "projects/arcade/arcade.mproject", "Challenge Run on the title menu, its entry", TitleEntry, "" },
    { "projects/arcade/arcade.adc", "Challenge Run on the title menu", TitleScript, "" },
    { "projects/gtmode/gtmode.mproject", "Challenge Run, its pages", PageLayout, "" },
    { "projects/gtmode/gtmode.adc", "Challenge Run's map", PageScript, "" },
    { "projects/gtmode/gtmode.adc", "The way back to the run's map", WayBack, "" },
    { "projects/gtmode/gtmode.adc", "The run's cars in GT4's used car lot", LotScript, "" },
    { "projects/gtmode/gtmode.adc", "The run's parts in GT4's tuning shop", TuneScript, "" },
    { "projects/quick-event/quick-event.adc", "No second try after a race", NoRetry, "" },
};
}

bool hal::RunMenuFile(const char* path, std::string& text)
{
    return Apply(path, text, kPatches, "run", "", [](const Patch&) { return std::string(); });
}
std::vector<std::string> hal::RunMenuFiles()
{
    std::vector<std::string> files;
    for (const Patch& p : kPatches)
        files.push_back(p.file);
    return files;
}

// The map's pack: the World Map's ground, its used car lot, with our stops and ways. The scenes and the courses'
// photos are files of their own, read one at a time.
std::vector<hal::VspecVolumeFile> hal::RunVolume(const std::function<std::vector<uint8_t>(const char*)>& read)
{
    std::vector<VspecVolumeFile> files;
    std::vector<Picture> pack;
    for (Picture& p : Unpack(read(kMapPack)))
        if (p.name.find("/2005map") != std::string::npos || p.name.ends_with("/home.mdl")) // (the house: what AddMapIcon makes ours from)
            pack.push_back(std::move(p));
        else if (p.name.ends_with("/car_old_timer.mdl"))
            pack.push_back({ "image/run/car.mdl", std::move(p.data) });
    if (pack.empty())
        return files;
    MapIcon icons[] = { { "", "image/run/garage.mdl", kRunGarage, false }, { "", "image/run/wreath.mdl", kRunWreath, false }, { "", "image/run/flag.mdl", kRunFlag, false }, { "", "image/run/elite.mdl", kRunElite, false }, { "", "image/run/crown.mdl", kRunCrown, false }, { "", "image/run/question.mdl", kRunQuestion, false },
        { "", "image/run/tyres.mdl", kRunTyres, false }, { "", "image/run/spanner.mdl", kRunSpanner, false }, { "", "image/run/pin.mdl", kRunPin, false }, { "", "image/run/gavel.mdl", kGavel, false },
        { "", "image/run/key.mdl", kRunKey, false }, { "", "image/run/lights.mdl", kRunLights, false }, { "", "image/run/wheel.mdl", kRunWheel, false }, { "", "image/run/crates.mdl", kRunCrates, false }, { "", "image/run/swap.mdl", kRunSwap, false } };
    for (MapIcon& icon : icons)
        AddMapIcon(pack, icon);
    for (const run_art::Blob& b : run_art::kPictures)
    {
        const mods::Image image = mods::ReadImage(b.png, b.size);
        if (image.empty())
            continue;
        std::vector<uint8_t> made = mods::MakePicture(image, image.w, image.h, 256);
        const std::string path = b.path;
        if (path.ends_with("_l.png") || path.ends_with("_r.png"))
            files.push_back({ "piece/run/" + path.substr(10, path.size() - 14) + ".img", std::move(made) });
        else
            Put(pack, { path, std::move(made) });
    }
    files.push_back({ "projects/gtmode/US/RunMenu.gpb", Pack(pack) });
    Log("run: %zu pictures on its map, %zu KB", pack.size(), files.back().bytes.size() / 1024);
    for (const CoursePhoto& p : CoursePhotos()) // (Z-tune's Championship Builder brings the same)
        files.push_back({ p.path, p.bytes });
    return files;
}
