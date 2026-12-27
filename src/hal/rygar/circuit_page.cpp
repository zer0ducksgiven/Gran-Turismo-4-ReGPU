// The Circuit Experience's pages in GT Mode, in the look of GT4's own halls: RygarCircuitRoot, every circuit by licence with the
// cups won on it; RygarTrialRoot, a circuit's sectors and full lap with their times. A trial is started as GT4's licence centre
// starts a test, and comes back to its circuit's page. What is shown is decided here (CircuitText); the pages' scripts ask.
#include "hal/rygar/circuit_page.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <utility>

#include "hal/disc_volume.h"
#include "hal/map_icon.h"
#include "hal/mod_car4.h"
#include "hal/mod_mesh.h"
#include "hal/modules.h"
#include "hal/rygar/circuit.h"
#include "hal/rygar/circuit_data.h"
#include "hal/rygar/circuit_hall.h"
#include "hal/rygar/circuit_map.h"
#include "hal/rygar/circuit_prize.h"
#include "hal/rygar/cup_model.h"
#include "hal/rygar/icons.h"
#include "hal/rygar/page.h"
#include "hal/rygar/texts.h"
#include "hal/vspec.h"
#include "host/log.h"

namespace
{
using namespace hal::script;
using namespace hal::rygar;

// The hall: three cards a row under their licence's name; a card: the circuit's photo, its name, and a cup a sector and lap
constexpr CircuitHall::Layout kHall{ 22, 96, 4 };
constexpr int kTop = 92, kLeft = 22, kCardW = 192, kStep = 197, kPhotoH = 56, kBarH = 340;
constexpr int kCups = 13, kCupW = 17, kCupH = 14; // (the Nürburgring: twelve sectors and the lap)
constexpr int kLapX = kCardW - kCupW - 27;        // the lap's cup: left of the cursor's place
// The cursor points at a corner or at the middle of a side of what is chosen (3: bottom right, 4: right): the card and the
// trial are that much smaller for it than they look, which puts its tip inside them
constexpr int kCardTipX = 11, kCardTipY = 9, kSlotTipX = 20;
constexpr uint32_t kPhotoW = 584, kPhotoTall = 172, kMapW = 496, kMapH = 330;
constexpr const char* kLicences[] = { "", "l0b", "l0a", "lib", "lia" };
constexpr int kLicenceCount = int(std::size(kLicences));
constexpr const char* kAzureCup = "piece/prize/rygar_azure.mdl"; // the prize page's cup for a platinum lap
// A circuit's page: seven trials on the screen at a time
constexpr int kSlots = 7, kSlotLeft = 27, kSlotStep = 84, kSlotTop = 300, kSlotW = 82, kSlotH = 126;

struct State
{
    CircuitHall hall;
    std::vector<int> drawn = std::vector<int>(CircuitHall::kCards, -1); // the circuit each card shows
    bool held[kLicenceCount] = { true };
    int circuit = 0, trial = 0, first = 0; // the circuit's page: which, the cursor's trial and the first one shown (from 0)
    bool away = false;   // a trial was started from the page
    std::string paint;   // that car's colour, from 1; "-": any
    int given = -1;      // the full lap whose car is being handed over
    int again = -1;      // the trial whose menu comes after that
} g;

const Circuit& C(int i) { return kCircuits[std::clamp(i, 0, int(std::size(kCircuits)) - 1)]; }
int TrialsOf(const Circuit& c) { return c.sectors + 1; }
std::string Asking(const char* text) { return hal::rygar::HostCalls(text, "CIRCUIT", "circuit"); }
template <class... A> std::string With(const char* key, A... a)
{
    char b[256];
    snprintf(b, sizeof b, Say(key), a...);
    return b;
}
std::string Clock(uint32_t ms)
{
    char b[32] = "--'--.---";
    if (ms)
        snprintf(b, sizeof b, "%u'%02u.%03u", ms / 60000, ms / 1000 % 60, ms % 1000);
    return b;
}
std::string Money(int credits)
{
    std::string t = std::to_string(credits);
    for (int at = int(t.size()) - 3; at > 0; at -= 3)
        t.insert(size_t(at), ",");
    return "Cr." + t;
}
std::string CupPicture(const TrialNow& t)
{
    static constexpr const char* kPath[] = { "rygar/no_cup", "gtmode/license/bronze", "gtmode/license/silver", "gtmode/license/gold", "rygar/platinum" };
    return std::string("image/") + kPath[t.platinum ? 4 : t.cup] + ".png";
}
std::string TrialName(int trial) // "Sector 2", "Full lap"
{
    const Trial& t = kTrials[trial];
    return t.full ? Say("circuit_full") : With("circuit_sector", trial - C(t.circuit).first + 1);
}

// ---- the pages

constexpr const char* kShadow = "shadow digit {1.2}\nshadow_color RGBA {0 0 0 178}\n";
std::string Image(const char* name, const std::string& rect, const std::string& path = {}, const std::string& more = {})
{
    return Node("ImageFace", Box(name, rect, more + (path.empty() ? "" : "image_path string {\"" + path + "\"}\n")));
}
std::string Hall()
{
    Lines cards, page{ Image("bg", "0 0 640 480", "image/gtmode/course/bg_RealCircuit.png") };
    const Lines head = Head();
    page.insert(page.end(), head.begin(), head.end());
    page.push_back(Words("Count", "22 50 380 28", Rgba(255, 255, 255, 255), "hb_24", "3", "0.85", kShadow));
    for (int c = 0; c < CircuitHall::kCards; c++)
    {
        Lines in{
            Plain("bg", Rect(0, 0, kCardW, kHall.card), Rgba(20, 22, 28, 190)),
            Image("Photo", Rect(1, 1, kCardW - 2, kPhotoH)),
            Plain("Dim", Rect(1, 1, kCardW - 2, kPhotoH), Rgba(12, 14, 18, 150), "visible digit {0}\n"),
            Plain("lit", Rect(0, 0, kCardW, kHall.card), Rgba(255, 190, 80, 70), "visible_condition digit {2}\nvisible_compare digit {2}\n"),
            Words("Name", Rect(5, kPhotoH + 2, kCardW - 10, 20), Rgba(255, 255, 255, 255), "hb_24", "3", "0.66", kShadow),
            Words("Locked", Rect(0, 18, kCardW, 22), Rgba(230, 232, 238, 255), "hb_24", "4", "0.7", std::string("visible digit {0}\n") + kShadow, Say("circuit.locked")),
        };
        for (int i = 0; i < kCups; i++) // (their places are the script's: a circuit has from three to thirteen)
            in.push_back(Image(("Cup" + N(i)).c_str(), Rect(5, kHall.card - kCupH - 4, kCupW, kCupH), "image/rygar/no_cup.png", "visible digit {0}\n"));
        cards.push_back(Node("Composite", Box(("Card" + N(c)).c_str(), Rect(kLeft + c % 3 * kStep, kTop, kCardW - kCardTipX, kHall.card - kCardTipY), "can_focus digit {1}\ntooltip digit {1}\ncursor_align digit {3}\n" + Children(in))));
    }
    for (int h = 0; h < CircuitHall::kHeads; h++)
        page.push_back(Node("Composite", Box(("Head" + N(h)).c_str(), Rect(kLeft, kTop, 590, kHall.head), Children({
            Words("Licence", "2 1 300 20", Rgba(255, 190, 80, 255), "hb_24", "3", "0.72", kShadow), Words("Done", "290 1 294 20", Rgba(235, 235, 238, 255), "hb_24", "5", "0.66", kShadow) }))));
    page.push_back(Node("Composite", Box("Cards", "0 0 640 480", "has_script digit {1}\n" + Children(cards))));
    page.push_back(Node("Composite", Box("Bar", Rect(616, kTop, 6, kBarH), Children({ Plain("bg", Rect(0, 0, 6, kBarH), Rgba(0, 0, 0, 120), "round digit {4}\n"), Plain("pinch", "0 0 6 60", Rgba(255, 255, 255, 204), "round digit {2}\n") }))));
    return "RootWindow {\nname string {\"RygarCircuitRoot\"}\nhas_script digit {1}\n" + Children(page) + "bgm string {\"HALL\"}\n}\n";
}
std::string Trials()
{
    Lines slots, page{ Image("bg", "0 0 640 480", "image/gtmode/course/bg_RealCircuit.png"), Plain("shade", "0 80 640 400", Rgba(0, 0, 0, 110)) };
    const Lines head = Head();
    page.insert(page.end(), head.begin(), head.end());
    const std::string white = Rgba(255, 255, 255, 255);
    page.push_back(Words("Name", "22 50 420 28", white, "hb_24", "3", "0.95", kShadow));
    page.push_back(Words("Length", "440 50 178 28", Rgba(255, 190, 80, 255), "hb_24", "5", "0.8", kShadow));
    page.push_back(Image("Photo", "28 85 584 172"));
    page.push_back(Shade("PhotoShade", "28 197 584 60", { Rgba(0, 0, 0, 0), Rgba(0, 0, 0, 0), Rgba(0, 0, 0, 190), Rgba(0, 0, 0, 190) }));
    page.push_back(Plain("MapBack", "28 85 252 172", Rgba(20, 22, 28, 175)));
    page.push_back(Image("Map", "30 89 248 165"));
    page.push_back(Node("Composite", Box("Car", "280 85 332 172", "clip digit {1}\n" + Children({ Node("CarFace", Box("CarFace", "8 -34 332 215", "image_path string {\"image/gtmode/car/env_license.png\"}\nview_angle digit {38}\n"
        "camera_trans [3] {\ndigit {0}\ndigit {1.05}\ndigit {6.6}\n}\ncamera_rotate [3] {\ndigit {-5}\ndigit {0}\ndigit {0}\n}\nl0_amb RGBA {128 128 128 255}\nl0_dif RGBA {255 255 255 255}\nl0_spe RGBA {255 255 255 255}\n")) }))));
    page.push_back(Words("CarName", "290 219 314 20", white, "hb_24", "5", "0.75", kShadow));
    page.push_back(Words("CarInfo", "290 237 314 18", Rgba(225, 226, 230, 255), "hm_16", "5", "0.85", kShadow));
    // the times of the trial under the cursor
    page.push_back(Plain("TimesBack", "28 262 584 32", Rgba(20, 22, 28, 190)));
    page.push_back(Words("Which", "36 267 120 22", white, "hb_24", "3", "0.75", kShadow));
    for (int i = 0; i < 3; i++)
    {
        static constexpr const char* kCup[] = { "gold", "silver", "bronze" };
        page.push_back(Image((std::string(kCup[i]) + "Cup").c_str(), Rect(150 + i * 106, 266, 29, 24), std::string("image/gtmode/license/") + kCup[i] + ".png"));
        page.push_back(Words(kCup[i], Rect(180 + i * 106, 267, 76, 22), white, "hb_24", "3", "0.72", kShadow));
    }
    page.push_back(Words("Best", "468 267 138 22", Rgba(255, 190, 80, 255), "hb_24", "5", "0.72", kShadow));
    for (int s = 0; s < kSlots; s++)
        slots.push_back(Node("Composite", Box(("Trial" + N(s)).c_str(), Rect(kSlotLeft + s * kSlotStep, kSlotTop, kSlotW - kSlotTipX, kSlotH), "can_focus digit {1}\ntooltip digit {1}\ncursor_align digit {4}\n" + Children({
            Plain("bg", Rect(0, 0, kSlotW, kSlotH), Rgba(20, 22, 28, 190)),
            Plain("lit", Rect(0, 0, kSlotW, kSlotH), Rgba(255, 190, 80, 70), "visible_condition digit {2}\nvisible_compare digit {2}\n"),
            Words("Label", Rect(2, 5, kSlotW - 4, 20), white, "hb_24", "4", "0.66", kShadow),
            Image("Cup", Rect(11, 30, 60, 50), "image/rygar/no_cup.png"),
            Image("Lock", Rect(26, 39, 30, 30), "image/rygar/lock.png", "visible digit {0}\n"),
            Words("Time", Rect(2, 86, kSlotW - 4, 18), white, "hb_24", "4", "0.6", kShadow),
            Words("Prize", Rect(2, 104, kSlotW - 4, 16), Rgba(255, 190, 80, 255), "hm_16", "4", "0.75", kShadow) }))));
    page.push_back(Node("Composite", Box("Trials", "0 0 640 480", "has_script digit {1}\n" + Children(slots))));
    page.push_back(Node("Composite", Box("Bar", "28 430 584 5", Children({ Plain("bg", "0 0 584 5", Rgba(0, 0, 0, 120), "round digit {4}\n"), Plain("pinch", "0 0 60 5", Rgba(255, 255, 255, 204), "round digit {2}\n") }))));
    return "RootWindow {\nname string {\"RygarTrialRoot\"}\nhas_script digit {1}\n" + Children(page) + "bgm string {\"HALL\"}\n}\n";
}
// In the project of the menu before a run: the credits for new cups, on the page GT4 pays a race's prize on (PrizeRoot of
// quick-event.mproject): the same places, letters and light, with the cup that was won for the place's
std::string Prize()
{
    const auto frame = [](const char* name, const char* on, const std::string& more) {
        std::string t = more;
        int n = 1;
        for (const char* part : { "tl", "bl", "t", "b", "tr", "br" })
            t += std::string(part) + "_image_path string {\"image/DesignWork/bt_" + on + N(n++) + ".png\"}\n";
        return Node("FrameImageFace", Box(name, "3.04 0 137.91 32", t));
    };
    const auto light = [](const char* n, const char* place, const char* ambient, const char* diffuse, const char* shine) {
        const std::string l = std::string("l") + n;
        return l + "_pos [4] {\n" + place + "}\n" + l + "_amb RGBA {" + ambient + " 255}\n" + l + "_dif RGBA {" + diffuse + " 255}\n" + l + "_spe RGBA {" + shine + " 255}\n";
    };
    const std::string orange = Rgba(230, 134, 0, 192), grey = Rgba(77, 77, 77, 255), dark = "shadow digit {2}\nshadow_color RGBA {0 0 0 203}\n";
    return "RootWindow {\nname string {\"RygarPrizeRoot\"}\nhas_script digit {1}\n" + Children({
        Image("bg", "0 0 640 480", "image/gtmode/prize/event.png", "color [1] {\n" + Rgba(115, 119, 124, 255) + "\n}\n"),
        Node("Composite", Box("Paper", "0 0 640 480", Children({
            Image("base", "105 20 430 400", "image/gtmode/prize/paper.png"),
            Node("Composite", Box("Info", "155 56 330 44", Children({ Words("label", "0 0 330 44", grey, "hm_16", "4", "1.2", "multiline digit {1}\nshadow digit {0.5}\nshadow_color RGBA {77 77 77 192}\n") }))),
            Node("ModelFace", Box("model", "0 0 640 480", "env_image_path string {\"image/arcade/car/env0.png\"}\nmodel_rotate vector3 {0 140 0}\nmodel_rotate_v vector3 {0 1.7143 0}\nview_angle digit {39}\n"
                "camera_trans [3] {\ndigit {0}\ndigit {1.5}\ndigit {4.2}\n}\ncamera_rotate [3] {\ndigit {-15.44}\ndigit {0}\ndigit {0}\n}\nl1_enable digit {1}\n" +
                light("0", "digit {-0.408248}\ndigit {0.41}\ndigit {0.816497}\ndigit {0}\n", "80 80 80", "150 150 150", "190 190 190") +
                light("1", "digit {0.991837}\ndigit {0.090167}\ndigit {-0.090167}\ndigit {0}\n", "0 0 0", "90 90 90", "59 59 59"))),
            Words("Prize", "112 224 416 64", orange, "FC_26", "4", "1", dark),
            Node("Composite", Box("Money", "125 335 390 25", Children({
                Plain("bg", "0 -2 390 25", grey),
                Node("TextFace", Box("yourmoney", "5 -1 169 25", "font string {\"hm_16\"}\nalign digit {3}\ntext string {\"" + std::string(Say("circuit.money")) + "\"}\n")),
                Node("TextFace", Box("label", "200 -1 183 25", "font string {\"hc_20\"}\nalign digit {5}\nscale_x digit {1.25}\n")) }))) }))),
        Node("Composite", Box("OK", "244 368 140 32", "can_focus digit {1}\nhas_script digit {1}\n" + Children({
            frame("bg", "", {}), frame("bgf", "o", "visible_condition digit {2}\nvisible_compare digit {2}\n"),
            Words("TextFace", "2 1.19 140 32", Rgba(0, 0, 0, 255), "hm_16", "4", "1", {}, "OK") }))),
        Plain("foot", "0 438 640 42", Rgba(0, 0, 0, 255)) }) + "}\n";
}
// Its place on the world map, between the licence centre, the driving missions and the beginners' hall. The map's cursor goes
// from cell to cell of a grid of its own: this is the free one between the licence centre's and the beginners' hall's
hal::MapIcon g_mapIcon{ "circuit", "image/gtmode/map/circuit.mdl", kCircuit, false };
std::string Place()
{
    return Node("Composite", Box("RygarCircuit", "590 770 80 110", "can_focus digit {1}\nnavigate_source region {162 -130 306 -66}\nnavigate_target region {242 -130 306 -66}\ntooltip digit {1}\nhas_script digit {1}\n"
        "tooltip_key string {\"" + std::string(Say("circuit.map")) + "\"}\n" + Children({
            Words("label", "-44 82 168 26", Rgba(50, 50, 53, 255), "hm_16", "1", "0.9", {}, Say("circuit")),
            hal::MapFace(g_mapIcon, { "-10 0 100 81.82", "", 15 }, { "-10 0 100 81.82", "image/gtmode/map/hall_2.mdl", 30, "120 170 235", "150 205 255", "230 240 255" }) })));
}

const char kOnMap[] = R"~(
    if (!sureNoSuspended(context, 1)) { return 2; }
    if (!sureNoOpenModel(context)) { return 2; }
    if (!sureNoTestCar(context)) { return 2; }
    main::sound.play("ok");
    CIRCUIT("hall|enter");
    start_page(context, RygarCircuitRoot);
    return 2;
)~";
const char kHallOpen[] = R"~(
    enterPage(context, RygarCircuitRoot, CIRCUIT("say|circuit"), 1);
    held = ["", "l0b", "l0a", "lib", "lia"];
    i = 1;
    while (i < 5) {
        if (main::game.race_record.isLicensePassed(held[i])) { CIRCUIT("hall|held|" + i); }
        i = i + 1;
    }
    CIRCUIT("hall|open");
    rygarShow(context);
    rygarCursor(context);
    rygarTip = main::menu::MUtility::GetFormatString("@rygar", "tip|circuit");
    if (rygarTip != "") { rygarDelayTip(context, RygarCircuitRoot, rygarTip); }
)~";
const char kHallShow[] = R"~(
    RygarCircuitRoot::Count.text = CIRCUIT("hall|count");
    h = 0;
    while (h < HEADS) {
        head = RygarCircuitRoot["Head" + h];
        head.visible = CIRCUIT("hall|head|" + h) != "";
        if (head.visible) {
            head.y = CIRCUIT("hall|heady|" + h).toInt() + 0.0;
            head["Licence"].text = CIRCUIT("hall|head|" + h);
            head["Done"].text = CIRCUIT("hall|done|" + h);
        }
        h = h + 1;
    }
    c = 0;
    while (c < 9) {
        card = RygarCircuitRoot::Cards["Card" + c];
        on = CIRCUIT("hall|on|" + c) == "1";
        card.visible = on;
        card.can_focus = on;
        if (on) {
            card.y = CIRCUIT("hall|y|" + c).toInt() + 0.0;
            if (CIRCUIT("hall|new|" + c) == "1") {
                card["Name"].text = CIRCUIT("hall|name|" + c);
                card["Name"].adjustScale();
                card["Photo"].from_disk = 1;
                card["Photo"].cache = 0;
                card["Photo"].image_path = CIRCUIT("hall|photo|" + c);
                card["Photo"].doInitialize(context);
                locked = CIRCUIT("hall|locked|" + c) == "1";
                card["Dim"].visible = locked;
                card["Locked"].visible = locked;
                card.tooltip_key = CIRCUIT("hall|tip|" + c);
                i = 0;
                while (i < CUPS) {
                    cup = card["Cup" + i];
                    path = CIRCUIT("hall|cup|" + c + "|" + i);
                    cup.visible = path != "";
                    if (path != "") {
                        cup.x = CIRCUIT("hall|cupx|" + c + "|" + i).toInt() + 0.0;
                        cup.image_path = path;
                        cup.doInitialize(context);
                    }
                    i = i + 1;
                }
            }
        }
        c = c + 1;
    }
    RygarCircuitRoot::Bar::pinch.y = CIRCUIT("hall|bary").toInt() + 0.0;
    RygarCircuitRoot::Bar::pinch.h = CIRCUIT("hall|barh").toInt() + 0.0;
)~";
const char kHallCursor[] = R"~(RygarCircuitRoot.setFocus(RygarCircuitRoot::Cards["Card" + CIRCUIT("hall|at")]);)~";
const char kLeave[] = R"~(leavePage(context, ROOT);)~";
const char kHallBack[] = R"~(
    main::sound.play("cancel");
    set_last_focus("RygarCircuit");
    start_page(context, TopRoot);
    return 2;
)~";
// the arrows, L1 and R1
const char kKeys[] = R"~(
    k = "";
    if (event.keysym == 65362) { k = "up"; }
    if (event.keysym == 65364) { k = "down"; }
    if (event.keysym == 65361) { k = "left"; }
    if (event.keysym == 65363) { k = "right"; }
    if (event.keysym == 65480) { k = "pageup"; }
    if (event.keysym == 65490) { k = "pagedown"; }
    if (k == "") { return 0; }
    w = ROOT.getFocusedWidget();
    if (w == nil) { return 0; }
    if (w.name.substr(0, 4) != "START") { return 0; }
    if (CIRCUIT("PAGE|key|" + k) == "") { return 2; }
    main::sound.play("cursor");
    ROOT::rygarShow(context);
    ROOT::rygarCursor(context);
    return 2;
)~";
const char kHallPick[] = R"~(
    w = RygarCircuitRoot.getFocusedWidget();
    if (w == nil) { return 2; }
    why = CIRCUIT("hall|pick");
    if (why == "locked") {
        main::sound.play("disable");
        openConfirmDialog(context, 2, CIRCUIT("say|circuit.locked.why"));
        return 2;
    }
    if (why != "") {
        if (!checkLicense(context, LicenseRoot, why)) { return 2; }
    }
    main::sound.play("ok");
    start_page(context, RygarTrialRoot);
    return 2;
)~";
const char kTrialOpen[] = R"~(
    enterPage(context, RygarTrialRoot, CIRCUIT("say|circuit"), 1);
    CIRCUIT("trial|open");
    RygarTrialRoot::Name.text = CIRCUIT("trial|circuit");
    RygarTrialRoot::Length.text = CIRCUIT("trial|length");
    RygarTrialRoot::Photo.from_disk = 1;
    RygarTrialRoot::Photo.cache = 0;
    RygarTrialRoot::Photo.image_path = CIRCUIT("trial|photo");
    RygarTrialRoot::Photo.doInitialize(context);
    face = RygarTrialRoot::Car::CarFace;
    face.action_type = "normal";
    face.quality_level = 1;
    face.car_code = CIRCUIT("trial|car");
    face.syncLoading();
    if (face.car_model != nil) {
        face.car_model.motion = 1;
        face.car_model.ry = 215.0;
        face.car_model.warp();
    }
    RygarTrialRoot::CarName.text = main::menu::MCarData::GetCarName(CIRCUIT("trial|car"));
    RygarTrialRoot::CarName.adjustScale();
    RygarTrialRoot::CarInfo.text = CIRCUIT("trial|carinfo");
    rygarShow(context);
    rygarCursor(context);
    if (CIRCUIT("trial|waits") != "") { delayOpenConfirmDialog(context, CIRCUIT("trial|waits")); }
    if (CIRCUIT("trial|save") == "1") { main::game.setNeedSave(); }
    if (main::game.isNeedSave()) {
        if (main::game.option.auto_save) {
            saveAuto(context, RygarTrialRoot, nil, 0);
            main::game.major_menu_page = "";
        }
    }
)~";
const char kTrialShow[] = R"~(
    s = 0;
    while (s < SLOTS) {
        slot = RygarTrialRoot::Trials["Trial" + s];
        on = CIRCUIT("trial|on|" + s) == "1";
        slot.visible = on;
        slot.can_focus = on;
        if (on) {
            slot["Label"].text = CIRCUIT("trial|name|" + s);
            slot["Time"].text = CIRCUIT("trial|time|" + s);
            slot["Prize"].text = CIRCUIT("trial|prize|" + s);
            closed = CIRCUIT("trial|closed|" + s) == "1";
            slot["Lock"].visible = closed;
            slot["Cup"].visible = !closed;
            slot["Cup"].image_path = CIRCUIT("trial|cup|" + s);
            slot["Cup"].doInitialize(context);
            slot.tooltip_key = CIRCUIT("trial|tip|" + s);
        }
        s = s + 1;
    }
    RygarTrialRoot::Which.text = CIRCUIT("trial|which");
    RygarTrialRoot::gold.text = CIRCUIT("trial|gold");
    RygarTrialRoot::silver.text = CIRCUIT("trial|silver");
    RygarTrialRoot::bronze.text = CIRCUIT("trial|bronze");
    RygarTrialRoot::Best.text = CIRCUIT("trial|best");
    RygarTrialRoot::Map.from_disk = 1;
    RygarTrialRoot::Map.cache = 0;
    RygarTrialRoot::Map.image_path = CIRCUIT("trial|map");
    RygarTrialRoot::Map.doInitialize(context);
    RygarTrialRoot::Bar.visible = CIRCUIT("trial|baron") == "1";
    RygarTrialRoot::Bar::pinch.x = CIRCUIT("trial|barx").toInt() + 0.0;
    RygarTrialRoot::Bar::pinch.w = CIRCUIT("trial|barw").toInt() + 0.0;
)~";
const char kTrialCursor[] = R"~(RygarTrialRoot.setFocus(RygarTrialRoot::Trials["Trial" + CIRCUIT("trial|at")]);)~";
const char kTrialBack[] = R"~(
    main::sound.play("cancel");
    start_page(context, RygarCircuitRoot);
    return 2;
)~";
const char kTrialPick[] = R"~(
    code = CIRCUIT("trial|start");
    if (code == "") {
        main::sound.play("disable");
        openConfirmDialog(context, 2, CIRCUIT("say|circuit.sectors.first"));
        return 2;
    }
    main::sound.play("license_ok");
    context.cursor_visible = 0;
    main::game.race_code = code;
    main::game.major_menu_project = "gtmode";
    main::game.major_menu_page = "RygarTrialRoot";
    main::game.major_menu_widget = "";
    main::menu::MSystem::SetLoadingMode("capture");
    exit_menu(context, "license");
    return 2;
)~";
// back in GT Mode: a platinum's car goes on the list of prizes, and is shown as GT4 shows its own (the Championship Builder's is -1)
const char kPrizes[] = R"~(
    if (CIRCUIT("car|due") != "") {
        if (!main::game.garage.isFull()) { present_list.push(0 - 2); }
    }
)~";
// Back from a run, before the menu it was started from: the credits its new cups brought, counted into the player's; with a car
// to give, GT Mode's prize page next, which comes back here (kPrize)
const char kPrizeFirst[] = R"~(
    if (CIRCUIT("prize|due") != "") {
        render_context.startPage(RygarPrizeRoot);
        return;
    }
)~";
const char kPrizeOpen[] = R"~(
    context.cursor_visible = 0;
    RygarPrizeRoot::OK.visible = 0;
    RygarPrizeRoot::Paper.visible = CIRCUIT("prize|info") != "";
    RygarPrizeRoot::Paper::Prize.text = "";
    RygarPrizeRoot::Paper::Info::label.text = CIRCUIT("prize|info");
    RygarPrizeRoot::Paper::Info::label.adjustScale();
    if (CIRCUIT("prize|cup") != "") {
        RygarPrizeRoot::Paper::model.setModelSetPath(CIRCUIT("prize|cup"), 0, 1, 0);
        RygarPrizeRoot::Paper::model.doInitialize(context);
    }
    RygarPrizeRoot::Paper::Money::label.text = CIRCUIT("prize|money|" + main::game.money);
    context.pushEvent(main::menu::MScriptEvent(context, RygarPrizeRoot, "rygarCount"));
)~";
// As a race's prize is paid (GT4's share/prize_action.ad): the credits written letter by letter, then taken over to the player's by
// a watcher, a unit every third frame. No key gets to a page while a function called by an event waits, so the count is not in here
const char kPrizeCount[] = R"~(
    if (CIRCUIT("prize|info") == "") {
        rygarGo(context);
        return;
    }
    prize = RygarPrizeRoot::Paper::Prize;
    prize.actor = main::menu::MFadeActor(prize, 1.0);
    prize.actor.out = 0;
    prize.actor.warp();
    context.sync(1.0);
    if (CIRCUIT("prize|left") != "0") {
        amount = "C." + main::menu::MUtility::GetMoneyString(CIRCUIT("prize|left").toInt());
        i = 1;
        while (i < amount.size) {
            main::sound.play("select");
            prize.text = amount.substr(0, i);
            context.sync(main::menu::MRandom::GetValue(10, 50).toFloat() / 100.0);
            i = i + 1;
        }
        main::sound.play("select");
        prize.text = amount;
        context.sync(0.5);
        main::sound.play("next");
        context.sync(2.0);
    }
    global rygarWatcher = main::menu::MScriptWatcher(context, rygarStep);
    rygarWatcher.interval = 3;
    rygarWatcher.append();
)~";
const char kPrizeStep[] = R"~(
    prize = RygarPrizeRoot::Paper::Prize;
    if (CIRCUIT("prize|left") != "0") {
        prize.text = "C." + main::menu::MUtility::GetMoneyString(CIRCUIT("prize|step").toInt());
        RygarPrizeRoot::Paper::Money::label.text = CIRCUIT("prize|money|" + main::game.money);
        main::sound.play("cursor");
        return;
    }
    prize.actor.out = 1;
    context.sync(1.0);
    main::sound.play("next");
    RygarPrizeRoot::OK.visible = 1;
    RygarPrizeRoot.setFocus(RygarPrizeRoot::OK);
    context.flushKeyEvent();
    context.cursor_visible = 1;
    rygarWatcher.remove();
    global rygarWatcher = nil;
    prize.actor = nil;
    prize.text = "";
)~";
const char kPrizeKey[] = R"~(CIRCUIT("prize|fast");)~"; // held, as the race's: ten times the unit or more
const char kPrizeKeyUp[] = R"~(CIRCUIT("prize|slow");)~";
const char kPrizeGo[] = R"~(
    if (CIRCUIT("prize|car") != "") {
        if (!main::game.garage.isFull()) {
            CIRCUIT("prize|again");
            quick_work = main::menu::MQuickWork();
            quick_work.selectedCommand = "COMMAND_EXIT";
            context.transition.panOut(context);
            context.transition.syncOut(context);
            LicenseRoot::set_next_start_project();
            context.finish();
            return;
        }
    }
    start_page(context, LicenseRoot);
)~";
const char kPrizeDone[] = R"~(
    if (!RygarPrizeRoot::OK.visible) { return 2; }
    main::sound.play("ok");
    RygarPrizeRoot::rygarGo(context);
    return 2;
)~";
std::string Prizes()
{
    std::string text = Asking(kPrizes);
    if (getenv("GT4_RYGAR_GARAGE_FULL")) // test runs: a garage with no room
        text.replace(text.find("!main::game.garage.isFull()"), strlen("!main::game.garage.isFull()"), "0 == 1");
    return text;
}
const char kPrize[] = R"~(
    if (current_idx >= current_list.size) {
        rygarCode = CIRCUIT("car|again");
        if (rygarCode != "") {
            context.cursor_visible = 0;
            main::game.race_code = rygarCode;
            main::game.major_menu_project = "gtmode";
            main::game.major_menu_page = "RygarTrialRoot";
            main::game.major_menu_widget = "";
            main::menu::MSystem::SetLoadingMode("capture");
            exit_menu(context, "license");
            return;
        }
    }
    if (current_idx < current_list.size) {
        if (current_list[current_idx] == 0 - 2) {
            current_idx = current_idx + 1;
            CarPane.visible = 1;
            PaperPane.visible = 0;
            rygarCar = CIRCUIT("car|take");
            rygarPaints = main::menu::MCarGarage(rygarCar);
            rygarPaint = 0;
            while (rygarPaint < rygarPaints.getColorNum()) {
                CIRCUIT("car|paint|" + (rygarPaint + 1) + "|" + rygarPaints.getColorName(rygarPaint));
                rygarPaint = rygarPaint + 1;
            }
            context.pushEvent(main::menu::MScriptEvent(context, CarPane, "get_car", ["rygar", "", "car", rygarCar, CIRCUIT("car|paint")]));
            return;
        }
    }
)~";
std::string Filled(const char* text, std::initializer_list<std::pair<const char*, std::string>> with)
{
    std::string t = Asking(text);
    for (const auto& [was, now] : with)
        for (size_t at; (at = t.find(was)) != t.npos;)
            t.replace(at, strlen(was), now);
    return t;
}
bool AddPages(std::string& t, const std::string& pages, int count) // to the project's own list, at its end
{
    const size_t first = t.find("children ["), number = first + 10, open = first == t.npos ? first : t.find('{', first), last = t.rfind("RootWindow {");
    if (open == t.npos || last == t.npos || last < open)
        return false;
    t.insert(last, pages);
    t.replace(number, t.find(']', number) - number, std::to_string(atoi(&t[number]) + count));
    return true;
}

// ---- the licence tests' menu before a run, when it is a trial's
const char kMenu[] = R"~(
    if (CIRCUIT("menu|is|" + license_code) == "1") {
        licence_title.text = CIRCUIT("menu|title");
        licence_title.adjustScale();
        Composite_title_bar::licence_name.text = CIRCUIT("say|circuit");
        info_text.text = CIRCUIT("menu|info");
        if (CIRCUIT("menu|best") != "") { Composite_time::besttime.text = CIRCUIT("menu|best"); }
        Buttons::Demo.visible = 0;
        setIconPosition(context);
        Buttons::Start.tooltip_key = CIRCUIT("say|circuit.start");
        Buttons::Next.tooltip_key = CIRCUIT("menu|nexttip");
        Buttons::Exit.tooltip_key = CIRCUIT("say|circuit.exit");
        if (CIRCUIT("menu|gonext") == "1") { LicenseRoot.setFocus(Buttons::Next); }
    }
)~";
const char kNextShown[] = R"~(if (license_code.substr(0, 3) == "l0e") { return CIRCUIT("menu|next|" + license_code).toInt(); })~";
const char kNextOpen[] = R"~(if (license_code.substr(0, 3) == "l0e") { return CIRCUIT("menu|nextopen|" + license_code).toInt(); })~";
const char kNextPress[] = R"~(
    rygarWork = main::menu::MQuickWork();
    if (CIRCUIT("menu|is|" + rygarWork.raceLabel) == "1") {
        if (CIRCUIT("menu|nextopen|" + rygarWork.raceLabel) != "1") {
            main::sound.play("disable");
            openConfirmDialog(context, 2, CIRCUIT("say|circuit.sectors.first"));
            return 2;
        }
    }
)~";
const char kStartPress[] = R"~(CIRCUIT("menu|begun");)~";
const char kRanking[] = R"~(
    if (CIRCUIT("menu|is|" + license_code) == "1") {
        Title::cat.text = CIRCUIT("say|circuit");
        Title::det.text = CIRCUIT("menu|title");
        Title::det.adjustScale();
    }
)~";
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
bool AtItsEnd(std::string& d, const char* function, const char* known, std::initializer_list<const char*> own, const char* text)
{
    Function f;
    if (!Find(d, function, known, f))
        return false;
    std::vector<std::pair<std::string, uint32_t>> slots;
    for (const char* name : own)
        if (const uint32_t slot = !strcmp(name, "context") ? 0 : SlotOf(d, f, name); slot == ~0u)
            return false;
        else
            slots.emplace_back(name, slot);
    return InsertText(d, function, known, f.list.size() - 1, std::move(slots), Asking(text).c_str());
}
}

bool hal::rygar::CircuitLayout(std::string& t)
{
    std::string now = t;
    if (!AddPages(now, Hall() + Trials(), 2) || !AddChild(now, { "TopRoot", "ScrollWindow", "clip", "space" }, Place()))
        return false;
    t.swap(now);
    return true;
}
bool hal::rygar::CircuitScript(std::string& d)
{
    std::string now = d;
    const auto next = { "GTmodeProject", "WheelPopup" };
    const std::pair<const char*, std::string> heads{ "HEADS", N(CircuitHall::kHeads) }, cups{ "CUPS", N(kCups) }, slots{ "SLOTS", N(kSlots) };
    const auto C1 = { "context" };
    const auto C2 = { "context", "event" };
    const auto keys = [](const char* root, const char* page, const char* start) { return Filled(kKeys, { { "ROOT", root }, { "PAGE", page }, { "START", start } }); };
    if (!AddFunctions(now, { "GTmodeProject", "TopRoot", "ScrollWindow", "clip", "space", "RygarCircuit" },
            { FunctionText("onActivate", { "context", "event", "object" }, Asking(kOnMap).c_str()), FunctionText("onEnter", C1, "on_enter(context, RygarCircuit); return 1;"),
                FunctionText("onLeave", C1, "on_leave(context, RygarCircuit); return 1;") },
            true, { "GTmodeProject", "TopRoot", "ScrollWindow", "clip", "space", "ProfessionalHall" }))
        return false;
    const Lines hall{ FunctionText("onInitialize", C1, Asking(kHallOpen).c_str()), FunctionText("onFinalize", C1, Filled(kLeave, { { "ROOT", "RygarCircuitRoot" } }).c_str()),
        FunctionText("onCancel", C1, kHallBack), FunctionText("rygarShow", C1, Filled(kHallShow, { heads, cups }).c_str()), FunctionText("rygarCursor", C1, Asking(kHallCursor).c_str()) };
    const Lines trials{ FunctionText("onInitialize", C1, Asking(kTrialOpen).c_str()), FunctionText("onFinalize", C1, Filled(kLeave, { { "ROOT", "RygarTrialRoot" } }).c_str()),
        FunctionText("onCancel", C1, kTrialBack), FunctionText("rygarShow", C1, Filled(kTrialShow, { slots }).c_str()), FunctionText("rygarCursor", C1, Asking(kTrialCursor).c_str()) };
    if (!AddFunctions(now, { "GTmodeProject", "RygarCircuitRoot" }, hall, true, next) ||
        !AddFunctions(now, { "GTmodeProject", "RygarCircuitRoot", "Cards" }, { FunctionText("onKeyPress", C2, keys("RygarCircuitRoot", "hall", "Card").c_str()), FunctionText("onActivate", C2, Asking(kHallPick).c_str()) }, true, next) ||
        !AddFunctions(now, { "GTmodeProject", "RygarTrialRoot" }, trials, true, next) ||
        !AddFunctions(now, { "GTmodeProject", "RygarTrialRoot", "Trials" }, { FunctionText("onKeyPress", C2, keys("RygarTrialRoot", "trial", "Tria").c_str()), FunctionText("onActivate", C2, Asking(kTrialPick).c_str()) }, true, next))
        return false;
    Function f;
    if (!Find(now, "onLoad", "makeEntitledPresentListByProject", f))
        return false;
    const size_t at = After(now, f, kVariablePush, Path({ "PresentRoot", "makeEntitledPresentListByProject" }, 15), kPop);
    if (at >= f.list.size() || !InsertText(now, "onLoad", "makeEntitledPresentListByProject", at, { { "present_list", 14 } }, Prizes().c_str()) ||
        !InsertText(now, "play", "get_movie", 0, { { "context", 0 } }, Asking(kPrize).c_str()) ||
        !AtItsEnd(now, "get_car", "since garage full you didnot get", { "context", "func" }, R"~(if (func == "rygar") { ToolTip::tip.value = CIRCUIT("car|why"); })~"))
        return false;
    d.swap(now);
    return true;
}
bool hal::rygar::TrialMenuLayout(std::string& t)
{
    return AddPages(t, Prize(), 1);
}
bool hal::rygar::TrialMenuScript(std::string& d)
{
    std::string now = d;
    Function load;
    if (!Find(now, "onLoad", "LicenseRoot", load))
        return false;
    const auto C1 = { "context" };
    const auto next = { "LicenseProject", "RankingRoot" };
    const uint32_t render = SlotOf(now, load, "render_context");
    const std::string own = Word(1) + Text("render_context");
    size_t at = load.list.size(); // its last statement, render_context.startPage(LicenseRoot)
    while (at > 0 && (load.list[at - 1].op != kVariablePush || now.compare(load.list[at - 1].operands, own.size(), own)))
        at--;
    if (!at || render == ~0u || !InsertText(now, "onLoad", "LicenseRoot", at - 1, { { "context", 0 }, { "render_context", render } }, Asking(kPrizeFirst).c_str()) ||
        !AddFunctions(now, { "LicenseProject", "RygarPrizeRoot" }, { FunctionText("onInitialize", C1, Asking(kPrizeOpen).c_str()), FunctionText("rygarGo", C1, Asking(kPrizeGo).c_str()),
            FunctionText("rygarCount", C1, Asking(kPrizeCount).c_str()), FunctionText("rygarStep", C1, Asking(kPrizeStep).c_str()), FunctionText("onKeyPress", C1, Asking(kPrizeKey).c_str()),
            FunctionText("onKeyRelease", C1, Asking(kPrizeKeyUp).c_str()), FunctionText("onCancel", C1, kPrizeDone) }, true, next) ||
        !AddStatic(now, { "LicenseProject", "RygarPrizeRoot" }, "LicenseProject::RygarPrizeRoot", "rygarWatcher") ||
        !AddFunctions(now, { "LicenseProject", "RygarPrizeRoot", "OK" }, { FunctionText("onActivate", C1, kPrizeDone) }, true, next))
        return false;
    if (!InsertText(now, "displaying_next", "race_record", 0, { { "license_code", 0 } }, Asking(kNextShown).c_str()) ||
        !InsertText(now, "available_next", "race_record", 0, { { "license_code", 0 } }, Asking(kNextOpen).c_str()) ||
        !InsertText(now, "onActivate", "COMMAND_NEXT_RACE", 0, { { "context", 0 } }, Asking(kNextPress).c_str()) ||
        !InsertText(now, "onActivate", "COMMAND_START", 0, {}, Asking(kStartPress).c_str()) ||
        !AtItsEnd(now, "onInitialize", "canLoadGhost", { "context", "license_code", "info_text" }, kMenu) || !AtItsEnd(now, "onInitialize", "license_record", { "context", "license_code" }, kRanking))
        return false;
    d.swap(now);
    return true;
}

// ---- what they show

namespace
{
std::string HallText(const std::vector<std::string>& w)
{
    const auto number = [&](size_t i) { return atoi(w[i].c_str()); };
    CircuitHall& h = g.hall;
    const std::string& q = w[1];
    if (q == "enter") // from the world map: at the first circuit with a cup left to win, of those that are open
    {
        g.drawn.assign(g.drawn.size(), -1);
        return "";
    }
    if (q == "held")
    {
        if (const int i = number(2); i > 0 && i < kLicenceCount)
            g.held[i] = true;
        return "";
    }
    if (q == "open")
    {
        std::vector<int> groups;
        for (const Circuit& c : kCircuits)
            groups.push_back(c.licence);
        h.Fill(groups);
        h.Go(g.circuit);
        g.drawn.assign(g.drawn.size(), -1);
        return "";
    }
    if (q == "at")
        return N(h.Slot(h.At()));
    if (q == "key")
        return h.Key(w[2].c_str()) ? "1" : "";
    if (q == "pick") // "": its trials are open; or what is missing
    {
        const Circuit& c = C(h.At());
        g.circuit = h.At(), g.trial = g.first = 0, g.away = false;
        return !c.open ? "locked" : kLicences[c.licence];
    }
    if (q == "count")
    {
        int cups = 0, all = 0;
        for (const Circuit& c : kCircuits)
            for (int i = 0; i < TrialsOf(c) && c.open; i++)
                all++, cups += CircuitTrial(c.first + i).cup > 0;
        return With("circuit.count", cups, all);
    }
    if (q == "head" || q == "heady" || q == "done")
    {
        const int group = h.Head(number(2));
        if (group < 0)
            return "";
        if (q == "heady")
            return N(kTop + h.HeadY(number(2), kHall));
        if (q == "head")
            return Say(("licence." + N(group)).c_str());
        int done = 0, all = 0;
        for (const Circuit& c : kCircuits)
            if (c.licence == group && c.open)
                all++, done += CircuitTrial(c.first + c.sectors).cup > 0;
        const std::string needed = g.held[group] ? "" : Say("circuit.needed");
        if (!all)
            return needed;
        return (needed.empty() ? "" : needed + "   ") + With("circuit.done", done, all);
    }
    if (q == "bary" || q == "barh")
    {
        const int size = std::max(20, kBarH * CircuitHall::kRows / std::max(1, h.Rows()));
        return N(q == "barh" ? size : (kBarH - size) * h.Top() / std::max(1, h.Rows() - CircuitHall::kRows));
    }
    const int card = std::clamp(number(2), 0, CircuitHall::kCards - 1), at = h.Card(card);
    if (q == "on")
        return at < 0 ? "0" : "1";
    if (at < 0)
        return "";
    const Circuit& c = C(at);
    if (q == "y")
        return N(kTop + h.CardY(card, kHall));
    if (q == "new")
        return std::exchange(g.drawn[size_t(card)], at) == at ? "0" : "1";
    if (q == "name")
        return c.name;
    if (q == "photo")
        return std::string("piece/rygar/crs_") + c.course + ".img";
    if (q == "locked")
        return c.open ? "0" : "1";
    if (q == "tip")
        return std::string(c.name) + ". " + (c.open ? With("circuit.tip", int(c.length + 0.5f), int(c.sectors)) : std::string(Say("circuit.locked.why")));
    const int i = number(3);
    if (i >= TrialsOf(c) || i < 0 || !c.open)
        return "";
    if (q == "cup")
        return CupPicture(CircuitTrial(c.first + i));
    if (q == "cupx") // the sectors from the left, the full lap at the right
        return N(i == c.sectors ? kLapX : 5 + i * std::min(kCupW + 1, (kLapX - kCupW - 9) / c.sectors));
    return "";
}
std::string TrialText(const std::vector<std::string>& w)
{
    const Circuit& c = C(g.circuit);
    const std::string& q = w[1];
    const int all = TrialsOf(c);
    if (q == "open") // from the hall, or back from a trial: the cursor on that one
    {
        if (const int driven = CircuitDriven(); std::exchange(g.away, false) && driven >= c.first && driven < c.first + all)
            g.trial = driven - c.first;
        else
            for (g.trial = 0; g.trial + 1 < all && CircuitTrial(c.first + g.trial).cup;) // the first one without a cup
                g.trial++;
        g.first = std::clamp(g.trial - kSlots / 2, 0, std::max(0, all - kSlots));
        return "";
    }
    if (q == "circuit")
        return c.name;
    if (q == "length")
        return With("circuit.length", int(c.length + 0.5f));
    if (q == "photo")
        return std::string("piece/rygar/crs_") + c.course + ".img";
    if (q == "car")
        return c.car;
    if (q == "carinfo")
        return Say((std::string("circuit.tyres.") + c.tyres).c_str());
    if (q == "save") // cups were won: GT4 saves at the next chance
        return CircuitUnsaved() ? "1" : "0";
    if (q == "waits") // its platinum's car, with no room in the garage for it
        return CircuitDue(g.circuit) >= 0 ? Say("circuit.car.waits") : "";
    if (q == "at")
        return N(g.trial - g.first);
    if (q == "key")
    {
        const int was = g.trial;
        if (w[2] == "left" || w[2] == "right")
            g.trial = std::clamp(g.trial + (w[2] == "left" ? -1 : 1), 0, all - 1);
        else if (w[2] == "pageup" || w[2] == "pagedown")
            g.trial = w[2] == "pageup" ? 0 : all - 1;
        g.first = std::clamp(g.first, std::max(0, g.trial - kSlots + 1), g.trial);
        return g.trial == was ? "" : "1";
    }
    if (q == "baron")
        return all > kSlots ? "1" : "0";
    if (q == "barw")
        return N(584 * std::min(all, kSlots) / all);
    if (q == "barx")
        return N(584 * g.first / all);
    const bool slot = !w[2].empty();
    const int place = slot ? g.first + atoi(w[2].c_str()) : g.trial;
    if (q == "on")
        return place < all ? "1" : "0";
    if (place >= all)
        return "";
    const int i = c.first + place;
    const Trial& t = kTrials[i];
    const TrialNow now = CircuitTrial(i);
    if (q == "name" || q == "which")
        return TrialName(i);
    if (q == "time")
        return Clock(now.best);
    if (q == "best")
        return With("circuit.best", Clock(now.best).c_str());
    if (q == "gold" || q == "silver" || q == "bronze")
        return Clock(t.times[q == "gold" ? 1 : q == "silver" ? 2 : 3]);
    if (q == "map")
        return "piece/license_map/" + CircuitCode(i) + ".img";
    if (q == "cup")
        return CupPicture(now);
    if (q == "closed")
        return now.open ? "0" : "1";
    const int left = CircuitPrize(i, 3) - CircuitPrize(i, now.cup);
    if (q == "prize") // what is left to win
        return left ? Money(left) : "";
    if (q == "tip")
        return !now.open ? std::string(Say("circuit.sectors.first")) : left ? With("circuit.trial.tip", TrialName(i).c_str(), int(t.goal - t.start + 0.5f), Money(left).c_str()) :
            With("circuit.trial.won", TrialName(i).c_str(), int(t.goal - t.start + 0.5f));
    if (q == "start")
        return now.open ? (g.away = true, CircuitCode(i)) : "";
    return "";
}
// The car for a circuit's first platinum lap, handed over on GT4's own prize page: the one it was driven in, or the randomizer's
std::string CarText(const std::vector<std::string>& w)
{
    const std::string& q = w[1];
    if (q == "due")
        return CircuitDue() >= 0 ? "1" : "";
    if (q == "take")
    {
        if ((g.given = CircuitDue()) < 0)
            return "";
        CircuitGiven(g.given);
        g.paint = "-";
        const Circuit& c = C(kTrials[g.given].circuit);
        const std::string dealt = hal::VspecDealtCar("circuit " + N(c.id));
        Log("rygar: circuit: the car for the platinum lap of %s: %s", c.name, dealt.empty() ? c.car : dealt.c_str());
        return dealt.empty() ? c.car : dealt;
    }
    if (q == "again") // and then back to the menu of the lap that brought it
    {
        const int trial = std::exchange(g.again, -1);
        return trial < 0 ? "" : (g.away = true, CircuitCode(trial));
    }
    if (g.given < 0)
        return "";
    const Circuit& c = C(kTrials[g.given].circuit);
    if (q == "paint") // any, but the beginners' Vitz in pink where it has it (Spec II's cars: no shop sells that one)
    {
        if (!strcmp(c.course, "20r60r") && w[3].find("Pink") != w[3].npos)
            g.paint = w[2];
        return g.paint;
    }
    return q == "why" ? With("circuit.car", c.name) : "";
}
// The page before the menu, after a run that brought something
std::string PrizeText(const std::vector<std::string>& w)
{
    const std::string& q = w[1];
    static std::vector<TrialRun> won;
    static PrizeCount count;
    int& left = count.left;
    if (q == "due")
    {
        won = CircuitWon();
        count = {};
        for (const TrialRun& r : won)
            left += r.credits;
        return !won.empty() || (CircuitRun().platinum && CircuitDue() >= 0) ? "1" : "";
    }
    if (q == "left")
        return N(left);
    if (q == "money") // the player's, which has the credits already: without those still to count
    {
        std::string digits;
        std::copy_if(w[2].begin(), w[2].end(), std::back_inserter(digits), [](char c) { return c >= '0' && c <= '9'; });
        return Money(std::max(0, atoi(digits.c_str()) - left));
    }
    if (q == "fast")
        return count.Fast(), "";
    if (q == "slow")
        return count.Slow(), "";
    if (q == "step")
        return N(count.Step());
    if (q == "car") // only the lap just driven gives its car now
        return CircuitRun().platinum && CircuitDue() >= 0 ? "1" : "";
    if (q == "again")
        return g.again = CircuitRun().trial, "";
    if (won.empty())
        return "";
    if (q == "cup") // the model of the place that has this cup in a race
    {
        static constexpr const char* kModel[] = { "", "3rd", "2nd", "1st" };
        const TrialNow now = CircuitTrial(won.back().trial);
        return now.platinum ? kAzureCup : "piece/prize/" + std::string(kModel[std::clamp(int(won.back().cup), 1, 3)]) + ".mdl";
    }
    static constexpr const char* kCup[] = { "", "circuit.cup.bronze", "circuit.cup.silver", "circuit.cup.gold", "circuit.cup.platinum" };
    const TrialRun& last = won.back();
    return std::string(C(kTrials[last.trial].circuit).name) + "\n" + With(kCup[CircuitTrial(last.trial).platinum ? 4 : last.cup], TrialName(last.trial).c_str());
}
std::string MenuText(const std::vector<std::string>& w)
{
    const std::string& q = w[1];
    const int named = CircuitTrialOf(w[2].c_str());
    if (q == "is")
        return named >= 0 ? "1" : "0";
    if (q == "begun")
        return CircuitRun(true).trial >= 0 ? "1" : "";
    const int i = named >= 0 ? named : CircuitDriven();
    if (i < 0)
        return "";
    const Trial& t = kTrials[i];
    const Circuit& c = C(t.circuit);
    const TrialNow now = CircuitTrial(i);
    if (q == "next") // it is there once this one has a cup
        return !t.full && now.cup ? "1" : "0";
    if (q == "nextopen")
        return !t.full && CircuitTrial(i + 1).open ? "1" : "0";
    if (q == "nexttip")
        return t.full ? "" : With("circuit.next", TrialName(i + 1).c_str());
    const TrialRun run = CircuitRun();
    const bool fresh = run.trial == i && (run.credits || run.platinum);
    if (q == "gonext")
        return fresh && !t.full && CircuitTrial(i + 1).open ? "1" : "0";
    if (q == "title")
        return std::string(c.name) + " - " + TrialName(i);
    if (q == "best")
        return now.best ? Clock(now.best) : ""; // (after a prize car GT4 has none)
    if (q == "info")
    {
        std::string text;
        static constexpr const char* kCup[] = { "", "circuit.won.bronze", "circuit.won.silver", "circuit.won.gold" };
        if (fresh && run.platinum)
            text += std::string(Say("circuit.won.platinum")) + "\n";
        if (fresh && run.credits)
            text += With(kCup[run.cup], Money(run.credits).c_str()) + "\n";
        if (now.cup < 3) // how far the next cup is
        {
            static constexpr const char* kNext[] = { "circuit.gap.bronze", "circuit.gap.silver", "circuit.gap.gold" };
            const uint32_t to = t.times[3 - now.cup];
            char gap[24];
            if (now.best > to)
                snprintf(gap, sizeof gap, "-%u.%03u", (now.best - to) / 1000, (now.best - to) % 1000), text += With(kNext[now.cup], gap);
        }
        const std::string rules = std::string(Say("circuit.info")) + "\n" +
            With("circuit.info.restart", hal::ModuleOptionWord("rygar", "restart_button").c_str(), hal::ModuleOptionWord("rygar", "restart_key").c_str());
        if (text.empty()) // (there is room for eight lines)
            text = t.full ? With("circuit.info.full", int(c.length + 0.5f)) : With("circuit.info.sector", i - c.first + 1, int(c.sectors), int(t.goal - t.start + 0.5f));
        return text + "\n\n" + rules;
    }
    return "";
}
}

std::string hal::rygar::CircuitText(const char* what)
{
    std::vector<std::string> w;
    for (const char* at = what;; at++)
    {
        const char* bar = strchr(at, '|');
        w.emplace_back(at, bar ? size_t(bar - at) : strlen(at));
        if (!bar)
            break;
        at = bar;
    }
    w.resize(std::max<size_t>(w.size(), 4));
    return w[0] == "say" ? Say(w[1].c_str()) : w[0] == "hall" ? HallText(w) : w[0] == "trial" ? TrialText(w) : w[0] == "menu" ? MenuText(w) : w[0] == "prize" ? PrizeText(w) : w[0] == "car" ? CarText(w) : "";
}

// ---- their pictures

namespace
{
mods::Bytes Fitted(const mods::Image& image, uint32_t w, uint32_t h, uint32_t size, const std::string& what) // always size bytes
{
    mods::Bytes file = image.empty() ? mods::Bytes() : mods::MakePicture(image, w, h, 256);
    if (file.size() != size)
    {
        Log("rygar: circuit: no picture of %s", what.c_str());
        file = mods::MakePicture({ w, h, mods::Bytes(size_t(w) * h * 4) }, w, h, 256);
    }
    return file;
}
// The Circuits pages' own photo, in the pack of one of their five kinds; the packs are read once, for the other cards
mods::Bytes Photo(const char* course, uint32_t size)
{
    static std::mutex lock;
    static std::map<std::string, std::vector<uint8_t>> photos;
    std::lock_guard guard(lock);
    if (photos.empty())
        for (const char* kind : { "RealCircuit", "RoadTrack", "CityCourse", "DirtAndSnow", "DrivingPark" })
            for (Picture& p : Unpack(hal::DiscVolumeFile(("projects/gtmode/US/" + std::string(kind) + ".gpb").c_str())))
                if (p.name.find("/course/img_") != p.name.npos)
                    photos[p.name] = std::move(p.data);
    mods::Image image = ReadPicture(hal::DiscUnpacked(std::move(photos[std::string("image/gtmode/course/img_") + course + ".png"])));
    // (one row of theirs is empty, where their page has the edge of something over it: it gets the row above)
    for (uint32_t y = 1; y < image.h; y++)
        if (image.rgba[size_t(y) * image.w * 4 + 3] < 128)
            memcpy(&image.rgba[size_t(y) * image.w * 4], &image.rgba[size_t(y - 1) * image.w * 4], size_t(image.w) * 4);
    return Fitted(Crop(image, 0, 4, kPhotoW, kPhotoTall), kPhotoW, kPhotoTall, size, course);
}
mods::Bytes Map(int trial, uint32_t size)
{
    const Trial& t = kTrials[trial];
    float length = 0;
    const std::vector<MapPoint> line = CourseLine(hal::DiscVolumeFile((std::string("crs/") + C(t.circuit).course).c_str()), length);
    return Fitted(DrawTrial(line, length, t.start, t.goal, kMapW, kMapH), kMapW, kMapH, size, CircuitCode(trial));
}
uint32_t SizeOf(uint32_t w, uint32_t h) // of a picture of ours with more than sixteen colours
{
    mods::Image image{ w, h, mods::Bytes(size_t(w) * h * 4, 255) };
    for (size_t i = 0; i < size_t(w) * h; i++)
        image.rgba[i * 4] = uint8_t(i);
    return uint32_t(mods::MakePicture(image, w, h, 256).size());
}
}

void hal::rygar::CircuitFiles(const ReadVolume& read, std::vector<VolumeFile>& files)
{
    // the pages' own packs: GT4's background and cups, an azure cup made from the silver one, and our icons
    std::vector<Picture> pack;
    const auto take = [&](const char* from, std::initializer_list<const char*> names) {
        for (const Picture& p : Unpack(read(from)))
            if (std::any_of(names.begin(), names.end(), [&](const char* n) { return p.name == n; }))
                Put(pack, p);
    };
    take("projects/gtmode/US/RealCircuit.gpb", { "image/gtmode/course/bg_RealCircuit.png" });
    take("projects/gtmode/US/EventCourseRoot.gpb", { "image/gtmode/license/gold.png", "image/gtmode/license/silver.png", "image/gtmode/license/bronze.png", "image/gtmode/car/env_license.png" });
    const size_t known = pack.size();
    for (const Picture& p : pack)
        if (p.name == "image/gtmode/license/silver.png")
        {
            mods::Image cup = ReadPicture(DiscUnpacked(p.data));
            for (size_t i = 0; i < cup.rgba.size(); i += 4)
                Azure(&cup.rgba[i], Light(&cup.rgba[i]) / 255);
            if (!cup.empty())
                Put(pack, { "image/rygar/platinum.png", mods::MakePicture(cup, cup.w, cup.h, 256) });
            break;
        }
    for (const Icon& i : kIcons)
        if (!strcmp(i.name, "no_cup") || !strcmp(i.name, "lock"))
            if (const mods::Image picture = mods::ReadImage(i.png, i.size); !picture.empty())
                Put(pack, { "image/rygar/" + std::string(i.name) + ".png", mods::MakePicture(picture, picture.w, picture.h, 256) });
    for (const char* page : { "RygarCircuitRoot", "RygarTrialRoot" })
        files.push_back({ std::string("projects/gtmode/US/") + page + ".gpb", Pack(pack) });
    std::vector<Picture> prize = Unpack(read("projects/quick-event/US/PrizeRoot.gpb"));
    for (const Picture& p : pack)
        Put(prize, p);
    files.push_back({ "projects/quick-license/US/RygarPrizeRoot.gpb", Pack(prize) });
    std::vector<Picture> places = Unpack(read(kMapPack));
    if (AddMapIcon(places, g_mapIcon); g_mapIcon.on)
        files.push_back({ kMapPack, Pack(places) });
    CupModel cup(read("race/trophy.mdl")); // and the one at the finish
    if (const char* wrong = cup.AddAzure(); *wrong)
        Log("rygar: circuit: no azure cup at the finish: race/trophy.mdl, %s", wrong);
    else
        files.push_back({ "race/trophy.mdl", std::move(cup.f()) });
    PrizeCupModel azure(read("piece/prize/2nd.mdl")); // and the one on the page of the credits
    if (const char* wrong = azure.MakeAzure(); *wrong)
        Log("rygar: circuit: no azure cup on the prize page: piece/prize/2nd.mdl, %s", wrong);
    files.push_back({ kAzureCup, std::move(azure.f()) });
    // photos and maps are made as a page first shows them
    const uint32_t photo = SizeOf(kPhotoW, kPhotoTall), map = SizeOf(kMapW, kMapH);
    for (const Circuit& c : kCircuits)
        files.push_back({ std::string("piece/rygar/crs_") + c.course + ".img", {}, photo, [course = c.course, photo] { return Photo(course, photo); } });
    for (int i = 0; i < int(std::size(kTrials)); i++)
        files.push_back({ "piece/license_map/" + CircuitCode(i) + ".img", {}, map, [i, map] { return Map(i, map); } });
    Log("rygar: the Circuit Experience's pictures, %zu of 5 in GT4's own packs", known);
}
