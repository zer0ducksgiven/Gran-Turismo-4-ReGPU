// Z-tune's Auction as the used car dealer looks (dealer.cpp): the page AuctionMenu keeps its name, its buttons, its cars'
// names (Car1 to Car6) and so all of Z-tune's script (Auction in vspec_script.cpp); only the six rows are cards here, and
// vspecRows, which fills them, is ours. With the dealer or the mod off the page is Z-tune's own.
#include "hal/rygar/auction_page.h"

#include <cstring>
#include <set>
#include <vector>

#include "hal/rygar/dealer.h"
#include "hal/rygar/page.h"
#include "hal/rygar/texts.h"
#include "hal/script_patch.h"
#include "host/log.h"

namespace
{
using namespace hal::script;
using namespace hal::rygar;

// A node of the page, by its name: where it begins and ends in the text (its kind's line to the end of its brackets' line)
bool NodeOf(const std::string& t, const std::string& name, size_t& at, size_t& end)
{
    const size_t named = t.find("name string {\"" + name + "\"}");
    size_t open = named;
    for (int depth = 0; open != t.npos && open-- > 0;)
        if (t[open] == '}')
            depth++;
        else if (t[open] == '{' && depth-- == 0)
            break;
    if (named == t.npos || open >= named)
        return false;
    at = t.rfind('\n', open) + 1; // (the page's first line has one before it too)
    end = open;
    for (int depth = 0; end < t.size(); end++)
        if (t[end] == '{')
            depth++;
        else if (t[end] == '}' && --depth == 0)
            break;
    end = t.find('\n', end);
    return end != t.npos && ++end;
}
bool Remove(std::string& t, const std::string& name)
{
    size_t at, end;
    if (!NodeOf(t, name, at, end))
        return false;
    t.erase(at, end - at);
    return true;
}
// moved by so much, as wide and tall as it is
bool Move(std::string& t, const std::string& name, int dx, int dy)
{
    size_t at, end;
    if (!NodeOf(t, name, at, end))
        return false;
    const char rect[] = "geometry rectangle {";
    const size_t from = t.find(rect, at), to = from == t.npos ? from : t.find('}', from);
    int x, y, w, h;
    if (from >= end || sscanf(t.c_str() + from + strlen(rect), "%d %d %d %d", &x, &y, &w, &h) != 4)
        return false;
    t.replace(from, to - from, rect + Rect(x + dx, y + dy, w, h));
    return true;
}

// The page's script. AUCTION("x") is what AuctionPageText gives for x, BIDS("x") what Z-tune's auction.cpp does.
const char kOpen[] = R"~(
    AUCTION("open");
    mine = main::game.garage.pickup("all", "all", "all");
    i = 0;
    while (i < mine.size) {
        AUCTION("owned|" + mine[i].getCarLabel());
        i = i + 1;
    }
    pic = AUCTION("mode") == "pic";
    i = 1;
    while (i <= 6) {
        card = AuctionMenu::Pane["Car" + i];
        face = card["CarFace"];
        face.visible = !pic;
        card["CarPic"].visible = pic;
        if (!pic) {
            face.image_path = "image/gtmode/car/env_akasaka.png";
            face.doInitialize(context);
            face.action_type = "normal";
            face.quality_level = 1;
            face.mirror = 0;
        }
        i = i + 1;
    }
)~";
const char kRows[] = R"~(
    past = BIDS("view") != "";
    if (past) {
        AuctionMenu::Pane::Title.text = "Last week's sales";
        AuctionMenu::Pane::Week["label"].text = "This week";
    } else {
        AuctionMenu::Pane::Title.text = "This week's race cars and late models";
        AuctionMenu::Pane::Week["label"].text = "Last week";
    }
    AuctionMenu::Pane::Title.adjustScale();
    pic = AUCTION("mode") == "pic";
    shown = 0;
    i = 0;
    while (i < 6) {
        card = AuctionMenu::Pane["Car" + (i + 1)];
        s = i.toString();
        label = BIDS("label|" + s);
        card.visible = label != "";
        card.can_focus = label != "";
        if (label != "") {
            shown = 1;
            cg = main::menu::MCarGarage(label);
            cg.makeUsed(BIDS("seed|" + s).toInt(), 0, -1);
            cg.updateCurrentStatus();
            tuned = main::menu::MUtility::GetFormatString("@usedtuned", label);
            power = main::menu::MUtility::GetFormatString("@usedpower", label);
            torque = main::menu::MUtility::GetFormatString("@usedtorque", label);
            BIDS("made|" + s);
            if (pic) {
                info = AUCTION("pict|" + label);
                img = card["CarPic"];
                if (info.substr(0, 2) == "p|") {
                    img.x = 12.0; img.y = 26.0; img.w = 112.0; img.h = 70.0;
                } else {
                    img.x = 4.0; img.y = 27.0; img.w = 128.0; img.h = 68.0;
                }
                img.from_disk = 1;
                img.image_path = info.substr(2);
                img.doInitialize(context);
            } else {
                face = card["CarFace"];
                face.car_garage = cg;
                if (face.car_model != nil) { face.car_model.alphaInterpolateSpeed = 0.2; }
                UsedCarRoot::rygarTurn(face, 0);
            }
            card["chip"].setData(cg);
            card["Name"].text = cg.short_name;
            card["Name"].adjustScale();
            card["Price"].text = AUCTION("price|" + BIDS("listprice|" + s));
            card["Price"].adjustScale();
            race = BIDS("race|" + s);
            deal = "";
            state = "past";
            if (past) {
                card["Spec0"].text = BIDS("worth|" + s);
                card["Spec1"].text = BIDS("buyer|" + s);
                card["Spec2"].text = "";
                card["Spec3"].text = "";
            } else {
                deal = BIDS("deal|" + s);
                state = BIDS("state|" + s);
                train = cg.getDTrainType();
                if (train == nil) { train = "--"; }
                card["Spec0"].text = context.translate(UsedCarRoot, "DriveTrainName", train);
                if (power == "") { power = cg.getCatPs("%d%s/%s%s"); }
                if (torque == "") { torque = cg.getCatTq("%.2t%s/%s%s"); }
                card["Spec1"].text = power;
                card["Spec2"].text = torque;
                card["Spec3"].text = cg.getOdometer("%.1t%s");
                card["Spec2"].adjustScale();
                card["Spec3"].adjustScale();
            }
            card["Spec0"].adjustScale();
            card["Spec1"].adjustScale();
            card["Race"].visible = race != "";
            card["Tuned"].visible = tuned != "";
            card["Deal"].visible = deal != "";
            card["Sold"].visible = state == "sold";
            card["Won"].visible = state == "won";
            card["Owned"].visible = AUCTION("has|" + label) != "";
            card.tooltip_key = AUCTION("tip|" + state + "|" + deal + "|" + tuned + "|" + label + "|" + cg.short_name + "|" + cg.getColorName(cg.getColorIndex()));
        }
        i = i + 1;
    }
    if (shown == 0) { AuctionMenu::Pane::Title.text = "No cars were sold last week."; }
)~";
std::string Asking(std::string text)
{
    for (size_t at; (at = text.find("BIDS(\"")) != text.npos;)
        text.replace(at, 6, "main::menu::MUtility::GetFormatString(\"@synth\", \"au:");
    return HostCalls(text, "AUCTION", "auction");
}
}

bool hal::rygar::AuctionCards(std::string& t)
{
    size_t at = 0, end = 0;
    const std::string face = CarFace(t);
    if (face.empty() || !NodeOf(t, "AuctionMenu", at, end))
        return false;
    std::string page = t.substr(at, end - at);
    for (int i = 1; i <= kCards; i++)
        if (!Remove(page, "Car" + N(i)))
            return false;
    Remove(page, "Year"); // (the lots' great gavel, which the cards would cover; not there without its picture)
    // the head: as tall as the dealer's filters, with the week's line and your level at the left and the buttons at the right
    for (const char* band : { "ColorFace1", "ColorFace2" })
        if (!Remove(page, band))
            return false;
    if (!Move(page, "Title", 0, 13) || !Move(page, "Sell", 1, 18) || !Move(page, "Week", 3, 18))
        return false;
    for (const char* level : { "lvframe", "lvback", "lvnum", "xptrack", "xpfill", "lvxp" })
        if (!Move(page, level, 0, 28))
            return false;
    const Lines marks{ Badge("Deal", "GOOD DEAL", Rgba(0, 112, 24, 255), 14 - kAim, 28, 70), Badge("Race", "RACE CAR", Rgba(150, 20, 20, 255), 14 - kAim, 80, 62), Badge("Tuned", "TUNED", Rgba(230, 120, 0, 255), 79 - kAim),
        Stamp("Sold", Rgba(230, 134, 0, 255), "text string {\"SOLD\"}\n"), Stamp("Won", Rgba(60, 170, 60, 255), "text string {\"YOURS\"}\n") };
    std::string cards = Shade("rygarHead", "0 47 640 77", { Rgba(20, 20, 20, 150), Rgba(20, 20, 20, 60), Rgba(20, 20, 20, 20), Rgba(20, 20, 20, 90) });
    size_t title, after, shade;
    if (!NodeOf(page, "Title", title, after))
        return false;
    page.insert(title, cards), cards.clear();
    for (int c = 0; c < kCards; c++)
        cards += Card(("Car" + N(c + 1)).c_str(), c, face, marks);
    if (!NodeOf(page, "bg0", shade, after)) // (the shade behind the line at the bottom: the dealer has it under its cards)
        return false;
    page.insert(after, cards);
    t.replace(at, end - at, page);
    return true;
}

bool hal::rygar::AuctionScript(std::string& d)
{
    std::string now = d;
    Function f;
    if (!Find(now, "onInitialize", "vspecRows|AuctionMenu", f))
        return false;
    const size_t entered = After(now, f, kVariablePush, Word(2) + Text("enterPage") + Text("enterPage"), kPop);
    if (entered >= f.list.size() || !InsertText(now, "onInitialize", "vspecRows|AuctionMenu", entered, { { "context", 0 } }, "AuctionMenu::rygarOpen(context);") ||
        !InsertText(now, "vspecRows", "Last week's sales", 0, { { "context", 0 } }, "return AuctionMenu::rygarRows(context);") ||
        !AddFunctions(now, { "GTmodeProject", "AuctionMenu" }, { FunctionText("rygarOpen", { "context" }, Asking(kOpen).c_str()), FunctionText("rygarRows", { "context" }, Asking(kRows).c_str()) }, false))
        return false;
    for (int c = 1; c <= kCards; c++) // the car the cursor is on turns; up from the first row the buttons, and none below the last
    {
        const std::string car = "Car" + N(c), face = "UsedCarRoot::rygarTurn(AuctionMenu::Pane::" + car + "[\"CarFace\"], ";
        const std::string to = std::string("main::sound.play(\"cursor\"); AuctionMenu.setFocus(AuctionMenu::Pane::") + (c % 2 ? "Sell" : "Week") + "); return 2;";
        const std::string keys = c <= 2 ? "if (event.keysym == 65362) { " + to + " } return 0;" : c > kCards - 2 ? "if (event.keysym == 65364) { return 2; } return 0;" : "return 0;";
        if (!AddFunctions(now, { "GTmodeProject", "AuctionMenu", "Pane", car.c_str() }, { FunctionText("onKeyPress", { "context", "event" }, keys.c_str()), FunctionText("onFocusEnter", { "context", "event" }, (face + "1);").c_str()), FunctionText("onFocusLeave", { "context", "event" }, (face + "0);").c_str()) }, true,
                { "GTmodeProject", "WheelPopup" }))
            return false;
    }
    d.swap(now);
    return true;
}

std::string hal::rygar::AuctionPageText(const char* what)
{
    static std::set<std::string> owned;
    std::vector<std::string> w{ "" };
    for (const char* c = what; *c; c++)
        if (*c == '|')
            w.emplace_back();
        else
            w.back() += *c;
    w.resize(std::max<size_t>(w.size(), 7));
    if (w[0] == "open")
        owned.clear();
    else if (w[0] == "owned")
        owned.insert(w[1]);
    else if (w[0] == "mode")
    {
        Log("rygar: auction: %s", DealerPictures() ? "static picture" : "real car");
        return DealerPictures() ? "pic" : "3d";
    }
    else if (w[0] == "pict")
        return CarPicture(w[1]);
    else if (w[0] == "has")
        return owned.count(w[1]) ? "1" : "";
    else if (w[0] == "price") // "Cr. 1,000" as the dealer has it, "Cr.1,000"
    {
        std::string s = w[1];
        std::erase(s, ' ');
        return s;
    }
    else if (w[0] == "tip") // state, deal, tuned, label, name, paint: the line of the card the cursor is on
    {
        std::string s = w[5] + (w[6].empty() || w[6] == "-" ? "" : " - " + w[6]);
        if (w[1] == "past" || w[1] == "sold" || w[1] == "won")
            return s + Say(w[1] == "past" ? "auction.tip.past" : w[1] == "sold" ? "auction.tip.sold" : "auction.tip.won");
        s += Say(!w[2].empty() ? "auction.tip.deal" : "auction.tip.open");
        return s + (owned.count(w[4]) ? Say("dealer.tip.owned") : "");
    }
    return "";
}
