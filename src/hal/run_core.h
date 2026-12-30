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
constexpr int kCap[kStages] = { 110, 150, 200, 260, 330, 420, 530, 680 }; // HP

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

enum class Stop : uint8_t { None, Race, Elite, Lot, Mechanic, Scrapyard, Mystery, Auction };
enum class Twist : uint8_t { None, Rain, Night, WornTyres, FastWear, StartLast, Ballast, NoAids, NoHud, Manual, HeadStart, BonnetView, Double, PinkSlip, Count };
enum class Limit : uint8_t { None, Front, Rear, Four, Japan, Europe, America, Old, Light, Count };

struct Node
{
    Stop stop = Stop::None;
    uint8_t ways = 0; // the next step's lanes it leads to, a bit each
};
struct Stage
{
    std::array<std::array<Node, kLanes>, kSteps> at{};
    int boss = 0; // which of the eight
};
struct Race
{
    int course = 0, minutes = 0;
    int target = 1; // the last place that will do; 0: in front of the boss
    Twist twist = Twist::None;
    Limit limit = Limit::None;
    int pay = 0;
    int rival = 0; // the strongest rival, in percent of the power of the car that is raced (RivalPower)
};

Stage MakeStage(uint32_t seed, int stage);
Race MakeRace(uint32_t seed, int stage, int step, int lane, Stop stop, int courses, int typical); // typical: Typical()
Race MakeBoss(uint32_t seed, int stage, int courses, int typical);
bool Fits(const Model& m, Limit l);
bool MayEnter(const Car& c, const Model& m, int stage, Limit l);
int UsedPrice(const Model& m, int km);
int Typical(const std::vector<Model>& models, int stage); // what a car for that stage costs, used
// The power of the strongest rival, if it weighed what the car does. Always the car's own power times the race's percent, never the
// stage's cap: a junker meets junkers. What the player put into the car counts: parts, and being near the cap
int RivalPower(int hp, int parts, int stage, int rival);
double Sprint(double hp, double kg); // seconds a car takes for a straight and a half
double Ahead(double hp, double kg, double thanHp, double thanKg); // how much faster a car is than another: 0.05 is a twentieth

Car MakeStarter(uint32_t seed, const std::vector<Model>& models);
// the cars of a lot; roadside: when no car is left, all cheap enough for the money if there are any
std::vector<Car> MakeLot(uint32_t seed, int stage, int step, int lane, const std::vector<Model>& models, int money, bool roadside);
int Cheapest(const std::vector<Model>& models, int stage); // no lot has a car for less: with less money and no car a run is over
}
