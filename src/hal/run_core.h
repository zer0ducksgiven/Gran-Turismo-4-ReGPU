#pragma once
// The challenge run's rules, on their own: no game, no files, no clock. A seed gives the same map, lots, races and offers every
// time, whatever order they are met in: each one is drawn from the seed and its own place. tests/challenge plays thousands of runs.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace run
{
constexpr int kStages = 8, kSteps = 6, kLanes = 3, kGarage = 6, kLotCars = 4, kStartMoney = 3000;
// HP: the most a rival has in each stage, and a lot's cars. The player's own may have more: what is put into a car is its own reward
// The finale comes after the last stage, as one more (kFinale)
constexpr int kFinale = kStages;
constexpr int kCap[kStages + 1] = { 110, 150, 200, 260, 330, 420, 530, 680, 900 };

// draws of one place in a run
class Dice
{
public:
    Dice(uint32_t seed, int stage, int step, int lane, int what);
    uint32_t Next();
    int Below(int n) { return int(uint64_t(Next()) * uint32_t(n) >> 32); } // 0 to n - 1
    bool Chance(int percent) { return Below(100) < percent; }

private:
    uint64_t m_state;
};

struct Model // a car of the disc
{
    std::string label;
    int hp = 0, kg = 0, year = 0, country = 0, drive = 0; // drive: 0 FR, 1 FF, 2 4WD, 3 MR, 4 RR
    int price = 0;                                        // new
};
struct Car // one of the run's
{
    int model = -1, hp = 0, km = 0, price = 0;
    std::string name;
};

enum class Stop : uint8_t { None, Race, Elite, Lot, Mechanic, Scrapyard, Mystery, Auction, Duel, Big, Fair, Crates, Swap, Final };
enum class Twist : uint8_t { None, Rain, Night, WornTyres, FastWear, StartLast, Ballast, NoAids, NoHud, Manual, HeadStart, BonnetView, Double, PinkSlip, Count };
enum class Limit : uint8_t { None, Front, Rear, Four, Japan, Europe, America, Old, Light, Count };

enum class Sky : uint8_t { Own, Clouds, Rain, Storm, Snow, Fog };
enum class Hour : uint8_t { Own, Dawn, Morning, Noon, Dusk, Night };

struct Node
{
    Stop stop = Stop::None;
    uint8_t ways = 0; // the next step's lanes it leads to, a bit each
};
struct Stage
{
    std::array<std::array<Node, kLanes>, kSteps> at{};
    int boss = 0; // which of the eight; the finale's has no theme: -1
};
struct Race
{
    int course = 0, minutes = 0;
    int target = 1; // the last place that will do; 0: in front of the boss
    Twist twist = Twist::None;
    Limit limit = Limit::None;
    int pay = 0;
    int rival = 0; // the strongest rival, in percent of the power of the car that is raced (RivalPower)
    int cars = 6, start = 5; // on the grid, and the player's place there
    Sky sky = Sky::Own;
    Hour hour = Hour::Own;
};

inline bool IsRace(Stop s) { return s == Stop::Race || s == Stop::Elite || s == Stop::Duel || s == Stop::Big || s == Stop::Final; }

Stage MakeStage(uint32_t seed, int stage);
Race MakeRace(uint32_t seed, int stage, int step, int lane, Stop stop, int courses, int typical); // typical: Typical()
// The finale: a lot, a workshop, and then a finalist at each of the last steps, one of three to choose from. A car that has won there is
// done for the day. theme: of the eight bosses'
constexpr int kFinalFrom = 2;
int FinalTheme(uint32_t seed, int step, int lane);
Race MakeBoss(uint32_t seed, int stage, int courses, int typical);
bool Fits(const Model& m, Limit l);
// By the car: three laps at most under 150 HP, and slowly more. metres: of a lap
int Laps(const Race& r, int hp, int metres);
int UsedPrice(const Model& m, int km);
int Typical(const std::vector<Model>& models, int stage); // what a car for that stage costs, used
// The power of the strongest rival, if it weighed what the car does. Always the car's own power times the race's percent, never more
// than the stage's cap: a junker meets junkers, and a car that has outgrown its stage is ahead of it. What the player put into the car counts: parts, and being near the cap
int RivalPower(int hp, int parts, int stage, int rival);
double Sprint(double hp, double kg); // seconds a car takes for a straight and a half
double Ahead(double hp, double kg, double thanHp, double thanKg); // how much faster a car is than another: 0.05 is a twentieth

// the cars of a lot; roadside: when no car is left, all cheap enough for the money if there are any
std::vector<Car> MakeLot(uint32_t seed, int stage, int step, int lane, const std::vector<Model>& models, int money, bool roadside);
// a car to be won, or got in a swap: from low to high percent of hp
Car MakePrize(uint32_t seed, int stage, int step, int lane, int what, const std::vector<Model>& models, int hp, int low, int high);
// The run's first car, by what is behind the barn's door: any, or what a run before has opened up
enum class Barn : uint8_t { Any, Kei, Classic, Four, Poor, Count }; // Poor: any car, and no money
Car MakeStarter(uint32_t seed, const std::vector<Model>& models, Barn barn);
int BarnFrom(Barn b); // the stage a run must have reached for it
// What may happen on the way from one stop to the next: small things, as many good as bad
enum class Luck : uint8_t { None, Sponsor, Friend, Raffle, Crowd, Letter, Colds, Flat, Ticket, Stone, NoCrowd, Clouds, Practice, Bet, Lift, Count };
Luck MakeLuck(uint32_t seed, int stage, int step, int lane, Luck last, bool pending, bool insured); // pending: something is on for the next race already
int LuckMoney(Luck l, int typical);
int Cheapest(const std::vector<Model>& models, int stage); // no lot has a car for less: with less money and no car a run is over
}
