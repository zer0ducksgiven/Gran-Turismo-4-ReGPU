// The used car dealer: GT4's three used car lots (UsedCarRoot, a page a lot) as one list with filters, two cars a row, each
// drawn live in its own paint. The cars, their prices, paints, miles and what is sold stay GT4's (and Z-tune's): the page
// makes them from the week's lists with GT4's own numbers. The list itself is dealer_list.h; the page's script asks here for
// what to show (DealerText). From an event's page (Buy Used) it has only the cars the event takes.
#include "hal/rygar/dealer.h"
#include "hal/rygar/car_photos.h"

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <unordered_map>

#include "hal/disc_volume.h"
#include "hal/game_abi.h"
#include "hal/mod_car4.h"
#include "hal/mod_mesh.h"
#include "hal/modules.h"
#include "hal/rygar/dealer_list.h"
#include "hal/rygar/features.h"
#include "hal/rygar/icons.h"
#include "hal/rygar/page.h"
#include "hal/rygar/texts.h"
#include "hal/vspec.h"
#include "host/log.h"

extern "C" void GT4_GAME_ABI gt4_keyboard_numbers(const char* help); // runtime/number_keyboard.c

namespace
{
using namespace hal::script;
using namespace hal::rygar;

constexpr int kTop = 128, kCardW = 288, kCardH = 98, kStep = 101, kColumn[2] = { 22, 317 }, kBarH = 2 * kStep + kCardH;
struct Menu
{
    const char* name;
    int x, y;
    const char* text;
};
constexpr int kMenuW = 192, kMenuX[3] = { 22, 224, 426 }, kMenuY[2] = { 61, 101 }; // two rows of three
constexpr Menu kMenus[] = { { "Country", kMenuX[0], kMenuY[0], "dealer.country" }, { "Maker", kMenuX[1], kMenuY[0], "dealer.maker" },
    { "Train", kMenuX[2], kMenuY[0], "dealer.train" }, { "Sort", kMenuX[2], kMenuY[1], "dealer.sort" } };
// the prices: typed on GT4's own keyboard, at most kDigits digits
constexpr Menu kPrices[] = { { "Least", kMenuX[0], kMenuY[1], "dealer.least" }, { "Most", kMenuX[1], kMenuY[1], "dealer.most" } };
constexpr size_t kDigits = 7;
constexpr const char* kSorts[DealerList::kSorts] = { "sort.cheap", "sort.dear", "sort.powerful", "sort.weak", "sort.newest", "sort.oldest" };

struct State
{
    DealerList list;
    std::vector<int> drawn = std::vector<int>(DealerList::kCards, -2); // the car each card shows
    std::set<std::string> owned;
    std::string event, race; // the event it is open for: its name and its race's code; "": none
    enum { kNo, kGo, kOpen, kBack } from = kNo; // Buy Used was pressed; the page is open for it; it is left again
    std::string open;        // the number of the car whose own page is open
    int typing = -1;         // the price that is being typed, its digits so far
    std::string typed;
} g;

}

std::string hal::rygar::Mark(const char* name, const std::string& rect, const char* picture)
{
    return Node("ImageFace", Box(name, rect, "visible digit {0}\nimage_path string {\"image/rygar/" + std::string(picture) + ".png\"}\n"));
}
// Z-tune's badges for its random lots (UsedTagsLayout in vspec_script.cpp), in a card's size
std::string hal::rygar::Badge(const char* name, const char* word, const std::string& colour, int x, int y, int w)
{
    return Node("Composite", Box(name, Rect(x, y, w, 14), "visible digit {0}\n" + Children({ Plain("edge", Rect(0, 0, w, 14), colour), Plain("fill", Rect(1, 1, w - 2, 12), Rgba(255, 250, 240, 235)),
        Words("label", Rect(0, 0, w, 14), colour, "hb_24", "4", "0.5", {}, word) })));
}
// a word over the car, at a slant
std::string hal::rygar::Stamp(const char* name, const std::string& colour, const std::string& more)
{
    return Words(name, Rect(14 - kAim, 40, 136, 40), colour, "hb_24", "4", "1", "visible digit {0}\nrotate digit {-12}\nshadow digit {2}\nshadow_color RGBA {0 0 0 191}\n" + more);
}
// the paint, the car, its name and price, what it is, and marks
std::string hal::rygar::Card(const char* name, int c, const std::string& face, const Lines& marks)
{
    const std::string ink = Rgba(40, 40, 44, 255);
    const auto at = [](int x) { return N(x - kAim) + " "; };
    Lines in{
        Plain("bg", at(0) + "0 " + N(kCardW) + " " + N(kCardH), Rgba(255, 255, 255, 84)),
        Plain("lit", at(0) + "0 " + N(kCardW) + " " + N(kCardH), Rgba(255, 255, 255, 120), "visible_condition digit {2}\nvisible_compare digit {2}\n"),
        Node("ColorChipFace", Box("chip", at(0) + "0 9 " + N(kCardH), "image_path0 string {\"image/arcade/car/chip_metalic.png\"}\nimage_path1 string {\"image/arcade/car/chip_solid.png\"}\n")),
        face,
        Node("ImageFace", Box("CarPic", at(28) + "26 112 70", "visible digit {0}\nfrom_disk digit {1}\n")),
        Words("Name", at(16) + "5 178 20", Rgba(110, 0, 0, 255), "hb_24", "3", "0.72", "skew vector {-12 0}\n"),
        Words("Price", at(200) + "5 82 20", Rgba(0, 0, 0, 255), "hb_24", "5", "0.72"),
    };
    for (int i = 0; i < 4; i++)
        in.push_back(Words(("Spec" + N(i)).c_str(), at(158) + N(30 + i * 16) + " 104 16", ink, "hm_16", "3", "0.8"));
    in.push_back(Mark("Owned", at(260) + "74 22 22", "owned"));
    in.insert(in.end(), marks.begin(), marks.end());
    return Node("Composite", Box(name, N(kColumn[c % 2] + kAim) + " " + N(kTop + c / 2 * kStep) + " " + N(kCardW - kAim) + " " + N(kCardH),
        "can_focus digit {1}\ntooltip digit {1}\nhas_script digit {1}\ncursor_align digit {0}\n" + Children(in)));
}
// the showroom's car, nearer and from a little above, in a card
std::string hal::rygar::CarFace(const std::string& t)
{
    const size_t page = t.find("name string {\"BuyCarRoot\"}"), from = page == t.npos ? page : t.find("CarFace {", page), to = from == t.npos ? from : t.find("Composite {", from);
    if (to == t.npos)
        return {};
    std::string face = t.substr(from, to - from);
    face.resize(face.find_last_not_of(" \t\r\n") + 1);
    const std::string rect = "geometry rectangle {" + Rect(14 - kAim, 28, 140, 70) + "}";
    for (const auto& [was, now] : { std::pair<const char*, const char*>{ "has_script digit {1}", rect.c_str() }, { "view_angle digit {25}", "view_angle digit {13}" }, { "digit {0.98}", "digit {2.4}" }, { "digit {-3}", "digit {-11.5}" } })
        if (const size_t k = face.find(was); k != face.npos)
            face.replace(k, strlen(was), now);
        else
            return {};
    return face + "\n";
}

namespace
{
// a line to type in, as GT4's own pages have them
std::string Field(const Menu& m)
{
    const auto frame = [&](const char* name, const std::string& when, const std::string& of) {
        std::string pictures;
        const char* const corners[] = { "tl", "bl", "t", "b", "tr", "br" };
        for (int i = 0; i < 6; i++)
            pictures += std::string(corners[i]) + "_image_path string {\"image/DesignWork/inptxt_" + of + N(i + 1) + ".png\"}\n";
        return Node("FrameImageFace", Box(name, "0 0 " + N(kMenuW) + " 24", when + pictures + "frame_width digit {12}\nframe_height digit {12}\n"));
    };
    return Node("Composite", Box(m.name, Rect(m.x, m.y, kMenuW, 24), "can_focus digit {1}\ntooltip digit {1}\nhas_script digit {1}\ncursor_align digit {3}\ntooltip_key string {\"" + std::string(Say("dealer.tip.price")) + "\"}\n" + Children({
        frame("bg", "visible_compare digit {2}\n", ""), frame("bgf", "visible_condition digit {2}\nvisible_compare digit {2}\n", "o"),
        Words("value", "11 1 " + N(kMenuW - 20) + " 24", Rgba(0, 0, 0, 255), "hm_16", "3", "0.875") })));
}
std::string MenuItem(const Menu& m)
{
    return Node("Composite", Box((std::string(m.name) + "Item").c_str(), "0 0 " + N(kMenuW) + " 24", Children({
        Plain("bgf", "-1 0 " + N(kMenuW + 1) + " 24", Rgba(184, 132, 46, 222), "visible_condition digit {2}\nvisible_compare digit {2}\n"),
        Plain("bgi", "-1 0 " + N(kMenuW + 1) + " 24", Rgba(128, 128, 128, 222), "visible_condition digit {8}\nvisible_compare digit {8}\n"),
        Node("ImageFace", Box("dot", "4 10 4 4", "visible_condition digit {1}\nvisible_compare digit {1}\ncolor [1] {\nRGBA {71 71 80 255}\n}\nimage_path string {\"image/system/dot.png\"}\n")),
        Words("label", "10 1 " + N(kMenuW - 32) + " 24", Rgba(0, 0, 0, 255), "hm_16", "3", "0.875") })));
}

// The page's script. DEALER("x") is what DealerText gives for x.
const char kOpen[] = R"~(
    UsedCarRoot::hidden.visible = 0;
    back = last_focus;
    week = main::game.calendar.getElapsedWeek(100);
    UsedCarModule.load("usedcar/" + main::game.option.game_zone + "_used%04d".format(week));
    if (main::game.used_car.week != week) {
        delayOpenConfirmDialog(context, context.translate(UsedCarRoot, "used cars updated"));
        back = nil;
    } else {
        rygarTip = main::menu::MUtility::GetFormatString("@rygar", "tip|dealer");
        if (rygarTip != "") { rygarDelayTip(context, UsedCarRoot, rygarTip); }
    }
    set_last_focus(nil);
    if (back == nil) { back = ""; }
    DEALER("open|" + back);
    enterPage(context, UsedCarRoot, "UsedCarTitle");
    mine = main::game.garage.pickup("all", "all", "all");
    i = 0;
    while (i < mine.size) {
        DEALER("owned|" + mine[i].getCarLabel());
        i = i + 1;
    }
    code = nil;
    won = 0;
    race = DEALER("event|code");
    if (race != "") {
        code = extractSubRaceCode(race);
        won = DEALER("event|won") == "1";
        i = 0;
        while (i < code.size) {
            if (main::game.race_record.getUnit(code[i]).result != "1") { won = 0; }
            i = i + 1;
        }
    }
    all = [];
    ids = [];
    lots = ["JP", "US", "EU"];
    r = 0;
    while (r < 3) {
        shop = ShopTable[lots[r]];
        car_list = UsedCarModule::UsedCarData["usedcar_" + shop + "_carlist"];
        col_list = UsedCarModule::UsedCarData["color_" + shop + "_carlist"];
        seed = (week + 11) * 100 + ShopTable[lots[r] + "_seed"];
        id_offset = ShopTable[lots[r] + "_offset"];
        i = 0;
        while (i < car_list.size) {
            meter = -1;
            if (week > METERWEEK) {
                if (main::menu::MRandom::GetValue(0, 100, seed * (i + 1)) == 0) { meter = main::menu::MRandom::GetValue(10000, 15000, seed * (i + 1)); }
            }
            label = car_list[i];
            cg = main::menu::MCarGarage(label);
            cg.makeUsed(seed + i * 111, col_list[i], meter);
            cg.updateCurrentStatus();
            fits = 1;
            if (code != nil) {
                rules = getViolatedRegulatoin(cg, code[0]);
                if (rules.violated != nil) {
                    if (rules.violated) { fits = 0; }
                }
                if (won) { fits = rules.tiretype == nil; }
            }
            sold = 0;
            if (main::game.used_car.get(week, i + id_offset)) { sold = 1; }
            train = cg.getDTrainType();
            if (train == nil) { train = "--"; }
            DEALER("car|" + (i + id_offset).toString() + "|" + label + "|" + cg.getUsedPrice().toString() + "|" + cg.getCurrentPower().toString() + "|" + cg.getCurrentWeight().toString() +
                "|" + main::menu::MCarData::GetModelYear(label).toString() + "|" + train + "|" + main::menu::MCarData::GetCountry(label) + "|" + main::menu::MCarData::GetTuner(label) + "|" + sold + "|" + fits +
                "|" + main::menu::MUtility::GetFormatString("@usedrare", label) + "|" + main::menu::MUtility::GetFormatString("@usedtuned", label) +
                "|" + main::menu::MUtility::GetFormatString("@usedpower", label) + "|" + main::menu::MUtility::GetFormatString("@usedtorque", label));
            all.push(cg);
            ids.push(i + id_offset);
            i = i + 1;
        }
        r = r + 1;
    }
    UsedCarRoot::rygarCars = all;
    UsedCarRoot::rygarIds = ids;
    UsedCarRoot::rygarWeek = week;
    pic = DEALER("mode") == "pic";
    UsedCarRoot::rygarPic = pic;
    i = 0;
    while (i < 6) {
        card = UsedCarRoot::Cards["Card" + i];
        face = card["CarFace"];
        face.visible = !pic;
        card["CarPic"].visible = pic;
        if (!pic) { rygarFace(context, face); }
        i = i + 1;
    }
    rygarList(context, "");
    if (!pic) {
        i = 0;
        while (i < 6) {
            face = UsedCarRoot::Cards["Card" + i]["CarFace"];
            if (face.car_model != nil) { face.car_model.alphaInterpolateSpeed = 24.2; }
            i = i + 1;
        }
    }
    rygarCursor(context);
)~";
// the list as it is chosen now; but: the menu it was chosen in, which stays as it is
const char kList[] = R"~(
    DEALER("refresh");
    if (but != "Country") { rygarFill(context, "Country"); }
    if (but != "Maker") { rygarFill(context, "Maker"); }
    if (but != "Train") { rygarFill(context, "Train"); }
    if (but != "Sort") { rygarFill(context, "Sort"); }
    rygarPrices(context);
    UsedCarRoot::Event.text = DEALER("event|line");
    UsedCarRoot::Event.adjustScale();
    UsedCarRoot::Empty.text = DEALER("empty");
    rygarShow(context);
)~";
const char kFill[] = R"~(
    menu = UsedCarRoot::Filters[name];
    vbox = menu["popup"]["vbox"];
    vbox.clearWindow(context);
    n = DEALER("options|" + name).toInt();
    i = 0;
    while (i < n) {
        item = UsedCarRoot::hidden[name + "Item"].doCopy();
        text = DEALER("option|" + name + "|" + i);
        value = DEALER("value|" + name + "|" + i);
        if (text == "") {
            if (name == "Country") { text = context.translate(GarageRoot, "NATION|" + value); }
            if (name == "Maker") { text = context.translate(GarageRoot, "TunerName", value); }
            if (name == "Train") { text = context.translate(UsedCarRoot, "DriveTrainName", value); }
        }
        item["label"].text = text;
        item["label"].adjustScale();
        vbox.appendChild(context, item);
        i = i + 1;
    }
    menu.applyAppend(context);
    menu.setIndex(context, DEALER("chosen|" + name).toInt());
)~";
// the prices as they are, or as far as they are typed
const char kPriceTexts[] = R"~(
    UsedCarRoot::Filters::Least["value"].text = DEALER("price|0");
    UsedCarRoot::Filters::Least["value"].adjustScale();
    UsedCarRoot::Filters::Most["value"].text = DEALER("price|1");
    UsedCarRoot::Filters::Most["value"].adjustScale();
)~";
const char kPriceOpen[] = R"~(
    main::sound.play("ok");
    DEALER("type|WHICH|open");
    UsedCarRoot::rygarPrices(context);
    context.openOSKeyboard(PLACE);
    return 2;
)~";
// a digit, a delete or a return; any other key: what is typed is taken, and the key does what it does
const char kPriceKeys[] = R"~(
    did = DEALER("type|WHICH|" + event.keysym);
    if (did == "") { return 0; }
    if (did == "typed") { UsedCarRoot::rygarPrices(context); return 2; }
    context.closeOSKeyboard();
    UsedCarRoot::rygarList(context, "");
    if (did == "left") { return 0; }
    return 2;
)~";
const char kPriceLeft[] = R"~(
    if (DEALER("type|WHICH|leave") != "") { context.closeOSKeyboard(); UsedCarRoot::rygarList(context, ""); }
)~";
// (a car GT4 loads fades in over two seconds, its pages have one: here in a fifth of one)
const char kShow[] = R"~(
    c = 0;
    while (c < 6) {
        card = UsedCarRoot::Cards["Card" + c];
        i = DEALER("card|" + c).toInt();
        card.visible = i >= 0;
        card.can_focus = i >= 0;
        if (i >= 0) {
            card.y = DEALER("y|" + c).toInt() + 0.0;
            if (DEALER("new|" + c) == "1") {
                cg = UsedCarRoot::rygarCars[i];
                if (UsedCarRoot::rygarPic) {
                    rygarPicture(context, card, cg, DEALER("pict|" + c + "|" + cg.getCarLabel() + "|" + cg.getColorIndex().toString()));
                } else {
                    face = card["CarFace"];
                    face.car_garage = cg;
                    if (face.car_model != nil) { face.car_model.alphaInterpolateSpeed = 0.2; }
                    rygarTurn(face, 0);
                }
                card["chip"].setData(cg);
                card["Name"].text = cg.short_name;
                card["Name"].adjustScale();
                card["Price"].text = "Cr." + main::menu::MUtility::GetMoneyString(cg.getUsedPrice());
                card["Price"].adjustScale();
                train = cg.getDTrainType();
                if (train == nil) { train = "--"; }
                card["Spec0"].text = context.translate(UsedCarRoot, "DriveTrainName", train);
                power = DEALER("now|power|" + c);
                if (power == "") { power = cg.getCatPs("%d%s/%s%s"); }
                torque = DEALER("now|torque|" + c);
                if (torque == "") { torque = cg.getCatTq("%.2t%s/%s%s"); }
                card["Spec1"].text = power;
                card["Spec2"].text = torque;
                card["Spec3"].text = cg.getOdometer("%.1t%s");
                card["Spec0"].adjustScale();
                card["Spec1"].adjustScale();
                card["Spec2"].adjustScale();
                card["Spec3"].adjustScale();
                card["SoldOut"].visible = DEALER("is|sold|" + c) == "1";
                card["Owned"].visible = DEALER("is|owned|" + c) == "1";
                card["Rare"].visible = DEALER("is|rare|" + c) == "1";
                card["Tuned"].visible = DEALER("is|tuned|" + c) == "1";
            }
            card["Best"].visible = DEALER("is|best|" + c) == "1";
            paint = UsedCarRoot::rygarCars[i].getColorName(UsedCarRoot::rygarCars[i].getColorIndex());
            card.tooltip_key = DEALER("tip|" + c + "|" + UsedCarRoot::rygarCars[i].short_name + "|" + paint);
        }
        c = c + 1;
    }
    UsedCarRoot::Bar::pinch.y = DEALER("bar|y").toInt() + 0.0;
    UsedCarRoot::Bar::pinch.h = DEALER("bar|h").toInt() + 0.0;
    UsedCarRoot::Bar.visible = DEALER("bar|on") == "1";
)~";
// GT4_PHOTO_LIST=file (tools/car_photos.py): the cars the dealer has instead of the week's (as many as fit), a line each: label, paint
const std::vector<std::pair<std::string, int>>& PhotoList()
{
    static const std::vector<std::pair<std::string, int>> list = [] {
        std::vector<std::pair<std::string, int>> l;
        std::ifstream in(getenv("GT4_PHOTO_LIST") ? getenv("GT4_PHOTO_LIST") : "");
        std::string label;
        for (int paint; in >> label >> paint;)
            l.push_back({ label, paint });
        return l;
    }();
    return list;
}
// a card's live car made ready
const char kFace[] = R"~(
    face.image_path = "image/gtmode/car/env_akasaka.png";
    face.doInitialize(context);
    face.action_type = "normal";
    face.quality_level = 1;
    face.mirror = 0;
)~";
// a card's picture (CardPicture's answer). A car to be photographed is loaded as a live one, and not seen (car_photos.h)
const char kPicture[] = R"~(
    img = card["CarPic"];
    if (info.substr(0, 2) == "m|") {
        img.x = 4.0; img.y = 27.0; img.w = 128.0; img.h = 68.0;
    } else {
        img.x = 12.0; img.y = 26.0; img.w = 112.0; img.h = 70.0;
    }
    img.from_disk = 1;
    img.image_path = info.substr(2);
    img.doInitialize(context);
    face = card["CarFace"];
    face.visible = 0;
    take = info.substr(0, 2) == "t|";
    if (info.substr(0, 2) == "n|") { UsedCarRoot::rygarFace(context, face); take = 1; }
    if (take) {
        face.visible = 1;
        face.car_garage = cg;
        UsedCarRoot::rygarTurn(face, 0);
    }
)~";
// the car of the card the cursor is on turns, the others stand still
const char kTurn[] = R"~(
    if (UsedCarRoot::rygarPic) { on = 0; }
    if (face.car_model != nil) {
        face.car_model.motion = on;
        if (on == 0) {
            face.car_model.ry = 215.0;
            face.car_model.warp();
        }
    }
)~";
const char kCursor[] = R"~(
    c = DEALER("at");
    if (c == "") { UsedCarRoot.setFocus(UsedCarRoot::Filters::Country); } else { UsedCarRoot.setFocus(UsedCarRoot::Cards["Card" + c]); }
)~";
const char kKeys[] = R"~(
    k = "";
    if (event.keysym == 65362) { k = "up"; }
    if (event.keysym == 65364) { k = "down"; }
    if (event.keysym == 65361) { k = "left"; }
    if (event.keysym == 65363) { k = "right"; }
    if (event.keysym == 65480) { k = "pageup"; }
    if (event.keysym == 65490) { k = "pagedown"; }
    if (k == "") { return 0; }
    w = UsedCarRoot.getFocusedWidget();
    if (w == nil) { return 0; }
    if (w.name.substr(0, 4) != "Card") { return 0; }
    DEALER("focus|" + w.name.substr(4));
    to = DEALER("key|" + k);
    if (to == "") { return 2; }
    main::sound.play("cursor");
    if (to == "filters") {
        if (w.name == "Card" + (w.name.substr(4).toInt() / 2 * 2)) { UsedCarRoot.setFocus(UsedCarRoot::Filters::Least); } else { UsedCarRoot.setFocus(UsedCarRoot::Filters::Sort); }
        return 2;
    }
    UsedCarRoot::rygarShow(context);
    if (DEALER("at") == w.name.substr(4)) {
        UsedCarRoot["Common"]["ToolTip"]["tip"].value = w.tooltip_key;
        UsedCarRoot::rygarTurn(w["CarFace"], 1);
    }
    UsedCarRoot::rygarCursor(context);
    return 2;
)~";
const char kPick[] = R"~(
    w = UsedCarRoot.getFocusedWidget();
    if (w == nil) { return 2; }
    c = w.name.substr(4);
    DEALER("focus|" + c);
    if (DEALER("is|sold|" + c) == "1") { main::sound.play("disable"); return 2; }
    i = DEALER("card|" + c).toInt();
    main::sound.play("ok");
    DEALER("leave|" + UsedCarRoot::rygarIds[i]);
    BuyCarRoot::openUsedCar(context, UsedCarRoot::rygarCars[i], UsedCarRoot::rygarWeek, UsedCarRoot::rygarIds[i], UsedCarRoot);
    return 2;
)~";
const char kClose[] = R"~(
    UsedCarRoot::rygarCars = nil;
    UsedCarRoot::rygarIds = nil;
    UsedCarRoot::Filters::Country::popup::vbox.clearWindow(context);
    UsedCarRoot::Filters::Maker::popup::vbox.clearWindow(context);
    UsedCarRoot::Filters::Train::popup::vbox.clearWindow(context);
    UsedCarRoot::Filters::Sort::popup::vbox.clearWindow(context);
)~";
// back to the event's page it was opened from, or (GT4's own lines after this) to the map
const char kBack[] = R"~(
    if (DEALER("event|code") != "") {
        DEALER("event|end");
        main::sound.play("cancel");
        start_page(context, EventHallRoot);
        return 2;
    }
)~";
// a car bought for an event: to the event with it
const char kBought[] = R"~(
    if (BuyCarRoot::current_type == "used") {
        if (DEALER("event|code") != "") {
            if (main::game.used_car.get(BuyCarRoot::current_week, BuyCarRoot::current_idx)) {
                DEALER("event|end");
                BuyCarRoot::return_page = EventHallRoot;
            }
        }
    }
)~";
std::string Asking(const std::string& text) { return hal::rygar::HostCalls(text, "DEALER", "dealer"); }
}

bool hal::rygar::DealerLayout(std::string& t)
{
    size_t at = t.find("name string {\"UsedCarRoot\"}"), end = t.find("name string {\"BuyCarRoot\"}");
    if (at == t.npos || end == t.npos || end < at)
        return false;
    at = t.rfind("RootWindow {", at), end = t.rfind("RootWindow {", end);
    const std::string face = CarFace(t); // the page's car: BuyCarRoot's
    if (at == t.npos || end <= at || face.empty())
        return false;
    const Lines marks{ Mark("Best", Rect(14 - kAim, 26, 24, 24), "best"), Badge("Rare", "RARE", Rgba(150, 20, 20, 255), 14 - kAim), Badge("Tuned", "TUNED", Rgba(230, 120, 0, 255), 67 - kAim),
        Stamp("SoldOut", Rgba(230, 134, 0, 255), "key string {\"SOLDOUT\"}\n") };
    Lines cards, menus, items;
    for (int c = 0; c < DealerList::kCards; c++)
        cards.push_back(Card(("Card" + N(c)).c_str(), c, face, marks));
    const auto label = [](const Menu& m) { return Words((std::string(m.name) + "Label").c_str(), Rect(m.x + 2, m.y - 13, kMenuW, 12), Rgba(0, 0, 0, 255), "hm_16", "3", "0.72", {}, Say(m.text)); };
    for (const Menu& m : kPrices)
        menus.push_back(label(m)), menus.push_back(Field(m));
    for (int i = 3; i >= 0; i--) // (the lower row first: the upper one's lists open over it)
        menus.push_back(label(kMenus[i])), menus.push_back(DropDown(kMenus[i].name, kMenus[i].x, kMenus[i].y, kMenuW, kMenuW)), items.push_back(MenuItem(kMenus[i]));
    Lines page{
        Node("ImageFace", Box("bg", "0 0 640 480", "image_path string {\"image/gtmode/usedcar/used_bg.png\"}\n")),
        Shade("bg0", "0 400 640 80", { Rgba(0, 0, 0, 0), Rgba(0, 0, 0, 0), Rgba(0, 0, 0, 255), Rgba(0, 0, 0, 255) }),
        Words("Event", Rect(kMenuX[2] + 52, kMenuY[1] - 17, kMenuW - 54, 20), Rgba(255, 176, 48, 255), "hb_24", "5", "0.6", "shadow digit {1.2}\nshadow_color RGBA {0 0 0 220}\n"),
        Words("Empty", "60 230 520 60", Rgba(0, 0, 0, 255), "hm_16", "4", "1", "multiline digit {1}\n"),
        Node("Composite", Box("Cards", "0 0 640 480", "has_script digit {1}\n" + Children(cards))),
        Node("Composite", Box("Bar", "612 " + N(kTop) + " 6 " + N(kBarH), Children({ Plain("bg", "0 0 6 " + N(kBarH), Rgba(0, 0, 0, 89), "round digit {4}\n"),
            Plain("pinch", "0 0 6 60", Rgba(255, 255, 255, 204), "round digit {2}\n") }))),
        Node("Composite", Box("Filters", "0 0 640 480", Children(menus))),
        Node("Composite", Box("hidden", "0 0 640 480", "visible digit {0}\n" + Children(items))),
        // GT4's own list, which its script names: never seen
        Node("ScrollBox", Box("ScrollBox", "0 0 1 1", "visible digit {0}\n" + Children({ Node("SelectBox", Box("SelectBox", "0 0 1 1", "has_script digit {1}\n")) }))),
    };
    Lines head = Head();
    head.resize(2); // (GT4's own shades, without the band)
    page.insert(page.begin() + 1, head.begin(), head.end());
    t.replace(at, end - at, "RootWindow {\nname string {\"UsedCarRoot\"}\nhas_script digit {1}\n" + Children(page) + "bgm string {\"MAP\"}\n}\n");
    return true;
}

bool hal::rygar::DealerScript(std::string& d)
{
    std::string now = d;
    Function f;
    // GT4's page makes each car with these numbers; one that does it otherwise is left as it is
    if (!Find(now, "onInitialize", "usedcar/", f))
        return false;
    for (uint32_t n : { 11u, 111u, 10000u, 15000u })
        if (std::none_of(f.list.begin(), f.list.end(), [&](const auto& i) { return i.op == kIntConst && !now.compare(i.operands, 4, Word(n)); }))
            return false;
    const size_t week = After(now, f, kVariablePush, Word(1) + Text("meter"), kPop); // meter = -1;  if (week > n) {
    std::string meter;
    for (size_t i = week; i < f.list.size() && i < week + 8; i++)
        if (f.list[i].op == kIntConst)
        {
            uint32_t n;
            memcpy(&n, &now[f.list[i].operands], 4);
            meter = (i + 1 < f.list.size() && f.list[i + 1].op == kUnaryOperator ? "-" : "") + std::to_string(n);
            break;
        }
    if (meter.empty())
        return false;
    std::string open = Asking(kOpen);
    open.replace(open.find("METERWEEK"), 9, meter);
    if (!PhotoList().empty()) // (tools/car_photos.py: these cars, each in the paint asked for)
        for (const auto& [was, is] : { std::pair{ "label = car_list[i];", "label = DEALER(\"list|label\");" }, { "col_list[i], meter);", "DEALER(\"list|paint\").toInt(), -1);" } })
            open.replace(open.find(was), strlen(was), HostCalls(is, "DEALER", "dealer"));
    const auto P = { "GTmodeProject", "UsedCarRoot" };
    const Lines page{ FunctionText("rygarOpen", { "context" }, open.c_str()), FunctionText("rygarList", { "context", "but" }, Asking(kList).c_str()),
        FunctionText("rygarPrices", { "context" }, Asking(kPriceTexts).c_str()), FunctionText("rygarFill", { "context", "name" }, Asking(kFill).c_str()), FunctionText("rygarShow", { "context" }, Asking(kShow).c_str()),
        FunctionText("rygarTurn", { "face", "on" }, kTurn), FunctionText("rygarFace", { "context", "face" }, kFace),
        FunctionText("rygarPicture", { "context", "card", "cg", "info" }, kPicture), FunctionText("rygarCursor", { "context" }, Asking(kCursor).c_str()), FunctionText("rygarClose", { "context" }, Asking(kClose).c_str()) };
    if (!InsertText(now, "onInitialize", "usedcar/", 0, { { "context", 0 } }, "return UsedCarRoot::rygarOpen(context);") ||
        !InsertText(now, "onFinalize", "ScrollBox|UsedCarModule", 0, { { "context", 0 } }, "UsedCarRoot::rygarClose(context);") ||
        !InsertText(now, "onCancel", "ShopTable", 0, { { "context", 0 } }, Asking(kBack).c_str()) ||
        !InsertText(now, "closeUsedCar", "current_idx", 0, { { "context", 0 } }, Asking(kBought).c_str()) || !AddFunctions(now, P, page, false))
        return false;
    for (const char* name : { "rygarCars", "rygarIds", "rygarWeek", "rygarPic" })
        if (!AddStatic(now, P, "GTmodeProject::UsedCarRoot", name))
            return false;
    const auto next = { "GTmodeProject", "UsedCarRoot", "ScrollBox", "SelectBox" };
    if (!AddFunctions(now, { "GTmodeProject", "UsedCarRoot", "Cards" }, { FunctionText("onKeyPress", { "context", "event" }, Asking(kKeys).c_str()), FunctionText("onActivate", { "context", "event" }, Asking(kPick).c_str()) }, true, next))
        return false;
    for (int c = 0; c < DealerList::kCards; c++)
    {
        const std::string card = "Card" + N(c), face = "UsedCarRoot::rygarTurn(UsedCarRoot::Cards::" + card + "[\"CarFace\"], ";
        if (!AddFunctions(now, { "GTmodeProject", "UsedCarRoot", "Cards", card.c_str() }, { FunctionText("onFocusEnter", { "context", "event" }, (face + "1);").c_str()), FunctionText("onFocusLeave", { "context", "event" }, (face + "0);").c_str()) }, true, next))
            return false;
    }
    for (const Menu& m : kMenus)
        if (!AddFunctions(now, { "GTmodeProject", "UsedCarRoot", "Filters", m.name }, { FunctionText("onValueChanged", { "context", "index" },
                Asking("DEALER(\"choose|" + std::string(m.name) + "|\" + index); UsedCarRoot::rygarList(context, \"" + m.name + "\");").c_str()) }, true, next))
            return false;
    for (int b = 0; b < 2; b++)
    {
        const Menu& m = kPrices[b];
        const auto of = [&](std::string text) {
            for (const auto& [word, is] : { std::pair<std::string, std::string>{ "WHICH", N(b) }, { "PLACE", N(m.x) + ", " + N(m.y) + ", " + N(kMenuW) + ", 24" } })
                if (const size_t k = text.find(word); k != text.npos)
                    text.replace(k, word.size(), is);
            return Asking(text);
        };
        if (!AddFunctions(now, { "GTmodeProject", "UsedCarRoot", "Filters", m.name }, { FunctionText("onActivate", { "context", "event" }, of(kPriceOpen).c_str()),
                FunctionText("onKeyPress", { "context", "event" }, of(kPriceKeys).c_str()), FunctionText("onFocusLeave", { "context", "event" }, of(kPriceLeft).c_str()) }, true, next))
            return false;
    }
    d.swap(now);
    return true;
}

namespace
{
std::string Money(const std::string& digits) // 1,234,567
{
    std::string s = digits;
    for (int i = int(s.size()) - 3; i > 0; i -= 3)
        s.insert(size_t(i), ",");
    return s;
}
// What the player does in a price's line (its script's kPriceKeys): "typed", "done", "left" when a key for something else
// ended it, "" when it is none of the line's business
std::string Type(int b, const std::string& what)
{
    enum { kDelete = 0xFF08, kReturn = 0xFF0D };
    const auto begin = [&] {
        if (g.typing != b)
            g.typing = b, g.typed = g.list.Price(DealerList::Bound(b)) ? N(g.list.Price(DealerList::Bound(b))) : "";
    };
    if (what == "open")
    {
        begin();
        gt4_keyboard_numbers(Say("dealer.keyboard"));
        return "typed";
    }
    const int key = atoi(what.c_str());
    if (key == kDelete || (key >= '0' && key <= '9'))
    {
        begin();
        if (key == kDelete)
            g.typed.resize(g.typed.size() - !g.typed.empty());
        else if (g.typed.size() < kDigits && (key != '0' || !g.typed.empty()))
            g.typed += char(key);
        return "typed";
    }
    if (g.typing != b)
        return "";
    g.typing = -1;
    gt4_keyboard_numbers(nullptr);
    g.list.SetPrice(DealerList::Bound(b), atoi(g.typed.c_str()));
    return key == kReturn ? "done" : "left";
}
}

std::string hal::rygar::DealerText(const char* what)
{
    std::vector<std::string> w; // what, its parts
    for (const char* at = what;; at++)
    {
        const char* bar = strchr(at, '|');
        w.emplace_back(at, bar ? size_t(bar - at) : strlen(at));
        if (!bar)
            break;
        at = bar;
    }
    w.resize(std::max<size_t>(w.size(), 16));
    DealerList& l = g.list;
    const auto number = [&](size_t i) { return atoi(w[i].c_str()); };
    const auto menu = [&](const std::string& name) { int i = 0; while (i < 4 && name != kMenus[i].name) i++; return i; };
    const std::string& q = w[0];
    if (q == "open") // from the map, an event, or back from a car's own page: that one keeps the list as it was
    {
        const bool back = !g.open.empty() && w[1] == g.open;
        if (back)
            l.Select(w[1]);
        else
            l.Reset();
        if (g.from != State::kGo && !(back && g.from == State::kOpen))
            g.event.clear(), g.race.clear();
        g.from = g.race.empty() ? State::kNo : State::kOpen;
        g.typing = -1, g.open.clear(), g.owned.clear(), l.Clear(), g.drawn.assign(DealerList::kCards, -2);
        PhotoCards();
    }
    else if (q == "owned")
        g.owned.insert(w[1]);
    else if (q == "car" && !PhotoList().empty() && l.All() == int(PhotoList().size()))
        ; // (the lots have room for more)
    else if (q == "car")
        l.Add({ w[1], w[2], number(3), number(4), number(5), number(6), w[7], w[8], w[9], w[10] == "1", w[11] != "0", g.owned.count(w[2]) != 0, w[12] == "1", w[13] == "1", w[14], w[15] });
    else if (q == "refresh")
    {
        l.Refresh();
        Log("rygar: dealer: %d of %d cars (%s)", l.Shown(), l.All(), DealerPictures() ? "static picture" : "real car");
    }
    else if (q == "options" || q == "option" || q == "value" || q == "chosen" || q == "choose")
    {
        const int m = menu(w[1]);
        if (m == 4)
            return "";
        const bool sort = m == 3;
        const std::vector<std::string> all = sort ? std::vector<std::string>{} : l.Options(DealerList::Filter(m));
        const int i = number(2);
        if (q == "options")
            return N(sort ? DealerList::kSorts : int(all.size()) + 1);
        if (q == "option")
            return sort ? Say(kSorts[std::clamp(i, 0, DealerList::kSorts - 1)]) : i == 0 ? Say("dealer.all") : "";
        if (q == "value")
            return sort || i < 1 || i > int(all.size()) ? "" : all[size_t(i) - 1];
        if (q == "chosen")
            return N(sort ? int(l.Sorting()) : int(std::find(all.begin(), all.end(), l.Chosen(DealerList::Filter(m))) - all.begin() + 1) % (int(all.size()) + 1));
        if (sort)
            l.SortBy(i);
        else
            l.Choose(DealerList::Filter(m), i < 1 || i > int(all.size()) ? "" : all[size_t(i) - 1]);
    }
    else if (q == "price")
    {
        const int b = number(1) != 0;
        if (g.typing == b)
            return Money(g.typed) + "_";
        const int price = l.Price(DealerList::Bound(b));
        return price ? Money(N(price)) : Say("dealer.any");
    }
    else if (q == "type")
        return Type(number(1) != 0, w[2]);
    else if (q == "empty")
        return l.Shown() ? "" : Say(!l.All() ? "dealer.none" : g.event.empty() ? "dealer.none.filter" : "dealer.none.event");
    else if (q == "card")
        return N(l.CarOf(number(1)));
    else if (q == "y")
        return N(kTop + l.PlaceOf(number(1)) * kStep);
    else if (q == "new")
    {
        const int c = std::clamp(number(1), 0, DealerList::kCards - 1), car = l.CarOf(c);
        const bool is = g.drawn[size_t(c)] != car;
        g.drawn[size_t(c)] = car;
        return is ? "1" : "0";
    }
    else if (q == "is")
    {
        const int car = l.CarOf(number(2));
        const DealerList::Car* c = l.At(car);
        return c && (w[1] == "sold" ? c->sold : w[1] == "owned" ? c->owned : w[1] == "rare" ? c->rare : w[1] == "tuned" ? c->tuned : l.Best(car)) ? "1" : "0";
    }
    else if (q == "now") // a tuned car's power or torque, with its parts
    {
        const DealerList::Car* c = l.At(l.CarOf(number(2)));
        return !c ? "" : w[1] == "power" ? c->powerNow : c->torqueNow;
    }
    else if (q == "tip") // the car's name, its paint, and what its marks say
    {
        const int car = l.CarOf(number(1));
        const DealerList::Car* c = l.At(car);
        std::string s = w[2] + (w[3].empty() || w[3] == "-" ? "" : " - " + w[3]);
        if (c)
            s += c->sold ? Say("dealer.tip.sold") : l.Best(car) ? Say("dealer.tip.best") : c->owned ? Say("dealer.tip.owned") : "";
        if (c && !c->sold)
            s += std::string(c->rare ? Say("dealer.tip.rare") : "") + (c->tuned ? Say("dealer.tip.tuned") : "");
        return s;
    }
    else if (q == "bar")
    {
        const int rows = std::max(l.Rows(), DealerList::kRows), h = std::max(kBarH * DealerList::kRows / rows, 16);
        return w[1] == "on" ? (l.Rows() > DealerList::kRows ? "1" : "0") : w[1] == "h" ? N(h) : N(rows == DealerList::kRows ? 0 : (kBarH - h) * l.Top() / (rows - DealerList::kRows));
    }
    else if (q == "at")
        return l.CardAt() < 0 ? "" : N(l.CardAt());
    else if (q == "focus")
        l.Focus(number(1));
    else if (q == "key")
    {
        const char* const keys[] = { "up", "down", "left", "right", "pageup", "pagedown" };
        for (int k = 0; k < 6; k++)
            if (w[1] == keys[k])
            {
                const DealerList::Move m = l.Press(DealerList::Key(k));
                return m == DealerList::kStay ? "" : m == DealerList::kToFilters ? "filters" : "moved";
            }
    }
    else if (q == "leave")
        g.open = w[1];
    else if (q == "list") // (each asked for once, in turn; the last one over and over)
    {
        const auto& list = PhotoList();
        const auto& car = list[std::min(size_t(l.All()), list.size() - 1)];
        return w[1] == "label" ? car.first : N(car.second);
    }
    else if (q == "mode")
        return DealerPictures() ? "pic" : "3d";
    else if (q == "pict")
        return CardPicture(atoi(w[1].c_str()), w[2], atoi(w[3].c_str()));
    else if (q == "say")
        return Say(w[1].c_str());
    else if (q == "event")
    {
        const auto was = g.from;
        if (w[1] == "start") // Buy Used: the event's code and name; then its hall asks whether to go
            g.race = w[2], g.event = w[3], g.open.clear(), g.from = State::kGo;
        else if (w[1] == "go")
            return was == State::kGo ? "1" : "";
        else if (w[1] == "code")
            return g.race;
        else if (w[1] == "line")
            return g.event.empty() ? "" : Say("dealer.event") + g.event;
        else if (w[1] == "won") // (Z-tune: an event you have won has no rules but the tires)
            return VspecOn() && VspecFeature("any_car_won") ? "1" : "0";
        else if (w[1] == "end") // and its hall opens the event's window again
            g.event.clear(), g.race.clear(), g.open.clear(), g.from = State::kBack;
        else if (w[1] == "back")
        {
            if (was == State::kBack)
                g.from = State::kNo;
            return was == State::kBack ? "1" : "";
        }
    }
    return "";
}

bool hal::rygar::DealerPictures()
{
    return hal::ModuleOptionValue(hal::rygar::kId, "dealer_cars") < 0.5;
}

std::string hal::rygar::CarPicture(const std::string& label)
{
    if (label.empty())
        return "";
    static std::unordered_map<std::string, std::string> cache;
    if (const auto it = cache.find(label); it != cache.end())
        return it->second;
    static const std::vector<uint8_t> standIn = hal::DiscVolumeFile("piece/car_pict/disable.img");
    const std::string pict = "piece/car_pict/" + label + ".img";
    const std::vector<uint8_t> bytes = hal::DiscVolumeFile(pict.c_str());
    const std::string res = (!bytes.empty() && bytes != standIn) ? ("p|" + pict) : ("m|piece/car_mini/" + label + ".img");
    cache[label] = res;
    return res;
}

std::string hal::rygar::CardPicture(int card, const std::string& label, int colour)
{
    if (PhotosOn())
        if (const std::string is = PhotoCard(card, label, colour); !is.empty())
            return (is == "take" ? "t|" : is == "first" ? "n|" : "p|") + PhotoTexture(card);
    return CarPicture(label);
}

void hal::rygar::DealerFiles(const ReadVolume& read, std::vector<VolumeFile>& files)
{
    constexpr const char* kLot = "projects/gtmode/US/UsedCarRoot.gpb";
    PhotoFiles(files);
    std::vector<Picture> lot = Unpack(read(kLot));
    size_t n = 0;
    if (!lot.empty())
        for (const char* pack : { "projects/gtmode/US/GarageRoot.gpb", "projects/gtmode/US/BuyCarRoot.gpb" })
            for (const Picture& p : Unpack(read(pack)))
                if (p.name.find("/DesignWork/") != p.name.npos || p.name.find("/popup_item_button") != p.name.npos || p.name == "image/system/dot.png" || p.name == "image/gtmode/car/env_akasaka.png")
                    Put(lot, p), n++;
    if (!lot.empty()) // (the frame of a line to type in)
        for (const Picture& p : Unpack(read("projects/option/US/LANRoot.gpb")))
            if (p.name.find("/DesignWork/inptxt_") != p.name.npos)
                Put(lot, p), n++;
    for (const Icon& i : kIcons)
        if (!strcmp(i.name, "best") || !strcmp(i.name, "owned"))
            if (const mods::Image picture = mods::ReadImage(i.png, i.size); !picture.empty() && !lot.empty())
                Put(lot, { "image/rygar/" + std::string(i.name) + ".png", mods::MakePicture(picture, picture.w, picture.h, 256) }), n++;
    if (n)
        files.push_back({ kLot, Pack(lot) });
    Log("rygar: the used car dealer's pictures, %zu", n);
}
