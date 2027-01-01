// Z-tune's Auction (docs/AUCTION.md): an offline used car auction on the World Map. Each in-game week it has six cars, three
// race cars GT4 sells that no event gives as a prize and three dearer road cars from 2000 on, made as the used car lots make
// theirs (MCarGarage.makeUsed: mileage, paint, and parts one time in eight). Each starts at 30-50 % of its value; the
// player bids, and computer rivals may answer while the closing bar runs. No rival goes past 90 % of the value, and they
// give up sooner the nearer the price is to that, and at higher driver levels. One week in ten one of the cars is a good
// deal: it starts at 10-25 %, by the same rules otherwise. Walk away after bidding and a rival has the
// car for the week. The pages are in vspec_script.cpp (AuctionLayout, Auction); they ask here through "@synth" "au:...".
//
// You can sell a car of yours here too, once a week: the rivals bid against each other, and the last bid takes it.
//
// What the week's cars are, and which are sold or won, is kept in auction.ini beside the memory card's saves.
#include "hal/auction.h"
#include "hal/auction_sound.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "hal/cheats.h"
#include "hal/game_abi.h"
#include "hal/ini_text.h"
#include "hal/challenge.h"
#include "hal/low_memory.h"
#include "hal/run_play.h"
#include "hal/used_lots.h"
#include "hal/vspec.h"
#include "host/log.h"

extern "C" {
int GT4_GAME_ABI gt4_vspec_car_price(const char* label);          // src/game/runtime/vspec_car.c
int GT4_GAME_ABI gt4_vspec_car_for_sale(const char* label);       // a showroom sells it
const char* GT4_GAME_ABI gt4_vspec_label_name(const char* label); // its name as the game prints it
int GT4_GAME_ABI gt4_auction_premium(const char* label, int retail); // src/game/runtime/used_lots.c: the newest made car's parts
int GT4_GAME_ABI gt4_credits_now(void);
int GT4_GAME_ABI gt4_garage_day(int idx); // the day a garage car came in (below 0: the car you are in)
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
    int metres = -1;  // what makeUsed is told it has run; -1: as it makes it (a run's lot has its own)
    bool race = false, deal = false; // deal: starts at 10-25 % of its value, tagged "Good deal"
    int value = 0, start = 0, ceiling = 0, price = 0; // value: the car new, with what its parts add (0 until made)
    int state = kOpen, bids = 0;
    bool youLead = false;
    struct Bidder { std::string name; int limit = 0, bid = 0; }; // the most they pay, their last bid
    std::vector<Bidder> bidders; // the sheet's rows, you first
    int leader = -1, before = 0; // whose bid it is; the price before the bid now running
    bool jumped = false;         // your bid now running is a jump
    std::string buyer;           // the rival who has it, once sold to one
};

std::mutex g_lock;
std::filesystem::path g_path;
uint32_t g_salt = 0;
int g_week = -1;
Lot g_lots[kCars], g_last[kCars]; // this week's cars, and last week's with what became of them
bool g_view = false;             // the list shows last week's
struct Past { int week = -1, state[kCars]{}, price[kCars]{}; std::string buyer[kCars]; } g_past; // the week before in the card's file
int g_current = -1;
bool g_run = false; // a challenge run's sale: its two cars are the lots, and what became of them is kept in the run (run_play.cpp)
int g_rivals = 1;
bool g_dealAlways = false; // tests and the debug panel: a good deal every week
constexpr uint32_t kDealWeeks = 10;
int g_focus = 0;     // the list's row to come back to
bool g_busy = false; // the closing bar is running
// the rival's answer to the bid now running: at which tick, how much (0: none)
int g_rivalTick = -1, g_rivalBid = 0, g_rivalWho = 0;
int g_tick = 0; // the closing bar's last tick
std::mt19937 g_rng{ std::random_device{}() };

// Your own car's sale: once a week, 5 % to the house, never a car won here (it goes for less here than a dealer pays for
// it second-hand, but it was won for less still at a high driver level)
Lot g_sale;               // start: the opening bid; ceiling: the most any rival can pay; price: the bid so far
bool g_selling = false;   // the bid page is showing it
int g_saleStage = 0;      // 0 not begun, 1 the rivals bid, 2 over
int g_saleWeek = -1;      // the week of the card's last sale
int g_saleDealer = 0, g_saleDay = 0; // what a dealer pays for it, the day it came to the garage
bool g_picking = false; // the garage is open to choose the car
std::vector<std::string> g_won; // "label day" of each car won here, the day the garage has it from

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
    if (g_run)
    {
        for (int i = 0; i < kCars; i++)
            if (!g_lots[i].label.empty() && g_lots[i].state != kOpen)
                hal::runplay::SaleIs(i, std::to_string(g_lots[i].state == kWon ? int(kWon) : int(kSold)) + " " + std::to_string(g_lots[i].price) + " " + g_lots[i].buyer);
        return;
    }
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
            snprintf(b, sizeof b, "lot%d=%d %d ", i, g_lots[i].state == kWon ? int(kWon) : int(kSold), g_lots[i].price);
            t += b + g_lots[i].buyer + "\r\n";
        }
    if (g_saleWeek >= 0)
        t += "sale=" + std::to_string(g_saleWeek) + "\r\n";
    for (const std::string& car : g_won)
        t += "car=" + car + "\r\n";
    if (g_past.week >= 0) // the week before this one's, for the list of last week's sales
    {
        t += "past=" + std::to_string(g_past.week) + "\r\n";
        for (int i = 0; i < kCars; i++)
            if (g_past.state[i] == kWon || g_past.state[i] == kSold)
            {
                snprintf(b, sizeof b, "was%d=%d %d ", i, g_past.state[i], g_past.price[i]);
                t += b + g_past.buyer[i] + "\r\n";
            }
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

// the i'th rival (1 to kOthers) for a car: the same ones all week, all different (every seventh name from a place of the car's own)
std::string Name(int week, int lot, int i)
{
    const int names = int(std::size(kNames));
    return kNames[(int(hal::UsedLotsHash(g_salt ^ 0x51D3u, uint32_t(week), uint32_t(lot)) % uint32_t(names)) + 7 * i) % names];
}

// a week's cars, the same for this card and week each time
void Stock(Lot* lots, int week)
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
            const std::string& c = pool[hal::UsedLotsHash(g_salt, uint32_t(week) * 8 + uint32_t(i), k) % pool.size()];
            if (taken.insert(c).second)
            {
                l.label = c;
                break;
            }
        }
        l.seed = int(hal::UsedLotsHash(g_salt ^ 0xA5C7u, uint32_t(week), uint32_t(i)) & 0x3FFFFFFF) | 1;
        lots[i] = l;
    }
    const uint32_t h = hal::UsedLotsHash(g_salt ^ 0xDEA1u, uint32_t(week), 0x60D);
    if (g_dealAlways || h % kDealWeeks == 0)
        lots[h / kDealWeeks % kCars].deal = true;
}

// last week's: those you left alone went to a rival (for how much, once the page has made the car: "made")
void StockLast()
{
    for (Lot& l : g_last)
        l = Lot();
    if (g_week < 1)
        return;
    Stock(g_last, g_week - 1);
    for (int i = 0; i < kCars; i++)
    {
        const bool known = g_past.week == g_week - 1 && (g_past.state[i] == kWon || g_past.state[i] == kSold);
        g_last[i].state = known ? g_past.state[i] : int(kSold);
        g_last[i].price = known ? g_past.price[i] : 0;
        g_last[i].buyer = known ? g_past.buyer[i] : std::string();
        if (g_last[i].buyer.empty())
            g_last[i].buyer = Name(g_week - 1, i, 1 + int(hal::UsedLotsHash(g_salt ^ 0x77E1u, uint32_t(g_week - 1), uint32_t(i)) % kOthers));
    }
}
// "\nlot3=2 45000 R. Falk" of the card's file
bool Line(const std::string& text, const std::string& key, int& state, int& price, std::string& buyer)
{
    const size_t at = text.find("\n" + key + "=");
    if (at == std::string::npos)
        return false;
    const std::string line = text.substr(at + key.size() + 2, text.find_first_of("\r\n", at + 1) - at - key.size() - 2);
    char* p = nullptr;
    state = int(strtol(line.c_str(), &p, 10)) == kWon ? kWon : kSold;
    price = int(strtol(p, &p, 10));
    buyer.clear();
    for (const char* name : kNames) // (only a name of ours)
        if (*p && !strcmp(p + 1, name))
            buyer = name;
    return true;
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
    g_saleWeek = -1;
    if (const size_t at = text.find("\nsale="); at != std::string::npos)
        g_saleWeek = atoi(text.c_str() + at + 6);
    g_won.clear();
    for (size_t at = text.find("\ncar="); at != std::string::npos; at = text.find("\ncar=", at + 1))
        g_won.push_back(text.substr(at + 5, text.find_first_of("\r\n", at + 1) - at - 5));
    Stock(g_lots, week);
    g_past = Past();
    if (saved == week)
    {
        for (int i = 0; i < kCars; i++)
            Line(text, "lot" + std::to_string(i), g_lots[i].state, g_lots[i].price, g_lots[i].buyer);
        if (const size_t at = text.find("\npast="); at != std::string::npos)
        {
            g_past.week = atoi(text.c_str() + at + 6);
            for (int i = 0; i < kCars; i++)
                Line(text, "was" + std::to_string(i), g_past.state[i], g_past.price[i], g_past.buyer[i]);
        }
    }
    else if (saved >= 0) // a new week: what was this week's is the past
    {
        g_past.week = saved;
        for (int i = 0; i < kCars; i++)
            Line(text, "lot" + std::to_string(i), g_past.state[i], g_past.price[i], g_past.buyer[i]);
    }
    StockLast();
    if (!salt || saved != week)
        Save();
    std::string list;
    for (const Lot& l : g_lots)
        list += (list.empty() ? "" : ", ") + l.label;
    Log("auction: week %d, card's number %08X: %s", week, g_salt, list.c_str());
}

// a run's sale: rivals go up to 15 % past what the run's dealers ask, and nothing is kept here
void LoadRun()
{
    g_path.clear(); // (the card's own is read again when the run is left)
    g_salt = hal::runplay::SaleSeed(), g_week = 1, g_saleWeek = -1, g_current = -1, g_past = Past();
    for (int i = 0; i < kCars; i++)
        g_lots[i] = Lot(), g_last[i] = Lot();
    int i = 0;
    for (const hal::runplay::SaleLot& s : hal::runplay::SaleLots())
    {
        Lot& l = g_lots[i];
        l.label = s.label, l.seed = s.seed, l.metres = s.metres, l.value = s.price;
        l.start = l.price = Round100(s.price * 0.5), l.ceiling = std::max(l.start, Round100(s.price * 1.15));
        Line("\nlot=" + hal::runplay::SaleWas(i), "lot", l.state, l.price, l.buyer);
        if (hal::runplay::SaleWas(i).empty())
            l.state = kOpen, l.price = l.start, l.buyer.clear();
        if (++i == kCars)
            break;
    }
    if (g_focus >= i)
        g_focus = 0;
}

Lot* At(const std::string& i)
{
    const int n = atoi(i.c_str());
    return n >= 0 && n < kCars && g_week >= 0 ? (g_view ? &g_last[n] : &g_lots[n]) : nullptr;
}

int Step(int price) { return std::max(100, Round100(price * 0.05)); }
int RivalMost(const Lot& l) { return std::max(l.start, int(l.ceiling * 0.97 / 100) * 100); }
int NextBid(const Lot& l) { return l.bids ? std::min(l.price + Step(l.price), l.ceiling) : l.start; }
// a jump: 15 % over the price (or over the opening bid); fewer rivals dare to answer it. 0: no room left for one
int JumpBid(const Lot& l)
{
    const int price = l.bids ? l.price : l.start, bid = std::min(price + std::max(100, Round100(price * 0.15)), l.ceiling);
    return bid > NextBid(l) ? bid : 0;
}
constexpr double kJumpScare = 0.75;

// XP for a car bought here: 30 for Cr. 10,000, 60 for 100,000, 90 for a million (a won race of three laps at difficulty 5
// gives 180). A sale gives half of it, three quarters when it beat the dealer's price
int DealXp(int price) { return std::clamp(int(std::lround(30 * std::log10(std::max(price, 1000) / 1000.0))), 20, 120); }
int Level() { return g_run ? hal::runplay::SaleLevel() : std::clamp(atoi(hal::XpCommand("level")), 1, 30); }
const char* Reputation() // your driver level as the room sees it
{
    const int level = Level();
    return level >= 30 ? "Legend" : level >= 20 ? "Formidable" : level >= 15 ? "Renowned" : level >= 10 ? "Respected" : level >= 5 ? "Regular" : "Newcomer";
}

// who bids on this car: the same names each time it is opened, each with a limit of their own; the last one goes on for as
// long as any rival would, so the names only show how the bidding stands and don't change its odds
void Seat(Lot& l, int lot)
{
    l.bidders = { { "You" } };
    l.leader = -1, l.before = 0;
    if (g_rivals == 0)
        return;
    std::uniform_real_distribution<double> u(0.2, 0.95); // (squared below: most give up early)
    const int most = RivalMost(l);
    const int last = std::uniform_int_distribution<int>(1, kOthers)(g_rng);
    for (int i = 1; i <= kOthers; i++)
    {
        const double q = u(g_rng);
        l.bidders.push_back({ Name(g_week, lot, i), i == last ? most : l.start + int((most - l.start) * q * q) });
    }
}
// those who are past their limit cross themselves off one after another while the bar runs
bool Out(const Lot& l, int i)
{
    const int price = g_busy && g_tick < 3 + 6 * i ? l.before : l.price;
    return (i > 0 || &l == &g_sale) && i != l.leader && price >= l.bidders[size_t(i)].limit;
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
    const int level = Level();
    const double name = (level - 1) / 29.0;
    const double p = (g_rivals == 2 ? 0.95 * (1.0 - q * q * q) : 0.92 * (1.0 - q * q) * (1.0 - 0.55 * name)) * (l.jumped ? kJumpScare : 1.0);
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

int SalePays() { return Round100(g_sale.price * 0.95); }

// your car comes up: what GT4 pays for it is a quarter of its used value
void SaleOpen(const std::string& label, int dealer, int day)
{
    g_sale = Lot();
    g_sale.label = label;
    g_sale.value = dealer * 4;
    g_sale.start = g_sale.price = Round100(g_sale.value * 0.12);
    g_sale.ceiling = Round100(g_sale.value * 0.5);
    g_saleDealer = dealer, g_saleDay = day;
    g_saleStage = 0;
    g_selling = true;
    g_busy = false;
}
// Who bids: six rivals, each to a limit of 13-55 % of the used value, most of them low, and all of it up to 15 % more or
// less with the room's mood. Your name draws a keener room. Simulated, after the house's 5 %: 1.5 times what a dealer
// pays on average at level 1 (nine times in ten more than that), 1.7 times at 30
void SaleSeat()
{
    g_sale.bidders.clear();
    g_sale.leader = -1, g_sale.before = 0;
    if (g_rivals == 0)
        return;
    const int level = Level();
    std::uniform_real_distribution<double> u(0.0, 1.0);
    const double skew = g_rivals == 2 ? 0.5 : 1.7 - 0.7 * (level - 1) / 29.0;
    const double mood = 0.85 + 0.3 * u(g_rng);
    for (int i = 1; i <= 6; i++)
        g_sale.bidders.push_back({ Name(g_week, kCars, i), std::max(g_sale.start, Round100(g_sale.value * mood * (0.13 + 0.42 * std::pow(u(g_rng), skew)))) });
}
// the next rival to bid, how much and when; none: the bar runs out
void SalePlan()
{
    Lot& l = g_sale;
    g_rivalTick = -1, g_rivalBid = 0;
    std::uniform_real_distribution<double> u(0.0, 1.0);
    int want = l.leader < 0 ? l.start : std::max(l.price + 100, Round100(l.price * (1.05 + 0.07 * u(g_rng))));
    int most = 0;
    for (int i = 0; i < int(l.bidders.size()); i++)
        if (i != l.leader)
            most = std::max(most, l.bidders[size_t(i)].limit);
    if (most < want) // no one goes that far: the keenest one's last word, if it is more than the price
        want = most;
    if (want <= (l.leader < 0 ? 0 : l.price))
        return;
    std::vector<int> can;
    for (int i = 0; i < int(l.bidders.size()); i++)
        if (i != l.leader && l.bidders[size_t(i)].limit >= want)
            can.push_back(i);
    if (can.empty())
        return;
    g_rivalWho = can[std::uniform_int_distribution<size_t>(0, can.size() - 1)(g_rng)];
    g_rivalBid = want;
    g_rivalTick = 4 + int(u(g_rng) * (8 + 26 * std::clamp(double(l.price) / l.ceiling, 0.0, 1.0)));
}
const char* SaleCommand(const std::string& verb, const std::string& arg, std::string& text)
{
    Lot& l = g_sale;
    if (verb == "stage")
        text = std::to_string(g_saleStage);
    else if (verb == "begin") // the week's sale is spent from here on, whatever happens: the car only goes once it is sold
    {
        if (g_saleStage != 0)
            return "";
        g_saleStage = 1;
        g_saleWeek = g_week;
        g_busy = true;
        g_tick = 0;
        SaleSeat();
        SalePlan();
        Save();
        hal::AuctionSoundPlay(hal::kAuctionMurmur);
        Log("auction: your %s is up from %s, a dealer pays %s, driver level %d", l.label.c_str(), Money(l.start).c_str(), Money(g_saleDealer).c_str(), Level());
        text = "1";
    }
    else if (verb == "tick") // "1": a rival has bid, and the bar starts over
    {
        g_tick = atoi(arg.c_str());
        if (g_saleStage == 1 && g_rivalBid && g_tick >= g_rivalTick)
        {
            l.before = l.price;
            l.price = g_rivalBid;
            l.leader = g_rivalWho;
            l.bidders[size_t(l.leader)].bid = l.price;
            l.bids++;
            l.jumped = l.price >= g_saleDealer && l.before < g_saleDealer; // past what a dealer pays just now: the room stirs
            g_tick = 0;
            SalePlan();
            if (l.bids % 3 == 1 || l.jumped)
                hal::AuctionSoundPlay(l.jumped ? hal::kAuctionStir : hal::kAuctionMurmur);
            text = "1";
        }
    }
    else if (verb == "ended") // the bar has run out: what you receive, "" if it stays yours
    {
        if (g_saleStage != 1)
            return "";
        g_saleStage = 2;
        g_busy = false;
        if (l.leader >= 0)
        {
            l.state = kSold;
            l.buyer = l.bidders[size_t(l.leader)].name;
            hal::AuctionSoundPlay(hal::kAuctionSold);
            text = std::to_string(SalePays());
        }
        Log("auction: your %s %s at %s after %d bids%s", l.label.c_str(), text.empty() ? "stays yours" : "sold", Money(l.price).c_str(), l.bids, text.empty() ? "" : (", you receive " + Money(SalePays())).c_str());
    }
    else if (verb == "gone") // the garage has let it go
        g_won.erase(std::remove(g_won.begin(), g_won.end(), l.label + " " + std::to_string(g_saleDay)), g_won.end()), Save(), hal::XpGain(DealXp(l.price) / 2 * (l.price > g_saleDealer ? 3 : 2) / 2, "Car sold");
    else if (verb == "close")
        g_selling = false, g_busy = false;
    else if (verb == "retail")
        text = g_saleStage == 0 ? "Value " + Money(l.value) : "A dealer pays " + Money(g_saleDealer);
    else if (verb == "now")
        text = Money(g_saleStage == 0 ? g_saleDealer : l.price);
    else if (verb == "lead")
        text = g_saleStage == 0 ? "A dealer pays" : l.state == kSold ? "Sold to " + l.buyer : g_saleStage == 2 ? std::string("Not sold") : l.leader < 0 ? "Opening bid" : l.bidders[size_t(l.leader)].name + "'s bid";
    else if (verb == "nextbid")
        text = "Start the sale";
    else if (verb == "bar")
    {
        const int n = atoi(arg.c_str());
        text = l.leader < 0 ? "Who will start the bidding?" : n < kTicks * 2 / 5 ? "Any more bids?" : n < kTicks * 3 / 4 ? "Going once..." : "Going twice...";
    }
    else if (verb == "result")
        text = l.state == kSold ? "You receive " + Money(SalePays()) + "." : "No bids. The car stays yours.";
    else if (verb == "bidder" || verb == "amount" || verb == "stands")
    {
        const int n = atoi(arg.c_str());
        if (n >= 0 && n < int(l.bidders.size()))
        {
            const Lot::Bidder& b = l.bidders[size_t(n)];
            text = verb == "bidder" ? b.name : verb == "stands" ? (n == l.leader ? "lead" : Out(l, n) ? "out" : "in") : b.bid ? Money(b.bid).substr(4) : "";
        }
    }
    return text.c_str();
}

bool g_afterWin = false; // a car won, GetCarRoot showing it
}

const char* hal::AuctionCommand(const char* what)
{
    static std::string text;
    std::lock_guard guard(g_lock);
    static const bool env = [] { // tests: GT4_AUCTION_RIVALS=0 none, 1 normal, 2 keen
        if (const char* e = getenv("GT4_AUCTION_RIVALS"))
            g_rivals = std::clamp(atoi(e), 0, 2);
        if (const char* e = getenv("GT4_AUCTION_DEAL")) // 1: a good deal every week
            g_dealAlways = atoi(e) != 0;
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
        g_view = g_selling = g_picking = false;
        g_run = hal::RunOn();
        g_run ? LoadRun() : Load(atoi(arg.c_str()));
        hal::AuctionSoundPrepare();
        return "";
    }
    if (g_week < 0)
        return "";
    if (verb == "run")
        return g_run ? "1" : "";
    if (verb == "left") // a run's sale: whether any car is still to be had
    {
        for (const Lot& l : g_lots)
            if (!l.label.empty() && (l.state == kOpen || l.state == kBidding))
                return "1";
        return "";
    }
    if (verb == "focus")
        return (text = std::to_string(g_focus + 1)).c_str();
    if (verb == "cur")
        return (text = std::to_string(std::max(0, g_current))).c_str();
    if (verb == "busy")
        return g_busy ? "1" : "";
    if (verb == "view") // the list: "last" or "this" week's; answers "1" while it is last week's
    {
        if (!arg.empty())
            g_view = arg == "last";
        return g_view ? "1" : "";
    }
    if (verb == "reputation")
        return (text = Reputation()).c_str();
    if (verb == "selling")
        return g_selling ? "1" : "";
    if (verb == "bought") // "label place": a car won here is in the garage
    {
        const size_t a = arg.find(' ');
        if (a == std::string::npos || g_run)
            return "";
        g_won.push_back(arg.substr(0, a + 1) + std::to_string(gt4_garage_day(atoi(arg.c_str() + a))));
        if (g_won.size() > 1000)
            g_won.erase(g_won.begin());
        Save();
        if (g_current >= 0)
            hal::XpGain(DealXp(g_lots[g_current].price), "Car bought");
        return "";
    }
    if (verb == "sold") // this week's sale has been
        return g_saleWeek == g_week ? "1" : "";
    if (verb == "picking") // the garage is open for it: "1" or "0" sets it
    {
        if (!arg.empty())
            g_picking = arg == "1";
        return g_picking ? "1" : "";
    }
    if (verb == "sellable" || verb == "sell") // "label dealer's price, its place in the garage": "1" if it may be sold here; sell: it is the one
    {
        const size_t a = arg.find(' ');
        if (a == std::string::npos)
            return "";
        char* p = nullptr;
        const int dealer = int(strtol(arg.c_str() + a, &p, 10)), day = gt4_garage_day(std::max(0, int(strtol(p, nullptr, 10))));
        const std::string label = arg.substr(0, a);
        if (dealer <= 0 || std::find(g_won.begin(), g_won.end(), label + " " + std::to_string(day)) != g_won.end())
            return "";
        if (verb == "sell" && g_saleWeek != g_week)
            SaleOpen(label, dealer, day);
        return "1";
    }
    if (g_selling && verb == "dealnow")
        return "";
    if (g_selling && verb != "open" && verb != "deal" && verb != "label" && verb != "km" && verb != "seed" && verb != "made" && verb != "race" && verb != "state" && verb != "name" && verb != "listprice" && verb != "buyer" && verb != "worth")
        return SaleCommand(verb, arg, text);
    if (verb == "dealnow") // the bid page's car
        return g_current >= 0 && g_lots[g_current].deal ? "Good deal" : "";
    Lot* l = verb == "open" || verb == "deal" || verb == "label" || verb == "km" || verb == "seed" || verb == "made" || verb == "race" || verb == "state" || verb == "name" || verb == "listprice" || verb == "buyer" || verb == "worth"
        ? At(arg)
        : g_current >= 0 ? &g_lots[g_current] : nullptr;
    if (!l || l->label.empty())
        return "";
    if (verb == "label")
        text = l->label;
    else if (verb == "seed")
        text = std::to_string(l->seed);
    else if (verb == "km")
        text = std::to_string(l->metres);
    else if (verb == "race")
        text = l->race ? "1" : "";
    else if (verb == "deal")
        text = l->deal ? "Good deal" : "";
    else if (verb == "name")
        text = gt4_vspec_label_name(G(l->label));
    else if (verb == "made") // the page has just made the car (makeUsed): its value, with what its parts add
    {
        if (!l->value)
        {
            const int retail = std::max(100, gt4_vspec_car_price(G(l->label)));
            l->value = retail + std::max(0, gt4_auction_premium(G(l->label), retail));
            const uint32_t h = hal::UsedLotsHash(g_salt, uint32_t(g_week), uint32_t(l->seed));
            l->start = Round100(double(l->value) * (l->deal ? 100 + int(h % 151) : 300 + int(h % 201)) / 1000.0);
            l->ceiling = Round100(l->value * 0.9);
            if (l->state == kOpen)
                l->price = l->start;
            if (g_view && l->state == kSold && l->price <= 0) // no one saw it go: 45-80 % of the value
                l->price = std::clamp(Round100(double(l->value) * (450 + int(h / 201 % 351)) / 1000.0), l->start, l->ceiling);
            Log("auction: %s%s worth %s (retail %s), bids from %s, rivals stop by %s", l->deal ? "a good deal: " : "", l->label.c_str(), Money(l->value).c_str(), Money(retail).c_str(),
                Money(l->start).c_str(), Money(l->ceiling).c_str());
        }
    }
    else if (verb == "bidding") // you have bid on it, and it is not yours
        text = l->state == kBidding ? "1" : "";
    else if (verb == "state")
        text = l->state == kSold ? "sold" : l->state == kWon ? "won" : "";
    else if (verb == "buyer")
        text = l->state == kWon ? "Sold to you" : "Sold to " + l->buyer;
    else if (verb == "worth")
        text = "Value " + Money(l->value);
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
    else if (verb == "nextbid")
        text = (l->state == kOpen || l->state == kBidding) && !l->youLead ? "Bid " + Money(NextBid(*l)) : "";
    else if (verb == "nextjump")
        text = (l->state == kOpen || l->state == kBidding) && !l->youLead && JumpBid(*l) ? "Jump " + Money(JumpBid(*l)) : "";
    else if (verb == "can") // "" when you may bid ("can|jump": jump), else why not
    {
        if (l->state == kSold || l->state == kWon)
            text = l->state == kSold ? "A rival has bought this car." : "You have bought this car.";
        else if (l->youLead)
            text = "You have the highest bid.";
        else if (const int bid = arg == "jump" ? JumpBid(*l) : NextBid(*l); !bid)
            text = "The price is too near the top for a jump.";
        else if (gt4_credits_now() < bid)
            text = "You need " + Money(bid) + " to bid.";
        else if (g_run && hal::runplay::SaleFull())
            text = "Your garage is full: six cars.";
    }
    else if (verb == "bid") // you bid ("bid|jump": jump); the closing bar starts
    {
        if (l->state == kSold || l->state == kWon || l->youLead)
            return "";
        l->jumped = arg == "jump" && JumpBid(*l);
        l->before = l->price;
        l->price = l->jumped ? JumpBid(*l) : NextBid(*l);
        l->bids++;
        l->youLead = true;
        l->state = kBidding;
        l->leader = 0;
        l->bidders[0].bid = l->price;
        PlanRival(*l);
        g_busy = true;
        g_tick = 0;
        Save();
        hal::AuctionSoundPlay(l->jumped ? hal::kAuctionStir : hal::kAuctionMurmur);
        Log("auction: you %s %s on %s%s", l->jumped ? "jump to" : "bid", Money(l->price).c_str(), l->label.c_str(),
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
            l->buyer = l->bidders[size_t(g_rivalWho)].name; // (it is theirs if the game stops here)
            Save();
            hal::AuctionSoundPlay(hal::kAuctionMurmur);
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
            hal::AuctionSoundPlay(hal::kAuctionSold);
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
            l->buyer = l->leader > 0 ? l->bidders[size_t(l->leader)].name : Name(g_week, g_current, 1);
            Save();
            hal::AuctionSoundPlay(hal::kAuctionSold);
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
    g_past = Past();
    Stock(g_lots, g_week);
    StockLast();
    Save();
    Log("auction: another mix for week %d (debug panel), the card's number is now %08X", g_week, g_salt);
}
bool hal::AuctionDealAlways() { return g_dealAlways; }
void hal::AuctionSetDealAlways(bool on) // this week's cars stay; which of them is a deal, and its price, change
{
    std::lock_guard guard(g_lock);
    g_dealAlways = on;
    if (g_week < 0)
        return;
    Lot fresh[kCars];
    Stock(fresh, g_week);
    for (int i = 0; i < kCars; i++)
        if (g_lots[i].state == kOpen && !(g_current == i))
            g_lots[i] = fresh[i];
}
int hal::AuctionRivals() { return g_rivals; }
void hal::AuctionSetRivals(int mode) { g_rivals = std::clamp(mode, 0, 2); }
