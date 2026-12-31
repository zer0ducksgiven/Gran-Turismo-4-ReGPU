// The progress rules of a campaign being played (runtime.h): what opens when (halls, events, licences, missions, dealers'
// pages), with the reason where it is refused; the prize cars and milestone rewards (PresentData); the completion shown;
// the ending. The goals are the campaign's own: Z-tune's events, auctions and synthesized races count for nothing here.
//
// PresentData's rows keep their places (the save marks some prizes by them): the disc's event prizes are put out of use
// where they lie and the campaign's are appended. What a campaign's row has given is in campaign.save by its own key
// (prize:<event>, reward:<id>, ending), never by the row.
#include "hal/campaign/runtime.h"

#include "hal/campaign/core/campaign.h"
#include "hal/campaign/core/progress.h"
#include "hal/campaign/records.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/mod_events.h"
#include "hal/script_patch.h"
#include "host/log.h"

#include <algorithm>
#include <cstring>
#include <random>

extern "C" unsigned gt4_campaign_unit(const char* label); // game/runtime/campaign_progress.c

namespace
{
using namespace hal::script;
namespace camp4 = camp::gt4r::campaign;
using camp4::Event;
using hal::campaign::Career;

// A row of ours in PresentData
struct Row
{
    const Event* event = nullptr;       // an event's prize: its car `car` of `cars`
    const camp4::Reward* reward = nullptr;
    int car = 0, cars = 1;
    bool ending = false;
};
std::map<int, Row> g_rows; // by the row's number
int g_shown = -1;          // the completion last logged

// ---- the results

uint32_t Read(const std::string& code)
{
    const camp4::Resolved& c = Career();
    const std::string key = c.record(code);
    return key != code ? hal::campaign::Get(key) : gt4_campaign_unit(hal::GameString(code.c_str()));
}
camp4::Progress Now() { return camp4::progress(Career(), Read); }

std::string Owner(const Event& e) { return Career().record_owner(e); }
bool Repeats(const Event& e) // said, or the disc's own prize left as it is (a championship's: every time)
{
    if (e.repeat_set)
        return e.repeat;
    const camp4::Award* source = Career().disc_prize(e);
    return e.def.championship && source && e.prize_gate.empty() && Career().rules.disc && !Career().rules.award_changes.count(source->id);
}

// A finishing place waits at bits 8-11 of its word until it is seen; bits 12-15 keep the best one seen. Seen here: true when
// it was a win
bool Take(const std::string& key)
{
    const uint32_t word = hal::campaign::Get(key);
    const uint32_t place = word >> 8 & 15;
    if (word == hal::campaign::kNoResult || place == 15)
        return false;
    hal::campaign::Set(key, (word & ~0xFF00u) | std::min(word >> 12 & 15, place) << 12 | 0xF00);
    return place == 0;
}

// The results not seen yet: what a new win gives again is given again
void TakeResults()
{
    const camp4::Resolved& c = Career();
    std::set<std::string> won, halls;
    for (const Event& e : c.events)
    {
        bool fresh = false;
        if (e.def.championship)
            fresh = Take("title:" + Owner(e));
        else
            for (const camp4::Round& r : e.rounds)
                fresh |= Take("round:" + Owner(e) + "/" + r.id);
        if (fresh)
            won.insert(e.id), halls.insert(e.hall);
    }
    if (won.empty())
        return;
    const camp4::Progress p = Now();
    for (const Event& e : c.events)
        if (won.count(e.id) && p.wins.count(e.id) && Repeats(e))
            hal::campaign::Set("prize:" + Owner(e), hal::campaign::kNoResult);
    for (const camp4::Reward& r : c.rules.rewards)
        if (r.repeat && p.allows(r.gate) && std::any_of(r.gate.conditions.begin(), r.gate.conditions.end(), [&](const camp4::Requirement& g) {
                return p.meets(g) && ((g.kind == camp4::Goal::Win && won.count(g.id)) || (g.kind == camp4::Goal::Hall && halls.count(g.id)) ||
                                         g.kind == camp4::Goal::Completion);
            }))
            hal::campaign::Set("reward:" + r.id, hal::campaign::kNoResult);
}

// Whether PresentData's row `n` is to be given now ("": not a row of ours)
std::string Due(int n)
{
    const auto at = g_rows.find(n);
    if (at == g_rows.end())
        return "";
    TakeResults();
    const Row& row = at->second;
    const camp4::Progress p = Now();
    if (row.ending)
        return !hal::campaign::Has("ending") && p.finished(Career().rules) ? "1" : "0";
    if (row.reward)
        return !hal::campaign::Has("reward:" + row.reward->id) && p.allows(row.reward->gate) ? "1" : "0";
    const std::string owner = Owner(*row.event);
    if (hal::campaign::Has("prize:" + owner) || !p.wins.count(row.event->id) || !p.allows(row.event->prize_gate))
        return "0";
    if (row.cars > 1) // several: one of them, drawn once
    {
        uint32_t drawn = hal::campaign::Get("draw:" + owner);
        if (drawn == hal::campaign::kNoResult)
        {
            drawn = std::random_device{}() % uint32_t(row.cars);
            hal::campaign::Set("draw:" + owner, drawn);
        }
        return int(drawn % uint32_t(row.cars)) == row.car ? "1" : "0";
    }
    return "1";
}

void Given(int n)
{
    const auto at = g_rows.find(n);
    if (at == g_rows.end())
        return;
    const Row& row = at->second;
    const std::string key = row.ending ? std::string("ending") : row.reward ? "reward:" + row.reward->id : "prize:" + Owner(*row.event);
    hal::campaign::Set(key, 1);
    if (row.event)
        hal::campaign::Set("draw:" + Owner(*row.event), hal::campaign::kNoResult);
    Log("campaign: %s given (row %d)", key.c_str(), n);
}

// ---- why not

// The conditions not met yet, a line each, four at most (a dialog holds no more)
std::string Why(const camp4::Progress& p, const camp4::Gate& gate)
{
    if (p.allows(gate))
        return "";
    std::vector<std::string> parts;
    for (const camp4::Requirement& g : gate.conditions)
        if (!p.meets(g))
            parts.push_back(p.explain(camp4::Gate{ false, { g } }, Career()));
    std::string text;
    for (size_t i = 0; i < parts.size() && i < 4; i++)
        text += (i ? std::string(gate.any ? "\r\nor " : "\r\nand ") : "") + parts[i];
    if (parts.size() > 4)
        text += "\r\nand " + std::to_string(parts.size() - 4) + " more";
    return text;
}

bool HallHasEvents(const std::string& hall)
{
    for (const Event& e : Career().events)
        if (e.hall == hall)
            return true;
    for (const hal::ModEventList& z : hal::ModEventsLists())
        if (z.list == camp4::list_name(hall) && !z.codes.empty())
            return true;
    return false;
}
std::string HallWhy(const camp4::Progress& p, const std::string& hall)
{
    const auto gate = Career().rules.halls.find(hall);
    return gate == Career().rules.halls.end() ? "" : Why(p, gate->second);
}

std::string EventWhy(const std::string& code)
{
    const camp4::Resolved& c = Career();
    const Event* e = c.by_code(code);
    if (!e) // Z-tune's own are open; a disc event the campaign has changed or has not is not raced from the course map
    {
        for (const Event& changed : c.events)
            if (changed.original == code)
                return "Enter this campaign's version of the event from its hall.";
        return c.catalog->event(code) ? "This event is not part of this campaign." : "";
    }
    const camp4::Progress p = Now();
    const std::string why = HallWhy(p, e->hall);
    return why.empty() ? Why(p, e->gate) : why;
}

std::string LicenceWhy(const std::string& label)
{
    const camp4::Resolved& c = Career();
    const std::string id = camp4::license_id(label.substr(0, 3));
    if (id.empty())
        return "";
    const auto at = c.rules.licenses.find(id);
    if (at == c.rules.licenses.end())
        return "This license is unavailable.";
    return Why(Now(), at->second);
}

std::string MissionWhy(int n)
{
    const camp4::Resolved& c = Career();
    const auto at = c.rules.missions.find(camp4::mission_label(n));
    if (at == c.rules.missions.end())
        return "This mission is unavailable.";
    return Why(Now(), at->second);
}

// the menus' names of a dealer's pages, in the campaign's words
std::string PageOf(const std::string& type) { return type == "legend" ? "legendary" : type == "tuner" ? "complete" : type; }

std::string DealerWhy(const std::string& type, const std::string& maker)
{
    for (const camp4::Dealer& d : Career().dealers)
        if (d.maker == maker && d.page == PageOf(type))
            return Why(Now(), d.gate);
    return "";
}
std::string OfferWhy(const std::string& type, const std::string& car)
{
    const camp4::Dealer* here = hal::campaign::dealers::Counter(); // the maker's counter the page is at: a car may be at several
    for (const camp4::Dealer& d : Career().dealers)
        if (d.page == PageOf(type) && (!here || &d == here))
            for (const camp4::Offer& o : d.cars)
                if (o.car == car)
                {
                    const camp4::Progress p = Now();
                    const std::string why = Why(p, d.gate);
                    return why.empty() ? Why(p, o.gate) : why;
                }
    return "";
}

// ---- the menus' script

bool Fail(const char* what)
{
    Log("campaign: the menus' script has not what \"%s\" is for: left as the disc's", what);
    return false;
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

// the variable slot of a function's own name; -1: it has none
int SlotOf(const std::string& d, const Function& f, const char* name)
{
    const std::string v = Word(1) + Text(name);
    for (const Instruction& i : f.list)
        if (i.op == kVariablePush && !d.compare(i.operands, v.size(), v))
        {
            uint32_t slot;
            memcpy(&slot, &d[i.operands + v.size()], 4);
            return int(slot);
        }
    return -1;
}

const std::string kAsk = "main::menu::MUtility::GetFormatString(\"@campaign\", ";

// Put before a choice: the campaign's reason in the game's own dialog, and nothing else
std::string Refusal(const std::string& command)
{
    return "why = " + kAsk + command + "); if (why != \"\") { main::sound.play(\"disable\"); openConfirmDialog(context, 2, why); return 2; }";
}

bool Refuse(std::string& d, const char* what, const char* function, const char* known, const std::string& command)
{
    return InsertText(d, function, known, 0, { { "context", 0 } }, Refusal(command).c_str()) ? true : Fail(what);
}

// getRaceEventRecordStatistics: the sums are done, the totals not yet put together: they are the campaign's goals
bool Completion(std::string& d)
{
    Function f;
    if (!Find(d, "getRaceEventRecordStatistics", "family", f))
        return Fail("the completion shown");
    const std::string total = Word(2) + Text("cached_achievement") + Text("cached_achievement"), win = Word(1) + Text("win");
    size_t at = 0; // cached_achievement = win * 1000 / total;
    for (size_t i = 0; i + 1 < f.list.size() && !at; i++)
        if (f.list[i].op == kVariablePush && !d.compare(f.list[i].operands, total.size(), total) && f.list[i + 1].op == kVariablePush &&
            !d.compare(f.list[i + 1].operands, win.size(), win))
            at = i;
    std::vector<std::pair<std::string, uint32_t>> own;
    for (const char* name : { "win", "total", "race_score", "mission_score", "family_score" })
        if (const int slot = SlotOf(d, f, name); slot >= 0)
            own.emplace_back(name, uint32_t(slot));
    const std::string text = "win = " + kAsk + "\"progress:done\").toInt(); total = " + kAsk + "\"progress:goals\").toInt(); race_score = " + kAsk +
        "\"progress:points\").toInt(); mission_score = 0; family_score = 0;";
    if (!at || own.size() != 5 || !InsertText(d, "getRaceEventRecordStatistics", "family", at, own, text.c_str()))
        return Fail("the completion shown");
    return true;
}

void Gates(std::string& d)
{
    // what the disc asks before Extreme, Endurance and the World Championship is the campaign's to say
    const std::pair<const char*, const char*> asks[] = { { "canEntryExtreme", "pr_gtworld_1000" }, { "canEntryEndurance", "getRaceEventRecordStatistics" },
        { "canEntryGTWorldChamp", "pr_gtworld_1000" } };
    for (const auto& [name, known] : asks)
    {
        const std::string text = "return " + kAsk + "\"progress:entry:" + name + "\") == \"1\";";
        // (Z-tune's canEntryExtreme asks for the IB licence only)
        if (!InsertText(d, name, known, 0, {}, text.c_str()) && !InsertText(d, name, "isLicensePassed", 0, {}, text.c_str()))
            Fail(name);
    }

    // an event's ticket: before the World Championship's own question
    Function f;
    const std::string race = Text("race_code");
    size_t at = 0;
    if (Find(d, "onActivate", "last_select_index|sureRiding", f))
        while (at < f.list.size() && !(f.list[at].op == kAttributePush && !d.compare(f.list[at].operands, race.size(), race)))
            at++;
    if (at < 2 || at >= f.list.size() ||
        !InsertText(d, "onActivate", "last_select_index|sureRiding", at - 2, { { "context", 0 }, { "event_info", 7 } },
            Refusal("\"progress:event:\" + event_info.race_code").c_str()))
        Fail("an event's entry");
    // the course map's races
    Refuse(d, "a course map race's entry", "doRaceEvent", "entrance_fee", "\"progress:event:\" + event_info.race_code");
    // the world map's halls
    const std::pair<const char*, const char*> halls[] = { { "beginner", "BeginnerHallEvents" }, { "professional", "ProfessionalHallEvents" },
        { "extreme", "ExtremeHallEvents" }, { "japanese", "JapaneseRaceEvents" }, { "american", "AmericanRaceEvents" },
        { "european", "EuropeanRaceEvents" }, { "endurance", "EnduranceEvents" }, { "rally", "RallyEvents" } };
    for (const auto& [hall, list] : halls)
        // (the map icon's own: Z-tune has another onActivate that names a hall's list)
        Refuse(d, list, "onActivate", (std::string(list) + "|sureNoTestCar").c_str(), std::string("\"progress:hall:") + hall + "\"");
    // a licence's test, after its code is read
    at = 0;
    if (Find(d, "onActivate", "canTryLastLicense", f))
        at = AfterStatement(d, f, kStringConst, Text("license"));
    if (!at || !InsertText(d, "onActivate", "canTryLastLicense", at, { { "context", 0 }, { "race_code", 4 } },
                   Refusal("\"progress:licence:\" + race_code").c_str()))
        Fail("a licence test's entry");
    // the disc asks for the licence before: not where the campaign opens them itself
    const std::string free = "if (" + kAsk + "\"progress:free:\" + category) == \"1\") { return 1; }";
    if (!InsertText(d, "checkLicense", "isLicensePassed", 0, { { "category", 2 } }, free.c_str()))
        Fail("a licence's own entry");
    // a mission
    if (!InsertText(d, "onActivate", "l0m%04d", 0, { { "context", 0 }, { "event", 1 } },
            Refusal("\"progress:mission:\" + event.widget[\"idx\"].toString()").c_str()))
        Fail("a mission's entry");
    // a dealer's pages, and a car bought there
    for (const auto& [type, data] : { std::pair{ "new", "NewCarData" }, { "legend", "LegendCarData" }, { "tuner", "CompleteCarData" } })
    {
        const std::string known = std::string("open|") + data;
        Refuse(d, data, "onActivate", known.c_str(), std::string("\"progress:dealer:") + type + ":\" + main::game.menuRef()");
    }
    Refuse(d, "buying a car", "onActivate", "garage full|current_gcar", "\"progress:offer:\" + current_type + \":\" + current_car");
}

// The world map's places with nothing in them, the licences and missions the campaign has not
void Hidden(std::string& d)
{
    const auto hide = [](const std::string& command, const std::string& widget) {
        return "if (" + kAsk + command + ") == \"0\") { " + widget + ".visible = 0; } ";
    };
    std::string text;
    for (const auto& [what, widget] : { std::pair{ "mission", "Mission" }, { "license", "License" }, { "beginner", "BeginnerHall" },
             { "professional", "ProfessionalHall" }, { "extreme", "ExtremeHall" }, { "japanese", "RaceJapanese" }, { "american", "RaceAmerican" },
             { "european", "RaceEuropean" }, { "endurance", "Endurance" }, { "rally", "Rally" } })
        text += hide(std::string("\"progress:show:") + what + "\"", std::string("ScrollWindow::clip::space::") + widget);
    if (!InsertText(d, "onInitialize", "canEntryExtreme", 0, {}, text.c_str()))
        Fail("the world map's places");

    text.clear();
    for (const char* cat : { "l0b", "l0a", "lib", "lia", "l0s" })
        text += hide(std::string("\"progress:has:") + cat + "\"", cat);
    if (!InsertText(d, "onInitialize", "LicenseTitle|focus_last", 0, {}, text.c_str()))
        Fail("the licences offered");

    // the missions' cards, as they are made
    const char* known = "need_license|get_license";
    Function f;
    size_t at = 0;
    if (Find(d, "onInitialize", known, f))
        at = AfterStatement(d, f, kStringConst, Text("idx"));
    const int item = at ? SlotOf(d, f, "item") : -1, i = at ? SlotOf(d, f, "i") : -1, licence = at ? SlotOf(d, f, "license") : -1;
    const std::string card = "if (" + kAsk + "\"progress:offered:\" + (i + 1).toString()) == \"0\") { item.visible = 0; }";
    if (item < 0 || i < 0 || licence < 0 ||
        !InsertText(d, "onInitialize", known, at, { { "item", uint32_t(item) }, { "i", uint32_t(i) } }, card.c_str()))
    {
        Fail("the missions offered");
        return;
    }
    at = 0;
    if (Find(d, "onInitialize", known, f))
        at = AfterStatement(d, f, kVariablePush, Word(2) + Text("get_license"));
    const std::string none = "if (" + kAsk + "\"progress:open\") == \"1\") { license = \"\"; }";
    if (!at || !InsertText(d, "onInitialize", known, at, { { "license", uint32_t(licence) } }, none.c_str()))
        Fail("the missions' licences");
}

void Prizes(std::string& d)
{
    const std::string text = "r = " + kAsk + "\"progress:win:\" + id.toString()); if (r != \"\") { return r == \"1\"; }";
    if (!InsertText(d, "win", "present_result|spot_result", 0, { { "id", 0 } }, text.c_str()))
        Fail("the prize cars");
    Function f;
    size_t at = 0;
    if (Find(d, "play", "setByRace|current_list", f))
        at = AfterStatement(d, f, kAttributePush, Text("setByRace"));
    const std::string given = kAsk + "\"progress:given:\" + id.toString());";
    if (!at || !InsertText(d, "play", "setByRace|current_list", at, { { "id", 5 } }, given.c_str()))
        Fail("a prize given");
}

// ---- PresentData (projects/gtmode/<zone>_carlist.adc)

const char* const kLists[] = { "condition_carlist", "detail_carlist", "type_carlist", "content_carlist", "content2_carlist" };

std::string StringAt(const std::string& d, size_t at) { return d.substr(at + 2, uint8_t(d[at]) | uint8_t(d[at + 1]) << 8); }

// where each row's five strings are; after: the instruction past the last list
bool ReadRows(const std::string& d, std::vector<size_t> (&at)[5], size_t& after)
{
    Function f;
    if (!Find(d, "", "PresentData", f))
        return false;
    int list = -1;
    bool here = false;
    after = 0;
    for (size_t k = 0; k < f.list.size(); k++)
    {
        const Instruction& i = f.list[k];
        if (i.op == kStaticDefine)
        {
            const std::string name = StringAt(d, i.operands);
            here |= name == "condition_carnum"; // the module's first
            list = -1;
            for (int n = 0; here && n < 5; n++)
                if (name == kLists[n] && at[n].empty())
                    list = n;
        }
        else if (i.op == kStringConst && list >= 0)
            at[list].push_back(i.operands);
        else if (i.op == kPop && list == 4 && !after)
            after = k + 1;
    }
    const size_t n = at[0].size();
    if (!n || !after || at[1].size() != n || at[2].size() != n || at[3].size() != n || at[4].size() != n)
        Log("campaign: PresentData: %zu %zu %zu %zu %zu strings, end %zu", n, at[1].size(), at[2].size(), at[3].size(), at[4].size(), after);
    return n && after && at[1].size() == n && at[2].size() == n && at[3].size() == n && at[4].size() == n;
}

bool PresentData(std::string& d)
{
    // dealers.cpp takes PresentData's "condition_carlist" for a maker's counter and renames its count away: put it back
    for (const char* lost = "\x10\0condition_carnu_";;)
    {
        const size_t p = d.find(std::string_view(lost, 18));
        if (p == std::string::npos)
            break;
        d.replace(p, 18, std::string_view("\x10\0condition_carnum", 18));
    }
    std::vector<size_t> at[5];
    size_t after = 0;
    if (!ReadRows(d, at, after))
        return Fail("the prize list");
    const camp4::Resolved& c = Career();
    const camp4::Rules& rules = c.rules;
    const int rows = int(at[0].size());
    const auto row = [&](int i, int column) { return StringAt(d, at[column][size_t(i)]); };
    std::map<std::string, int> disc; // a disc prize's row (as the script has it now, Z-tune's random car in it)
    for (int i = 0; i < rows; i++)
    {
        std::string id = row(i, 0) + "." + row(i, 1) + "." + row(i, 2);
        std::replace(id.begin(), id.end(), ',', '-');
        disc.emplace(id, i);
    }

    std::vector<std::pair<size_t, std::string>> now; // where, and the new string
    const auto set = [&](int i, int column, const std::string& s) {
        if (row(i, column) != s)
            now.emplace_back(at[column][size_t(i)], s);
    };
    for (const camp4::Award& a : c.catalog->awards)
    {
        const auto found = disc.find(a.id);
        if (found == disc.end())
        {
            Log("campaign: the disc's prize %s is not in the list", a.id.c_str());
            continue;
        }
        const int i = found->second;
        const camp4::Award changed = rules.apply_changes(a);
        if (a.kind == "win" || !rules.includes(a) || changed.removed())
            for (int column = 0; column < 5; column++)
                set(i, column, "-");
        else if (rules.award_changes.count(a.id))
            set(i, 3, changed.content), set(i, 4, "-");
    }

    struct New
    {
        Row row;
        std::string detail, type, content, extra;
    };
    std::vector<New> added;
    const auto paint = [](int n) { return n < 0 ? std::string("-") : std::to_string(n + 1); };
    std::set<std::string> placed; // by record: a disc event placed twice gives its prize once
    for (const Event& e : c.events)
    {
        if (!placed.insert(Owner(e)).second)
            continue;
        const camp4::Award* source = c.disc_prize(e);
        const std::string detail = source && e.uses_original_codes() ? source->detail : e.item;
        if (source && !rules.award_changes.count(source->id) && disc.count(source->id))
        { // left as the disc has it: the row's own content (Z-tune's random prizes are in it)
            const int i = disc.at(source->id);
            std::string extra = row(i, 4);
            if (extra == "ending") // the ending is the campaign's own, below
                extra = "-";
            added.push_back({ { &e }, detail, row(i, 2), row(i, 3), extra });
            continue;
        }
        const auto cars = c.prize_cars(e);
        for (size_t k = 0; k < cars.size(); k++)
            added.push_back({ { &e, nullptr, int(k), int(cars.size()) }, detail, "car", cars[k].car, paint(cars[k].paint) });
    }
    for (const camp4::Reward& r : rules.rewards)
    {
        // (its screen says "You have won <the detail's event>": the first event it asks for, else its own name)
        std::string detail = "reward_" + r.id;
        for (const camp4::Requirement& need : r.gate.conditions)
        {
            const auto won = std::find_if(c.events.begin(), c.events.end(),
                [&](const Event& e) { return need.kind == camp4::Goal::Win && e.id == need.id; });
            if (won == c.events.end())
                continue;
            const camp4::Award* source = c.disc_prize(*won);
            detail = source && won->uses_original_codes() ? source->detail : won->item;
            break;
        }
        added.push_back({ { nullptr, &r }, detail, "car", r.car, paint(r.paint) });
    }
    if (rules.ending) // the disc's ending movie, last of all
        added.push_back({ { nullptr, nullptr, 0, 1, true }, "campaign_ending", "movie", "ending", "-" });

    // the rows of ours go after the lists, then the disc's are changed in place from the end, so the places before stay
    std::string text;
    g_rows.clear();
    for (size_t k = 0; k < added.size(); k++)
    {
        const New& n = added[k];
        const std::string strings[5] = { "win", n.detail, n.type, n.content, n.extra };
        for (int column = 0; column < 5; column++)
            text += std::string(kLists[column]) + ".push(\"" + strings[column] + "\"); ";
        g_rows[rows + int(k)] = n.row;
        Log("campaign: prize row %d: %s %s %s", rows + int(k), n.detail.c_str(), n.type.c_str(), n.content.c_str());
    }
    text += "global condition_carnum = " + std::to_string(rows + int(added.size())) + ";";
    if (!InsertText(d, "", "PresentData", after, {}, text.c_str()))
        return Fail("the campaign's prizes");
    std::sort(now.begin(), now.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [where, s] : now)
        d.replace(where, 2 + StringAt(d, where).size(), Text(s));
    Log("campaign: %d prize rows of its own after the disc's %d", int(added.size()), rows);
    return true;
}
}

void hal::campaign::progress_play::Init()
{
    const camp4::Resolved& c = Career();
    // a single race's place is left where it waits for the events whose prizes are given here
    const bool again = std::any_of(c.rules.rewards.begin(), c.rules.rewards.end(), [](const camp4::Reward& r) { return r.repeat; });
    for (const Event& e : c.events)
        if (!e.uses_original_codes() && (again || !c.prize_cars(e).empty() || c.disc_prize(e)))
            ScriptCarries(e.series);
}

std::vector<std::string> hal::campaign::progress_play::Files()
{
    std::vector<std::string> files{ "projects/gtmode/gtmode.adc" };
    for (const char* zone : { "US", "EU", "JP", "KR", "AS" })
        files.push_back(std::string("projects/gtmode/") + zone + "_carlist.adc");
    return files;
}

bool hal::campaign::progress_play::Script(const char* path, std::string& text)
{
    const std::string p = path;
    const bool carlist = p.starts_with("projects/gtmode/") && p.ends_with("_carlist.adc");
    if (p != "projects/gtmode/gtmode.adc" && !carlist)
        return false;
    std::string d = text;
    if (carlist)
    {
        if (!PresentData(d))
            return false;
    }
    else
    {
        Completion(d);
        Gates(d);
        Hidden(d);
        Prizes(d);
    }
    text.swap(d);
    return true;
}

std::string hal::campaign::progress_play::Ask(const std::string& command)
{
    const size_t colon = command.find(':');
    const std::string what = command.substr(0, colon), rest = colon == std::string::npos ? "" : command.substr(colon + 1);
    const camp4::Resolved& c = Career();
    const auto refused = [&](const std::string& why) {
        if (!why.empty())
            Log("campaign: refused %s: %s", command.c_str(), why.c_str());
        return why;
    };
    if (what == "done" || what == "goals" || what == "points")
    {
        TakeResults(); // (also where no prize list is read)
        const camp4::Progress p = Now();
        if (what == "done" && p.permille() != g_shown)
            Log("campaign: completion %d/%d (%d.%d%%)", p.achieved, p.goals, p.permille() / 10, p.permille() % 10), g_shown = p.permille();
        return std::to_string(what == "done" ? p.achieved : what == "points" ? p.points : std::max(p.goals, 1));
    }
    if (what == "win")
        return Due(atoi(rest.c_str()));
    if (what == "given")
        return Given(atoi(rest.c_str())), "";
    if (what == "event")
        return refused(EventWhy(rest));
    if (what == "hall")
        return refused(HallHasEvents(rest) ? HallWhy(Now(), rest) : "This campaign has no events here.");
    if (what == "licence")
        return refused(LicenceWhy(rest));
    if (what == "mission")
        return refused(MissionWhy(atoi(rest.c_str())));
    if (what == "offered")
        return c.rules.missions.count(camp4::mission_label(atoi(rest.c_str()))) ? "1" : "0";
    if (what == "has")
        return c.rules.licenses.count(camp4::license_id(rest)) ? "1" : "0";
    if (what == "open")
        return c.rules.disc ? "0" : "1";
    if (what == "free")
    {
        const auto at = c.rules.licenses.find(camp4::license_id(rest));
        return !c.rules.disc || (at != c.rules.licenses.end() && !at->second.empty()) ? "1" : "0";
    }
    if (what == "show")
    {
        if (rest == "mission")
            return c.rules.missions.empty() ? "0" : "1";
        if (rest == "license")
            return c.rules.licenses.empty() ? "0" : "1";
        return HallHasEvents(rest) ? "1" : "0";
    }
    if (what == "entry")
    {
        if (rest == "canEntryGTWorldChamp") // the ticket's own requirement says it
            return "1";
        const std::string hall = rest == "canEntryExtreme" ? "extreme" : "endurance";
        return HallHasEvents(hall) && HallWhy(Now(), hall).empty() ? "1" : "0";
    }
    const size_t second = rest.find(':');
    if (second != std::string::npos)
    {
        const std::string type = rest.substr(0, second), name = rest.substr(second + 1);
        if (what == "dealer")
            return refused(DealerWhy(type, name));
        if (what == "offer")
            return type == "used" ? "" : refused(OfferWhy(type, name));
    }
    return "";
}
