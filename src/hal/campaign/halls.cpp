// The campaign's halls in the menus' scripts (runtime.h): every hall and dealer's event list is the campaign's, in its order
// (AllEvents, which the game's completion goes by, is made of those alone), Z-tune's own events after them; a dealer without
// events has no Event button; a ticket's art is its source's or its hall's; a championship under six cars has its grid.
#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>

#include "hal/campaign/core/campaign.h"
#include "hal/campaign/runtime.h"
#include "hal/mod_events.h"
#include "hal/script_patch.h"
#include "host/log.h"

namespace
{
using namespace hal::script;
namespace camp4 = camp::gt4r::campaign;

// the operands of the first variable a function pushes with that path (and its slot)
std::string Variable(const std::string& d, const Function& f, const std::string& path)
{
    for (const Instruction& i : f.list)
        if (i.op == kVariablePush && !d.compare(i.operands, path.size(), path))
            return d.substr(i.operands, path.size() + 4);
    return {};
}
std::string Own(const std::string& name) { return Word(2) + Text(name) + Text(name); }
uint32_t SlotOf(const std::string& operands)
{
    uint32_t v = 0;
    if (operands.size() >= 4)
        memcpy(&v, &operands[operands.size() - 4], 4);
    return v;
}
bool Fail(const char* what)
{
    Log("campaign: the menus' script has not what \"%s\" is for: left as the disc's", what);
    return false;
}

struct List
{
    std::string name;
    std::vector<std::string> codes, more; // the campaign's; Z-tune's
    bool disc = false;                    // GT Mode has the list
};

std::string Fill(const List& l, bool more)
{
    const std::string header = l.name == "BeginnerHallEvents" || l.disc ? l.name + "[0]" : "\"Race_" + l.name.substr(0, l.name.size() - 6) + "\"";
    std::string t = "global " + l.name + " = [" + header + "];\n";
    for (const std::string& code : l.codes)
        t += l.name + ".push(EventInfo(\"" + code + "\"));\n";
    if (more)
        for (const std::string& code : l.more)
            t += l.name + ".push(EventInfo(\"" + code + "\"));\n";
    return t;
}

// the statics of EventData GT Mode's AllEvents names, in its order
bool DiscLists(const std::string& d, const Function& root, size_t& after, std::vector<std::string>& names)
{
    size_t at = 0;
    while (at < root.list.size() && !(root.list[at].op == kStaticDefine && !d.compare(root.list[at].operands, Text("AllEvents").size(), Text("AllEvents"))))
        at++;
    while (++at < root.list.size() && root.list[at].op != kArrayPush)
        if (root.list[at].op == kVariablePush)
        {
            uint16_t len = 0; // (a count of names, then each name's length and letters)
            memcpy(&len, &d[root.list[at].operands + 4], 2);
            if (len > 0 && len < 64)
                if (const std::string name = d.substr(root.list[at].operands + 6, len); name != "AllEvents")
                    names.push_back(name);
        }
    while (at < root.list.size() && root.list[at].op != kPop)
        at++;
    after = at + 1;
    return !names.empty() && after <= root.list.size();
}

bool Lists(std::string& d)
{
    Function root;
    if (!Find(d, "", "BeginnerHallEvents", root))
        return Fail("the halls' event lists");
    size_t after = 0;
    std::vector<std::string> disc;
    if (!DiscLists(d, root, after, disc))
        return Fail("AllEvents");
    const camp4::Resolved& c = hal::campaign::Career();
    std::vector<List> lists;
    for (const std::string& name : disc)
        lists.push_back({ name, {}, {}, true });
    const auto list = [&](const std::string& name) -> List& {
        for (List& l : lists)
            if (l.name == name)
                return l;
        lists.push_back({ name, {}, {}, false });
        return lists.back();
    };
    for (const camp4::Event& e : c.events)
    {
        const std::string name = camp4::list_name(e.hall);
        if (name.size() <= 6)
        {
            Log("campaign: %s: no hall %s, left out", e.id.c_str(), e.hall.c_str());
            continue;
        }
        list(name).codes.push_back(e.item);
    }
    std::set<std::string> mine;
    for (const List& l : lists)
        mine.insert(l.codes.begin(), l.codes.end());
    for (const hal::ModEventList& z : hal::ModEventsLists())
        for (const std::string& code : z.codes)
            if (!mine.count(code))
                list(z.list).more.push_back(code);

    // the statics GT Mode has not, defined first
    Lines statics;
    for (const List& l : lists)
        if (!l.disc)
            statics.push_back(Line(kStaticDefine, Text(l.name)));
    if (!statics.empty() && !Insert(d, root, after, [&](uint32_t, uint32_t) { return statics; }, 0, true))
        return Fail("the dealers' new lists");
    std::string text;
    for (const List& l : lists)
        text += Fill(l, false);
    text += "global AllEvents = [];\n";
    for (const List& l : lists)
        text += "AllEvents.push(" + l.name + ");\n";
    bool more = false;
    for (const List& l : lists)
        if (!l.more.empty())
            text += Fill(l, true), more = true;
    if (!InsertText(d, "", "BeginnerHallEvents", after + statics.size(), {}, text.c_str()))
        return Fail("the halls' event lists");

    // the GT World Championship opens with the Beginner and Professional events won: with Z-tune's events in those halls,
    // the campaign's own lists, AllEvents[0] and [1] (progress_play.cpp's gates come after this)
    if (more)
        for (uint32_t i = 0; i < 2; i++)
        {
            const char* hall = i ? "ProfessionalHallEvents" : "BeginnerHallEvents";
            const auto of = [](const std::string& name) { return Word(3) + Text("EventData") + Text(name) + Text("EventData::" + name); };
            const std::string was = of(hall), now = of("AllEvents");
            Function f;
            if (!Find(d, "canEntryGTWorldChamp", "pr_gtworld_1000", f))
                return Fail("the World Championship's entry");
            size_t k = 0;
            while (k < f.list.size() && !(f.list[k].op == kVariablePush && !d.compare(f.list[k].operands, was.size(), was)))
                k++;
            if (k + 1 >= f.list.size() || f.list[k + 1].op != kEval)
                return Fail("the World Championship's entry");
            const size_t name = f.list[k].operands;
            const Lines index{ Line(kIntConst, Word(i)), Line(kBinaryOperator, Text("[]")), Line(kEval) };
            if (!Insert(d, f, k + 2, [&](uint32_t, uint32_t) { return index; }))
                return Fail("the World Championship's entry");
            d.replace(name, was.size(), now);
        }
    size_t events = 0;
    for (const List& l : lists)
        events += l.codes.size();
    Log("campaign: %u events in %u lists%s", unsigned(events), unsigned(lists.size()), more ? ", Z-tune's own after them" : "");
    return true;
}

// the instruction after the one that ends the statement with the first push of `operands` (an op's)
size_t AfterStatement(const std::string& d, const Function& f, Op op, const std::string& operands)
{
    size_t at = 0;
    while (at < f.list.size() && !(f.list[at].op == op && !d.compare(f.list[at].operands, operands.size(), operands)))
        at++;
    while (at < f.list.size() && f.list[at].op != kPop)
        at++;
    return at < f.list.size() ? at + 1 : 0;
}

bool DealerButton(std::string& d)
{
    Function f;
    const char* known = "Events|EventArrow";
    if (!Find(d, "onInitialize", known, f))
        return Fail("a dealer's Event button");
    const std::string dealer = Variable(d, f, Word(1) + Text("dealer"));
    const size_t at = AfterStatement(d, f, kStringConst, Text("Events"));
    if (dealer.empty() || !at ||
        !InsertText(d, "onInitialize", known, at, { { "dealer", SlotOf(dealer) } },
            "if (Event.visible) { if (EventData[dealer + \"Events\"].size < 2) { Event.visible = 0; } }"))
        return Fail("a dealer's Event button");
    return true;
}

bool TicketArt(std::string& d)
{
    Function f;
    const char* known = "default_image_name";
    if (!Find(d, "add_event", known, f))
        return Fail("the tickets' pictures");
    std::vector<std::pair<std::string, uint32_t>> own;
    for (const char* name : { "context", "race_type", "large_image_name", "small_image_name", "default_image_name" })
    {
        const std::string v = Variable(d, f, Word(1) + Text(name));
        if (v.empty())
            return Fail("the tickets' pictures");
        own.emplace_back(name, SlotOf(v));
    }
    const size_t at = AfterStatement(d, f, kVariablePush, Word(1) + Text("default_image_name"));
    // the series the campaign's art is under; one the disc has no picture for takes one of its hall's
    const char* text = R"(
        art = main::menu::MUtility::GetFormatString("@campaign", "art:" + race_type);
        large_image_name = "image/gtmode/event/ticket/" + art + ".png";
        small_image_name = "image/gtmode/event/ticket/ts_" + art + ".png";
        if (!context.existGpbBinary(large_image_name)) {
            if (!context.existGpbBinary(small_image_name)) {
                art = main::menu::MUtility::GetFormatString("@campaign", "art2:" + race_type);
                large_image_name = "image/gtmode/event/ticket/" + art + ".png";
                small_image_name = "image/gtmode/event/ticket/ts_" + art + ".png";
            }
        }
    )";
    if (!at || !InsertText(d, "add_event", known, at, own, text))
        return Fail("the tickets' pictures");
    return true;
}

// Six places in the grid's two pages of a championship, as the campaign has them: the fades stop at the cars there are
bool Grid(std::string& d, const char* known)
{
    Function f;
    if (!Find(d, "onInitialize", known, f))
        return Fail("a championship's grid");
    const std::string work = Variable(d, f, Word(1) + Text("quick_work"));
    const auto loop = [&](const Function& in) {
        const uint32_t six = 6;
        size_t k = 2;
        const std::string upTo = Text("<="); // (the loop's own test, not the one put in before it)
        while (k + 1 < in.list.size() && !(in.list[k].op == kIntConst && !memcmp(&d[in.list[k].operands], &six, 4) && in.list[k + 1].op == kBinaryOperator &&
                   !d.compare(in.list[k + 1].operands, upTo.size(), upTo)))
            k++;
        return k + 1 < in.list.size() ? k : size_t(0);
    };
    size_t k = loop(f);
    if (work.empty() || !k)
        return Fail("a championship's grid");
    uint32_t slot; // (the first new variable of the function: the one InsertText gives the text's first new name)
    memcpy(&slot, &d[f.count - 8], 4);
    if (!InsertText(d, "onInitialize", known, k - 2, { { "quick_work", SlotOf(work) } },
            "campaign_grid = quick_work.numberOfEntries; if (campaign_grid > 6) { campaign_grid = 6; }") ||
        !Find(d, "onInitialize", known, f) || !(k = loop(f)))
        return Fail("a championship's grid");
    const Lines bound{ Line(kPop), Line(kVariablePush, Word(1) + Text("campaign_grid") + Word(slot)), Line(kEval) };
    if (!Insert(d, f, k + 1, [&](uint32_t, uint32_t) { return bound; }, 0, true))
        return Fail("a championship's grid");
    return true;
}
}

bool hal::campaign::HallScript(std::string& gtmode)
{
    std::string d = gtmode;
    if (!Lists(d))
    {
        // never the disc's career in a campaign's place
        Fatal("campaign: GT Mode's event lists could not be set (see above): this disc's menus are not the ones it is made for");
    }
    DealerButton(d);
    TicketArt(d);
    gtmode.swap(d);
    return true;
}

bool hal::campaign::ChampionshipScript(std::string& text)
{
    bool few = false;
    for (const camp4::Event& e : Career().events)
        for (const auto& r : e.def.races)
            few |= e.def.championship && r.cars >= 0 && r.cars < 5;
    if (!few)
        return false;
    std::string d = text;
    if (!Grid(d, "getGridCarName|ChampionshipRoot") || !Grid(d, "getGridCarName|AfterRoot"))
        return false;
    text.swap(d);
    return true;
}
