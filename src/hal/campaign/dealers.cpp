// The dealers of a campaign being played (runtime.h): the new, legendary and complete stock of each maker (the campaign's
// lists in the disc's place; cars the player's options add to a disc counter go in too), the makers it leaves off the nation
// map, offers' own prices and entry conditions, its weeks of used cars, starting credits and the transfer from earlier saves.
// Z-tune's sales and trade-in work on the campaign's prices; its random used lots stay with the weeks the disc still has.
// The behaviour is GT4 Revisited's (src/gt4r/menu/campaign_dealers.cpp, MIT, see LICENSE), done on the retail scripts.
#include "hal/campaign/runtime.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>

#include "hal/campaign/core/campaign.h"
#include "hal/campaign/core/progress.h"
#include "hal/campaign/records.h"
#include "hal/disc_volume.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/mod_script.h"
#include "hal/script_patch.h"
#include "host/log.h"

extern "C" unsigned gt4_campaign_unit(const char* label); // src/game/runtime/campaign_progress.c

namespace
{
using namespace hal::script;
namespace camp4 = camp::gt4r::campaign;

constexpr const char* kGtmode = "projects/gtmode/gtmode.adc";
constexpr const char* kStock = "projects/gtmode/US_carlist.adc";
constexpr const char* kConfig = "config/config-main.adc";
constexpr const char* kWeek = "usedcar/US_used";

struct Row // a used car of the week's lots, by its place (lot * 80 + position: the game's own sold mark)
{
    int row;
    const camp4::UsedOffer* offer;
};
std::vector<Row> g_rows; // the week the lots last read, when it is the campaign's own

// the counter the purchase pages are at
const camp4::Dealer* g_counter = nullptr;
int g_usedRow = -1; // a used car's page
bool g_live = false; // a purchase page is up: elsewhere a car is worth what it always was

const camp4::Dealer* Counter(const std::string& maker, std::string page)
{
    if (page == "legend")
        page = "legendary";
    if (page == "tuner")
        page = "complete";
    for (const camp4::Dealer& d : hal::campaign::Career().dealers)
        if (d.maker == maker && d.page == page)
            return &d;
    return nullptr;
}
const camp4::Offer* Offered(const char* label)
{
    if (!g_live || !g_counter || !label)
        return nullptr;
    for (const camp4::Offer& o : g_counter->cars)
        if (o.car == label)
            return &o;
    return nullptr;
}
const camp4::UsedOffer* UsedAt(int row)
{
    for (const Row& r : g_rows)
        if (r.row == row)
            return r.offer;
    return nullptr;
}

// (the pages' and the new cars' conditions are progress_play.cpp's; a week's offers are only known here)
std::string Why(const camp4::Gate& gate) // "" when it is open
{
    if (gate.empty())
        return {};
    const camp4::Resolved& c = hal::campaign::Career();
    const camp4::Progress p = camp4::progress(c, [&c](const std::string& code) {
        const std::string key = c.record(code);
        return uint32_t(key != code ? hal::campaign::Get(key) : gt4_campaign_unit(hal::GameString(code.c_str())));
    });
    return p.explain(gate, c);
}

// ---- the lists of a data script: <name> = ['a', 'b'] in a module's outermost code
struct List
{
    size_t from = 0, to = 0; // its strings' instructions
    size_t push = 0;         // the ArrayPush
    Function root;
};
std::string Str(const std::string& d, size_t at) { return d.substr(at + 2, uint8_t(d[at]) | uint8_t(d[at + 1]) << 8); }

// The instruction that defines a static of a module ("": any module); f.list.size(): none
size_t Static(const std::string& d, const Function& f, const std::string& module, const std::string& name)
{
    const std::string is = Text(name), in = Text(module);
    bool here = module.empty();
    for (size_t i = 0; i < f.list.size(); i++)
    {
        if (f.list[i].op == kModuleDefine && !module.empty())
        {
            const size_t end = i + 1 < f.list.size() ? f.list[i + 1].operands - 5 : f.end;
            here = std::string_view(d).substr(f.list[i].operands, end - f.list[i].operands).find(in) != std::string_view::npos;
        }
        else if (here && f.list[i].op == kStaticDefine && !d.compare(f.list[i].operands, is.size(), is))
            return i;
    }
    return f.list.size();
}

bool FindList(const std::string& d, const char* known, const std::string& module, const std::string& name, List& l)
{
    if (!Find(d, "", known, l.root))
        return false;
    const Function& f = l.root;
    size_t i = Static(d, f, module, name) + 2; // past its definition and the variable
    if (i >= f.list.size())
        return false;
    l.from = i;
    while (i < f.list.size() && f.list[i].op == kStringConst)
        i++;
    l.to = l.push = i;
    return i < f.list.size() && f.list[i].op == kArrayPush;
}

std::vector<std::string> Strings(const std::string& d, const List& l)
{
    std::vector<std::string> out;
    for (size_t i = l.from; i < l.to; i++)
        out.push_back(Str(d, l.root.list[i].operands));
    return out;
}

void SetStrings(std::string& d, const List& l, const std::vector<std::string>& now)
{
    const Function& f = l.root;
    const size_t start = f.list[l.from].operands - 5, stop = f.list[l.push].operands - 5;
    const std::string line = d.substr(f.list[l.push].operands - 5, 4);
    std::string code;
    for (const std::string& s : now)
        code += line + char(kStringConst) + Text(s);
    uint32_t count, depth, n = uint32_t(now.size());
    memcpy(&count, &d[f.count], 4);
    memcpy(&depth, &d[f.count - 4], 4);
    count += n - uint32_t(l.to - l.from);
    depth = std::max(depth, n + 8);
    memcpy(&d[f.count], &count, 4);
    memcpy(&d[f.count - 4], &depth, 4);
    memcpy(&d[f.list[l.push].operands], &n, 4);
    d.replace(start, stop - start, code);
}

// <maker>_carnum = n
bool SetNumber(std::string& d, const std::string& module, const std::string& name, uint32_t n)
{
    Function f;
    if (!Find(d, "", name.c_str(), f))
        return false;
    const size_t i = Static(d, f, module, name) + 2;
    if (i >= f.list.size() || f.list[i].op != kIntConst)
        return false;
    memcpy(&d[f.list[i].operands], &n, 4);
    return true;
}

// ---- the dealers' stock
bool Stock(std::string& d)
{
    const camp4::Resolved& c = hal::campaign::Career();
    Function f;
    if (!Find(d, "", "NewCarData", f))
        return false;
    // the makers the file has counters for
    std::set<std::string> makers;
    for (const Instruction& i : f.list)
        if (i.op == kStaticDefine)
        {
            const std::string name = Str(d, i.operands);
            if (name.size() > 8 && name.ends_with("_carlist"))
                makers.insert(name.substr(0, name.size() - 8));
        }
    bool linked = false; // the campaign keeps counters of the disc's (or of a campaign it continues)
    for (const camp4::Dealer& dealer : c.dealers)
        linked |= !dealer.source.empty() && dealer.source != "none";
    const auto discMaker = [&](const std::string& maker) {
        return std::any_of(c.catalog->stock.begin(), c.catalog->stock.end(), [&](const camp4::Stock& s) { return s.maker == maker; });
    };
    std::set<std::string> events; // makers with one-make events
    for (const camp4::Event& e : c.events)
        if (e.hall.starts_with("dealer:"))
            events.insert(e.hall.substr(7));

    std::vector<std::pair<std::string, std::vector<std::string>>> missing[3]; // a page without the maker's list yet
    static const char* const kPages[3][2] = { { "new", "NewCarData" }, { "legendary", "LegendCarData" }, { "complete", "CompleteCarData" } };
    size_t counters = 0, cars = 0, added = 0;
    std::set<std::string> gone;
    for (int p = 0; p < 3; p++)
    {
        const std::string page = kPages[p][0], module = kPages[p][1];
        std::set<std::string> here = makers;
        for (const camp4::Dealer& dealer : c.dealers)
            if (dealer.page == page)
                here.insert(dealer.maker);
        for (const std::string& maker : here)
        {
            const camp4::Dealer* dealer = Counter(maker, page);
            List l;
            const bool has = FindList(d, "acura_carlist", module, maker + "_carlist", l);
            const std::vector<std::string> was = has ? Strings(d, l) : std::vector<std::string>();
            std::vector<std::string> now;
            if (dealer)
            {
                for (const camp4::Offer& o : dealer->cars)
                    now.push_back(o.car);
                // what the player's options and mod cars add to the disc's counter is added to the campaign's
                if (!dealer->source.empty() && dealer->source != "none")
                {
                    const camp4::Stock* disc = c.catalog->dealer(maker + "." + page);
                    for (const std::string& car : was)
                        if ((!disc || std::find(disc->cars.begin(), disc->cars.end(), car) == disc->cars.end()) &&
                            std::find(now.begin(), now.end(), car) == now.end())
                            now.push_back(car), added++;
                }
                counters++, cars += now.size();
            }
            else if (linked && !discMaker(maker) && !events.count(maker))
                now = was; // a maker only the player's options or mods have (Vauxhall's dealership, a mod maker)
            if (has)
            {
                SetStrings(d, l, now);
                if (!SetNumber(d, module, maker + "_carnum", uint32_t(now.size())))
                    return false;
            }
            else if (!now.empty())
                missing[p].emplace_back(maker, now);
        }
    }
    if (std::any_of(std::begin(missing), std::end(missing), [](const auto& m) { return !m.empty(); }))
    {
        const mods::Bytes file(d.begin(), d.end());
        mods::Script script(file);
        for (int p = 0; p < 3; p++)
            for (const auto& [maker, list] : missing[p])
                for (const std::string& car : list)
                    script.Put(kPages[p][1], maker + "_carlist", car), script.Count(kPages[p][1], maker + "_carnum");
        if (!script.good || !script.changed)
            return false;
        const mods::Bytes out = script.Write();
        d.assign(out.begin(), out.end());
    }
    // a maker with no counter and no one-make events leaves the nation map: the game asks whether <maker>_carnum is there
    for (const std::string& maker : makers)
    {
        const bool used = events.count(maker) || (linked && !discMaker(maker)) ||
            std::any_of(c.dealers.begin(), c.dealers.end(), [&](const camp4::Dealer& x) { return x.maker == maker; });
        if (used)
            continue;
        const std::string was = Text(maker + "_carnum"), now = Text(maker + "_carnu_");
        for (size_t at = d.find(was); at != std::string::npos; at = d.find(was, at + now.size()))
            d.replace(at, was.size(), now);
        gone.insert(maker);
    }
    std::string left;
    for (const std::string& m : gone)
        left += " " + m;
    Log("campaign: dealers: %zu counters, %zu cars (%zu added by the player's options or mods); off the map:%s", counters, cars, added,
        gone.empty() ? " none" : left.c_str());
    return true;
}

// ---- a week's used cars
bool Week(std::string& d, int week)
{
    const camp4::Rules& rules = hal::campaign::Career().rules;
    g_rows.clear();
    const auto at = rules.weeks.find(week);
    if (at == rules.weeks.end() && rules.used)
        return false; // the disc's week, with what the player's options make of it
    size_t cars = 0;
    for (int lot = 0; lot < 3; lot++)
    {
        std::vector<std::string> labels, colours;
        if (at != rules.weeks.end())
            for (const camp4::UsedOffer& o : at->second.offers)
                if (o.lot == lot)
                {
                    const int row = lot * 80 + int(labels.size());
                    g_rows.push_back({ row, &o });
                    labels.push_back(o.car);
                    // (the script hands makeUsed the car's "colour": below -1, random, it says which offer this is)
                    colours.push_back(std::to_string(-2 - row));
                }
        cars += labels.size();
        const std::string n = "0" + std::to_string(lot) + "_carlist";
        for (const auto& [name, values] : { std::pair{ "usedcar_" + n, &labels }, std::pair{ "color_" + n, &colours } })
        {
            List l;
            if (!FindList(d, "UsedCarData", "", name, l))
                return false;
            SetStrings(d, l, *values);
        }
    }
    Log("campaign: used cars of week %d: %zu of the campaign's", week, cars);
    return true;
}

// ---- the menus
std::pair<std::string, uint32_t> Own(const std::string& d, const Function& f, const char* name)
{
    for (const Instruction& i : f.list)
    {
        const std::string is = Word(1) + Text(name);
        if (i.op == kVariablePush && !d.compare(i.operands, is.size(), is))
        {
            uint32_t slot;
            memcpy(&slot, &d[i.operands + is.size()], 4);
            return { name, slot };
        }
    }
    return { "", 0 };
}

// text put at the start of a function; false: the script has no such function
bool First(std::string& d, const char* function, const char* known, std::initializer_list<const char*> locals, const std::string& text)
{
    Function f;
    if (!Find(d, function, known, f))
        return false;
    std::vector<std::pair<std::string, uint32_t>> own;
    for (const char* name : locals)
    {
        own.push_back(Own(d, f, name));
        if (own.back().first.empty())
            return false;
    }
    return InsertText(d, function, known, 0, own, text.c_str());
}

bool Fail(const char* what)
{
    Log("campaign: dealers: the menus' script has not what \"%s\" is for", what);
    return false;
}

bool Menus(std::string& d)
{
    const camp4::Resolved& c = hal::campaign::Career();
    bool changed = false;
    const auto done = [&](bool ok, const char* what) { ok ? changed = true : Fail(what); };
    // which counter the purchase pages are at, for the price and the conditions
    done(First(d, "open", "current_gpb|current_car_list", { "gpb", "type" },
             R"(main::menu::MUtility::GetFormatString("@campaign", "dealers:at:" + gpb + ":" + type);)"),
        "the showroom's prices");
    done(First(d, "openUsedCar", "current_week", { "idx" }, R"(main::menu::MUtility::GetFormatString("@campaign", "dealers:used:" + idx.toString());)"),
        "a used car's price");

    bool gated = false; // a used offer with a condition
    for (const auto& [week, w] : c.rules.weeks)
        for (const camp4::UsedOffer& o : w.offers)
            gated |= !o.gate.empty();
    if (gated)
        done(First(d, "onActivate", "garage full|putBuyNewCarEvent", { "context" },
                 R"(lock = main::menu::MUtility::GetFormatString("@campaign", "dealers:lock");
                    if (lock != "") { main::sound.play("disable"); openConfirmDialog(context, 2, lock); return; })"),
            "a used car's entry condition");
    // (the page shown again without "open", and left)
    done(First(d, "onInitialize", "image/gtmode/car/used_bg.png", {}, R"(main::menu::MUtility::GetFormatString("@campaign", "dealers:resume");)"),
        "the showroom shown again");
    done(First(d, "onFinalize", "unset_col_select|current_gpb", {}, R"(main::menu::MUtility::GetFormatString("@campaign", "dealers:left");)"),
        "the showroom left");
    if (!c.rules.transfer)
        done(First(d, "inheritDataCheck", "already withdrawn gt4p", {}, "return;"), "the transfer from earlier saves");
    else // licenses from an earlier save pass B and A at once: not where the campaign has not opened both
        done(First(d, "inheritDataCheckGT4p", "inheritGT4pData", {},
                 R"(if (main::menu::MUtility::GetFormatString("@campaign", "dealers:transfer") != "1") { return; })"),
            "the licenses from an earlier save");
    return changed;
}

bool Config(std::string& d)
{
    const auto& credits = hal::campaign::Career().rules.credits;
    if (!credits)
        return false;
    if (!SetConstant(d, "last_strap", "money", kIntConst, 10000, uint32_t(std::min<long long>(*credits, 999999999)), 1))
        return Fail("the starting credits");
    Log("campaign: a new career starts with %lld credits", static_cast<long long>(*credits));
    return true;
}
}

void hal::campaign::dealers::Init()
{
    g_rows.clear();
    g_counter = nullptr;
    g_usedRow = -1;
    g_live = false;
}

const camp4::Dealer* hal::campaign::dealers::Counter() { return g_live ? g_counter : nullptr; }

std::vector<std::string> hal::campaign::dealers::Files()
{
    const camp4::Rules& rules = Career().rules;
    std::vector<std::string> files{ kStock };
    if (rules.credits)
        files.push_back(kConfig);
    for (int week = 0; week < 100; week++)
        if (!rules.used || rules.weeks.count(week))
        {
            char path[40];
            snprintf(path, sizeof path, "%s%04d.adc", kWeek, week);
            files.push_back(path);
        }
    return files;
}

bool hal::campaign::dealers::Script(const char* path, std::string& text)
{
    std::string d = text;
    bool changed = false;
    if (!strcmp(path, kStock))
    {
        if (!Stock(d))
            Fatal("campaign: the dealers' lists could not be set: this disc's menus are not the ones it is made for");
        changed = true;
    }
    else if (!strcmp(path, kGtmode))
        changed = Menus(d);
    else if (!strcmp(path, kConfig))
        changed = Config(d);
    else if (!strncmp(path, kWeek, strlen(kWeek)))
    {
        changed = Week(d, atoi(path + strlen(kWeek)));
        if (!changed && !g_rows.empty())
            g_rows.clear(), Fail("the used car lots");
    }
    if (changed)
        text.swap(d);
    return changed;
}

std::string hal::campaign::dealers::Ask(const std::string& command)
{
    std::vector<std::string> a(1);
    for (const char ch : command)
        if (ch == ':')
            a.emplace_back();
        else
            a.back() += ch;
    if (a[0] == "at" && a.size() == 3)
        g_counter = ::Counter(a[1], a[2]), g_usedRow = -1, g_live = true;
    else if (a[0] == "used" && a.size() == 2)
        g_counter = nullptr, g_usedRow = atoi(a[1].c_str()), g_live = true;
    else if (a[0] == "resume")
        g_live = true;
    else if (a[0] == "left")
        g_live = false, Log("campaign: showroom left: the disc's prices again");
    else if (a[0] == "transfer")
    {
        const camp4::Rules& rules = hal::campaign::Career().rules;
        for (const char* id : { "b", "a" })
            if (const auto at = rules.licenses.find(id); at == rules.licenses.end() || !Why(at->second).empty())
                return "0";
        return "1";
    }
    else if (a[0] == "lock")
    {
        const camp4::UsedOffer* o = g_usedRow >= 0 ? UsedAt(g_usedRow) : nullptr;
        const std::string why = o ? Why(o->gate) : std::string();
        if (!why.empty())
            Log("campaign: refused used car %s: %s", o->car.c_str(), why.c_str());
        return why;
    }
    return {};
}

// ---- the game's side (src/game/include/campaign.h)

// A car's price at the counter the player is at: the campaign's own, else the disc's (sales and discounts come after)
extern "C" int GT4_GAME_ABI gt4_campaign_price(const char* label, int price)
{
    if (!hal::campaign::g_active)
        return price;
    const camp4::Offer* o = Offered(label);
    return o && o->price ? int(*o->price) : price;
}
// A car the campaign gives a price to is for sale there, whatever the disc says
extern "C" int GT4_GAME_ABI gt4_campaign_not_for_sale(const char* label, int notForSale)
{
    if (!hal::campaign::g_active || !notForSale)
        return notForSale;
    if (const camp4::Offer* o = Offered(label); o && o->price)
        return 0;
    if (const camp4::UsedOffer* u = g_live && g_usedRow >= 0 ? UsedAt(g_usedRow) : nullptr; u && u->price)
        return 0;
    return notForSale;
}
// The sold mark of a row: the campaign's offer keeps its own (its slot) when an update moves it in the lot
extern "C" int GT4_GAME_ABI gt4_campaign_used_slot(int row)
{
    const camp4::UsedOffer* o = hal::campaign::g_active ? UsedAt(row) : nullptr;
    return o ? o->slot : row;
}
// The campaign's used car of a row: out = { added to the lot's seed, paint (-1 random), metres (-1 the lot's own), price (-1
// the game's) }. 0: none
extern "C" int GT4_GAME_ABI gt4_campaign_used_offer(int row, int* out)
{
    const camp4::UsedOffer* o = hal::campaign::g_active ? UsedAt(row) : nullptr;
    if (!o)
        return 0;
    out[0] = 111 * (o->slot - row); // (the script's seed goes up by the row: an offer keeps its mileage when others go)
    out[1] = o->paint;
    out[2] = o->km ? *o->km * 1000 : -1;
    out[3] = o->price ? int(*o->price) : -1;
    return 1;
}
