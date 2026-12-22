// Z-tune's Auction (docs/AUCTION.md): an offline used car auction on the World Map. Each in-game week it has six cars, three
// race cars GT4 sells that no event gives as a prize and three dearer road cars from 2000 on, made as the used car lots make
// theirs (MCarGarage.makeUsed: mileage, paint, and parts one time in eight). Each starts at 30-50 % of its value; the
// player bids, and computer rivals may answer while the closing bar runs. No rival goes past 90 % of the value, and they
// give up sooner the nearer the price is to that, and at higher driver levels. Walk away after bidding and a rival has the
// car for the week. The pages are in vspec_script.cpp (AuctionLayout, Auction); they ask here through "@synth" "au:...".
//
// What the week's cars are, and which are sold or won, is kept in auction.ini beside the memory card's saves.
#include "hal/auction.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "hal/cheats.h"
#include "hal/game_abi.h"
#include "hal/ini_text.h"
#include "hal/low_memory.h"
#include "hal/used_lots.h"
#include "hal/vspec.h"
#include "host/log.h"

extern "C" {
int GT4_GAME_ABI gt4_vspec_car_price(const char* label);          // src/game/runtime/vspec_car.c
int GT4_GAME_ABI gt4_vspec_car_for_sale(const char* label);       // a showroom sells it
const char* GT4_GAME_ABI gt4_vspec_label_name(const char* label); // its name as the game prints it
int GT4_GAME_ABI gt4_auction_premium(const char* label, int retail); // src/game/runtime/used_lots.c: the newest made car's parts
int GT4_GAME_ABI gt4_credits_now(void);
}

namespace
{
constexpr int kCars = 6, kRace = 3;
constexpr const char* kFile = "auction.ini";
constexpr int kTicks = 50; // the closing bar: the page asks once a tenth of a second

constexpr int kOthers = 5; // the other bidders on the sheet, under you
// (made up)
const char* const kNames[] = { "M. Okada", "R. Falk", "J. Carver", "L. Moretti", "S. Whitlock", "K. Brandt", "T. Hayashi", "P. Laurent", "D. Kessler", "N. Ferrante",
    "H. Lindqvist", "C. Marsh", "A. Duval", "Y. Shimura", "B. Holloway", "E. Rossetti", "G. Thorne", "V. Novak", "F. Castell", "O. Sandoval" };

enum State { kOpen, kBidding, kSold, kWon };
struct Lot
{
    std::string label;
    int seed = 0;
    bool race = false;
    int value = 0, start = 0, ceiling = 0, price = 0; // value: the car new, with what its parts add (0 until made)
    int state = kOpen, bids = 0;
    bool youLead = false;
    struct Bidder { std::string name; int limit = 0, bid = 0; }; // the most they pay, their last bid
    std::vector<Bidder> bidders; // the sheet's rows, you first
    int leader = -1, before = 0; // whose bid it is; the price before the bid now running
};

std::mutex g_lock;
std::filesystem::path g_path;
uint32_t g_salt = 0;
int g_week = -1;
Lot g_lots[kCars];
int g_current = -1;
int g_rivals = 1;
int g_focus = 0;     // the list's row to come back to
bool g_busy = false; // the closing bar is running
// the rival's answer to the bid now running: at which tick, how much (0: none)
int g_rivalTick = -1, g_rivalBid = 0, g_rivalWho = 0;
int g_tick = 0; // the closing bar's last tick
std::mt19937 g_rng{ std::random_device{}() };

std::vector<std::string> g_racePool, g_newPool;
bool g_pools = false;

uint32_t Fresh()
{
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    const uint32_t s = hal::UsedLotsHash(uint32_t(t.QuadPart), uint32_t(t.QuadPart >> 32) ^ GetCurrentProcessId(), uint32_t(GetTickCount64()));
    return s ? s : 1;
}

std::string Money(long long v)
{
    std::string s = std::to_string(v < 0 ? -v : v);
    for (int i = int(s.size()) - 3; i > 0; i -= 3)
        s.insert(size_t(i), ",");
    return (v < 0 ? "-Cr. " : "Cr. ") + s;
}
int Round100(double v) { return std::max(100, int(v / 100.0 + 0.5) * 100); }

void Save()
{
    if (g_path.empty())
        return;
    std::string t = "; This card's Auction (Z-tune): its own mix of cars, and what was sold or won this week. Delete it for another.\r\n[auction]\r\n";
    char b[64];
    snprintf(b, sizeof b, "seed=%08X\r\nweek=%d\r\n", g_salt, g_week);
    t += b;
    for (int i = 0; i < kCars; i++)
        if (g_lots[i].state != kOpen)
        {
            // a bid still running when the game stops counts as walked away
            snprintf(b, sizeof b, "lot%d=%d %d\r\n", i, g_lots[i].state == kWon ? int(kWon) : int(kSold), g_lots[i].price);
            t += b;
        }
    if (!hal::IniWrite(g_path, t.c_str(), CREATE_ALWAYS))
        Log("auction: %s not written (error %lu)", g_path.string().c_str(), GetLastError());
}

// game code takes 4-byte pointers: texts for it go below 2 GB, once each (hal::GameString)
const char* G(const std::string& s) { return hal::GameString(s.c_str()); }

// The cars it may have: from GENERIC_CAR, race cars a showroom sells that are no prize anywhere (hal::VspecPrizeCars),
// and road cars from 2000 on that a showroom sells for 60,000 Cr. or more
void Pools()
{
    if (g_pools)
        return;
    std::map<std::string, uint32_t> names;
    std::map<uint32_t, std::vector<uint8_t>> rows;
    if (!hal::VspecNames("GENERIC_CAR", names) || !hal::VspecRows("GENERIC_CAR", rows))
    {
        Log("auction: the car table did not read");
        return;
    }
    g_pools = true;
    const std::set<std::string> prizes = hal::VspecPrizeCars();
    for (const auto& [label, key] : names)
    {
        const auto r = rows.find(key);
        if (r == rows.end() || r->second.size() < 0x12 || !gt4_vspec_car_for_sale(G(label)))
            continue;
        const int price = gt4_vspec_car_price(G(label)), year = r->second[0xC] | r->second[0xD] << 8;
        if (price <= 0)
            continue;
        if (r->second[0x11] == 1)
        {
            if (!prizes.count(label))
                g_racePool.push_back(label);
        }
        else if (year >= 2000 && price >= 60000)
            g_newPool.push_back(label);
    }
    Log("auction: %zu race cars and %zu newer road cars may come up (%zu prize cars left out)", g_racePool.size(), g_newPool.size(), prizes.size());
}

// the week's cars, the same for this card and week each time
void Stock()
{
    Pools();
    std::set<std::string> taken;
    for (int i = 0; i < kCars; i++)
    {
        const bool race = i < kRace && !g_racePool.empty();
        const std::vector<std::string>& pool = race ? g_racePool : g_newPool.empty() ? g_racePool : g_newPool;
        Lot l;
        l.race = race;
        for (uint32_t k = 0; !pool.empty() && k < 64; k++)
        {
            const std::string& c = pool[hal::UsedLotsHash(g_salt, uint32_t(g_week) * 8 + uint32_t(i), k) % pool.size()];
            if (taken.insert(c).second)
            {
                l.label = c;
                break;
            }
        }
        l.seed = int(hal::UsedLotsHash(g_salt ^ 0xA5C7u, uint32_t(g_week), uint32_t(i)) & 0x3FFFFFFF) | 1;
        g_lots[i] = l;
    }
}

// the card's auction for this week (under g_lock)
void Load(int week)
{
    const std::filesystem::path path = hal::CardRoot() / kFile;
    if (path == g_path && week == g_week && g_salt)
        return;
    const std::string text = hal::IniRead(path);
    uint32_t salt = 0;
    int saved = -1;
    if (const size_t at = text.find("seed="); at != std::string::npos)
        salt = strtoul(text.c_str() + at + 5, nullptr, 16);
    if (const size_t at = text.find("week="); at != std::string::npos)
        saved = atoi(text.c_str() + at + 5);
    g_path = path;
    g_salt = salt ? salt : Fresh();
    g_week = week;
    g_current = -1;
    Stock();
    if (saved == week)
        for (int i = 0; i < kCars; i++)
            if (const size_t at = text.find("\nlot" + std::to_string(i) + "="); at != std::string::npos)
            {
                char* p = nullptr;
                g_lots[i].state = int(strtol(text.c_str() + at + 6, &p, 10)) == kWon ? kWon : kSold;
                g_lots[i].price = p ? atoi(p) : 0;
            }
    if (!salt || saved != week)
        Save();
    std::string list;
    for (const Lot& l : g_lots)
        list += (list.empty() ? "" : ", ") + l.label;
    Log("auction: week %d, card's number %08X: %s", week, g_salt, list.c_str());
}

Lot* At(const std::string& i)
{
    const int n = atoi(i.c_str());
    return n >= 0 && n < kCars && g_week >= 0 ? &g_lots[n] : nullptr;
}

int Step(int price) { return std::max(100, Round100(price * 0.05)); }
int RivalMost(const Lot& l) { return std::max(l.start, int(l.ceiling * 0.97 / 100) * 100); }
int NextBid(const Lot& l) { return l.bids ? std::min(l.price + Step(l.price), l.ceiling) : l.start; }

// who bids on this car: the same names each time it is opened, each with a limit of their own; the last one goes on for as
// long as any rival would, so the names only show how the bidding stands and don't change its odds
void Seat(Lot& l, int lot)
{
    l.bidders = { { "You" } };
    l.leader = -1, l.before = 0;
    if (g_rivals == 0)
        return;
    std::uniform_real_distribution<double> u(0.2, 0.95); // (squared below: most give up early)
    const int most = RivalMost(l), names = int(std::size(kNames));
    const int first = int(hal::UsedLotsHash(g_salt ^ 0x51D3u, uint32_t(g_week), uint32_t(lot)) % uint32_t(names)); // every seventh name from there: all different
    const int last = std::uniform_int_distribution<int>(1, kOthers)(g_rng);
    for (int i = 1; i <= kOthers; i++)
    {
        const double q = u(g_rng);
        l.bidders.push_back({ kNames[(first + 7 * i) % names], i == last ? most : l.start + int((most - l.start) * q * q) });
    }
}
// those who are past their limit cross themselves off one after another while the bar runs
bool Out(const Lot& l, int i)
{
    const int price = g_busy && g_tick < 3 + 6 * i ? l.before : l.price;
    return i > 0 && i != l.leader && price >= l.bidders[size_t(i)].limit;
}

// whether a rival answers the bid just made, when, and with how much
void PlanRival(Lot& l)
{
    g_rivalTick = -1, g_rivalBid = 0;
    const int most = RivalMost(l);
    if (g_rivals == 0 || l.price >= most)
        return;
    const double q = std::clamp(double(l.price - l.start) / std::max(1, l.ceiling - l.start), 0.0, 1.0);
    // your driver level is your name in the room: nobody at level 1, and the more it counts for the fewer dare to answer
    const int level = std::clamp(atoi(hal::XpCommand("level")), 1, 30);
    const double name = (level - 1) / 29.0;
    const double p = g_rivals == 2 ? 0.95 * (1.0 - q * q * q) : 0.92 * (1.0 - q * q) * (1.0 - 0.55 * name);
    Log("auction: driver level %d, a rival answers %.0f times in 100 at this price", level, p * 100);
    std::uniform_real_distribution<double> u(0.0, 1.0);
    if (u(g_rng) >= p)
        return;
    const int bid = std::min(most, Round100(l.price * (1.05 + 0.05 * u(g_rng))));
    if (bid <= l.price)
        return;
    std::vector<int> can; // someone still in at that price
    for (int i = 1; i < int(l.bidders.size()); i++)
        if (l.bidders[size_t(i)].limit >= bid)
            can.push_back(i);
    if (can.empty())
        return;
    g_rivalWho = can[std::uniform_int_distribution<size_t>(0, can.size() - 1)(g_rng)];
    g_rivalBid = bid;
    g_rivalTick = 8 + int(u(g_rng) * 34);
}

bool g_afterWin = false; // a car won, GetCarRoot showing it
int Percent(const Lot& l) { return l.value > 0 ? std::clamp(int(100 - (long long)l.price * 100 / l.value), 0, 99) : 0; }
}

const char* hal::AuctionCommand(const char* what)
{
    static std::string text;
    std::lock_guard guard(g_lock);
    static const bool env = [] { // tests: GT4_AUCTION_RIVALS=0 none, 1 normal, 2 keen
        if (const char* e = getenv("GT4_AUCTION_RIVALS"))
            g_rivals = std::clamp(atoi(e), 0, 2);
        return true;
    }();
    (void)env;
    const std::string w = what ? what : "";
    const size_t bar = w.find('|');
    const std::string verb = w.substr(0, bar), arg = bar == std::string::npos ? std::string() : w.substr(bar + 1);
    text.clear();
    if (verb == "afterwin") // GetCarRoot's OK: "1" once after a car won here (back to the Auction, not a showroom)
    {
        const bool was = g_afterWin;
        g_afterWin = false;
        return was ? "1" : "";
    }
    if (verb == "week") // the page's first question: the week, getElapsedWeek(100000)
    {
        Load(atoi(arg.c_str()));
        return "";
    }
    if (g_week < 0)
        return "";
    if (verb == "focus")
        return (text = std::to_string(g_focus + 1)).c_str();
    if (verb == "cur")
        return (text = std::to_string(std::max(0, g_current))).c_str();
    if (verb == "busy")
        return g_busy ? "1" : "";
    Lot* l = verb == "open" || verb == "label" || verb == "seed" || verb == "made" || verb == "race" || verb == "state" || verb == "name" || verb == "listprice"
        ? At(arg)
        : g_current >= 0 ? &g_lots[g_current] : nullptr;
    if (!l || l->label.empty())
        return "";
    if (verb == "label")
        text = l->label;
    else if (verb == "seed")
        text = std::to_string(l->seed);
    else if (verb == "race")
        text = l->race ? "1" : "";
    else if (verb == "name")
        text = gt4_vspec_label_name(G(l->label));
    else if (verb == "made") // the page has just made the car (makeUsed): its value, with what its parts add
    {
        if (!l->value)
        {
            const int retail = std::max(100, gt4_vspec_car_price(G(l->label)));
            l->value = retail + std::max(0, gt4_auction_premium(G(l->label), retail));
            const uint32_t h = hal::UsedLotsHash(g_salt, uint32_t(g_week), uint32_t(l->seed));
            l->start = Round100(double(l->value) * (300 + int(h % 201)) / 1000.0);
            l->ceiling = Round100(l->value * 0.9);
            if (l->state == kOpen)
                l->price = l->start;
            Log("auction: %s worth %s (retail %s), bids from %s, rivals stop by %s", l->label.c_str(), Money(l->value).c_str(), Money(retail).c_str(),
                Money(l->start).c_str(), Money(l->ceiling).c_str());
        }
    }
    else if (verb == "bidding") // you have bid on it, and it is not yours
        text = l->state == kBidding ? "1" : "";
    else if (verb == "state")
        text = l->state == kSold ? "sold" : l->state == kWon ? "won" : "";
    else if (verb == "listprice")
        text = Money(l->state == kSold || l->state == kWon ? l->price : l->start); // the opening bid, or what it went for (a stamp says which)
    else if (verb == "open") // the bid page opens on this car
    {
        g_current = g_focus = atoi(arg.c_str());
        g_rivalTick = -1, g_rivalBid = 0;
        g_busy = false;
        if (l->state == kOpen)
            l->bids = 0, l->price = l->start, l->youLead = false, Seat(*l, g_current);
    }
    else if (verb == "retail")
        text = "Value " + Money(l->value);
    else if (verb == "now")
        text = Money(l->price);
    else if (verb == "lead")
        text = l->state == kWon ? "Sold to you" : l->state == kSold ? "Sold to a rival" : !l->bids ? "Opening bid" : l->youLead ? std::string("Your bid") : l->bidders[size_t(l->leader)].name + "'s bid";
    else if (verb == "save")
        text = l->value ? "You save " + std::to_string(Percent(*l)) + " per cent" : ""; // (no % sign: the game reads its texts as formats)
    else if (verb == "next")
        text = l->state == kOpen || l->state == kBidding ? std::to_string(NextBid(*l)) : "";
    else if (verb == "nextbid")
        text = (l->state == kOpen || l->state == kBidding) && !l->youLead ? "Bid " + Money(NextBid(*l)) : "";
    else if (verb == "credits")
        text = "Your credits " + Money(gt4_credits_now());
    else if (verb == "after") // what you would have left after your next bid
        text = (l->state == kOpen || l->state == kBidding) && !l->youLead && (long long)gt4_credits_now() >= NextBid(*l)
            ? "After this bid " + Money((long long)gt4_credits_now() - NextBid(*l)) : "";
    else if (verb == "can") // "" when you may bid, else why not
    {
        if (l->state == kSold || l->state == kWon)
            text = l->state == kSold ? "A rival has bought this car." : "You have bought this car.";
        else if (l->youLead)
            text = "You have the highest bid.";
        else if (gt4_credits_now() < NextBid(*l))
            text = "You need " + Money(NextBid(*l)) + " to bid.";
    }
    else if (verb == "bid") // you bid; the closing bar starts
    {
        if (l->state == kSold || l->state == kWon || l->youLead)
            return "";
        l->before = l->price;
        l->price = NextBid(*l);
        l->bids++;
        l->youLead = true;
        l->state = kBidding;
        l->leader = 0;
        l->bidders[0].bid = l->price;
        PlanRival(*l);
        g_busy = true;
        g_tick = 0;
        Save();
        Log("auction: you bid %s on %s%s", Money(l->price).c_str(), l->label.c_str(),
            g_rivalBid ? (", " + l->bidders[size_t(g_rivalWho)].name + " will answer " + Money(g_rivalBid)).c_str() : ", no rival answers");
        text = std::to_string(l->price);
    }
    else if (verb == "tick") // the closing bar at tick n of 50: a rival's bid, or ""
    {
        g_tick = atoi(arg.c_str());
        if (g_rivalBid && g_tick >= g_rivalTick && l->youLead)
        {
            l->price = g_rivalBid;
            l->bids++;
            l->youLead = false;
            l->leader = g_rivalWho;
            l->bidders[size_t(g_rivalWho)].bid = l->price;
            g_rivalTick = -1, g_rivalBid = 0;
            g_busy = false;
            text = Money(l->price);
        }
    }
    else if (verb == "won") // the bar ran out on your bid: the price to pay, "" if not yours
    {
        g_busy = false;
        if (l->youLead && l->state == kBidding)
        {
            l->state = kWon;
            g_afterWin = true;
            Save();
            Log("auction: %s won for %s", l->label.c_str(), Money(l->price).c_str());
            text = std::to_string(l->price);
        }
    }
    else if (verb == "walk") // the page is left: a car bid on goes to a rival
    {
        if (l->state == kBidding)
        {
            l->state = kSold;
            l->youLead = false;
            Save();
            Log("auction: walked away from %s, a rival has it for %s", l->label.c_str(), Money(l->price).c_str());
        }
        g_busy = false;
        g_current = -1;
    }
    else if (verb == "bidder" || verb == "amount" || verb == "stands") // the sheet's row n: a name, their last bid, and "lead", "in" or "out"
    {
        const int n = atoi(arg.c_str());
        if (n >= 0 && n < int(l->bidders.size()))
        {
            const Lot::Bidder& b = l->bidders[size_t(n)];
            text = verb == "bidder" ? b.name : verb == "stands" ? (n == l->leader ? "lead" : Out(*l, n) ? "out" : "in") : b.bid ? Money(b.bid).substr(4) : "";
        }
    }
    else if (verb == "bar") // the closing bar's words at tick n
    {
        const int n = atoi(arg.c_str());
        text = n < kTicks * 2 / 5 ? "Any more bids?" : n < kTicks * 3 / 4 ? "Going once..." : n < kTicks ? "Going twice..." : "Sold!";
    }
    return text.c_str();
}

void hal::AuctionReroll()
{
    std::lock_guard guard(g_lock);
    if (g_week < 0)
    {
        Log("auction: not opened yet, nothing to change");
        return;
    }
    g_salt = Fresh();
    g_current = -1;
    Stock();
    Save();
    Log("auction: another mix for week %d (debug panel), the card's number is now %08X", g_week, g_salt);
}
int hal::AuctionRivals() { return g_rivals; }
void hal::AuctionSetRivals(int mode) { g_rivals = std::clamp(mode, 0, 2); }
