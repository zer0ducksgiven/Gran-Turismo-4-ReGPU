#include "hal/run_core.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace run
{
Dice::Dice(uint32_t seed, int stage, int step, int lane, int what)
    : m_state(uint64_t(seed) << 32 | uint32_t(stage & 0xFF) << 24 | uint32_t(step & 0xFF) << 16 | uint32_t(lane & 0xFF) << 8 | uint32_t(what & 0xFF))
{
    Next(), Next();
}
uint32_t Dice::Next() // splitmix64
{
    uint64_t z = m_state += 0x9E3779B97F4A7C15ull;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ z >> 27) * 0x94D049BB133111EBull;
    return uint32_t((z ^ z >> 31) >> 32);
}

namespace
{
enum What { kMap, kRace, kLot, kStart, kBossOrder, kBossRace, kExtra, kSky, kPrize, kLuck, kFinal };
constexpr int kMostKm = 180000;

Limit LimitAt(uint32_t seed, int stage, int step, int lane)
{
    Dice d(seed, stage, step, lane, 0x40);
    // the run's first race takes any car. At most one lane of a step has a limit (see MakeStage), so there is always a way on
    if ((!stage && !step) || Dice(seed, stage, step, 0, 0x41).Below(kLanes) != lane || !d.Chance(55))
        return Limit::None;
    return Limit(1 + d.Below(int(Limit::Count) - 1));
}
}

Stage MakeStage(uint32_t seed, int stage)
{
    Stage s;
    Dice d(seed, stage, 0, 0, kMap);
    const bool finale = stage >= kFinale;
    // three steps are races on every lane, the first of them the stage's first; one is lots; two are anything
    std::array<int, kSteps - 1> kind = { 0, 0, 1, 2, 2 };
    for (int i = int(kind.size()) - 1; i > 0; i--)
        std::swap(kind[i], kind[d.Below(i + 1)]);
    for (int step = 0; step < kSteps; step++)
    {
        const int k = step ? kind[step - 1] : 0;
        const int odd = d.Below(kLanes);
        for (int lane = 0; lane < kLanes; lane++)
        {
            Stop& to = s.at[step][lane].stop;
            if (k == 0)
                to = step && lane == odd && d.Chance(60) ? Stop::Elite : Stop::Race;
            else if (k == 1)
                to = stage % 2 && lane == odd ? Stop::Auction : Stop::Lot;
            else
            {
                const int r = d.Below(100);
                to = r < 30 ? Stop::Mystery : r < 55 ? Stop::Mechanic : r < 70 && stage ? Stop::Scrapyard : r < 85 ? Stop::Race : Stop::Mystery;
            }
        }
        // ways on: straight, and one lane over at times. Every stop can be reached, and every one leads to two lanes at least:
        // with a limit on one lane of a step at most, a car is never shut out
        for (int lane = 0; lane < kLanes; lane++)
        {
            uint8_t w = uint8_t(1 << lane);
            w |= lane == 0 ? 2 : lane == 2 ? 2 : d.Chance(50) ? 1 : 4;
            s.at[step][lane].ways = step + 1 < kSteps ? w : 1;
        }
    }
    // some of them are something rarer. The first step stays a plain race
    Dice e(seed, stage, 0, 0, kExtra);
    for (int step = 1; step < kSteps; step++)
        for (int lane = 0; lane < kLanes; lane++)
        {
            Stop& to = s.at[step][lane].stop;
            const int r = e.Below(100);
            if (to == Stop::Race)
                to = r < 20 ? Stop::Big : r < 36 && stage ? Stop::Duel : to;
            else if (to == Stop::Mystery || to == Stop::Mechanic || to == Stop::Scrapyard)
                to = r < 17 ? Stop::Fair : r < 34 ? Stop::Crates : r < 47 ? Stop::Swap : to;
        }
    if (finale)
    {
        constexpr Stop first[2][kLanes] = { { Stop::Lot, Stop::Auction, Stop::Lot }, { Stop::Mechanic, Stop::Scrapyard, Stop::Mechanic } };
        for (int step = 0; step < kSteps; step++)
            for (int lane = 0; lane < kLanes; lane++)
                s.at[step][lane].stop = step < kFinalFrom ? first[step][lane] : Stop::Final;
        s.boss = -1;
        return s;
    }
    std::array<int, kStages> order{};
    for (int i = 0; i < kStages; i++)
        order[i] = i;
    Dice b(seed, 0, 0, 0, kBossOrder);
    for (int i = kStages - 1; i > 0; i--)
        std::swap(order[i], order[b.Below(i + 1)]);
    s.boss = order[stage];
    return s;
}

namespace
{
void MakeSky(Race& r, uint32_t seed, int stage, int step, int lane)
{
    Dice d(seed, stage, step, lane, kSky);
    if (!stage && !step)
        return;
    const int sky = d.Below(100), hour = d.Below(100);
    // (no snow: on road tyres an even race becomes a lottery, a rear-wheel drive car the loser, and there is a car to lose)
    r.sky = sky < 8 ? Sky::Clouds : sky < 20 ? Sky::Rain : sky < 24 && stage >= 2 ? Sky::Storm : sky < 31 ? Sky::Fog : Sky::Own;
    r.hour = hour < 7 ? Hour::Dawn : hour < 12 ? Hour::Morning : hour < 20 ? Hour::Dusk : hour < 32 ? Hour::Night : Hour::Own;
}
int StartPlace(int cars, int target) { return std::min(cars, target + 2); } // two places to make up, however many cars: a driver no better than the rest gains no more in so few laps
}

Race MakeRace(uint32_t seed, int stage, int step, int lane, Stop stop, int courses, int typical)
{
    Dice d(seed, stage, step, lane, kRace);
    Race r;
    const bool elite = stop == Stop::Elite;
    r.course = d.Below(std::max(courses, 1));
    r.minutes = 3 + d.Below(4) * 2 / 3;
    const bool first = !stage && !step; // a junker, and nothing to replace it with: third will do
    const bool hard = elite || (d.Chance(35) && !first);
    r.target = hard || first ? 3 : 1;
    // the strongest of five; the others are slower. The first race of all is the easiest: there is no second car yet
    r.rival = (elite ? 96 : hard ? 90 : first ? 78 : 84) + d.Below(7);
    r.limit = LimitAt(seed, stage, step, lane);
    if ((stage || step) && d.Chance(50))
        r.twist = Twist(1 + d.Below(int(Twist::Count) - 1));
    if (r.twist == Twist::Rain || r.twist == Twist::Night || r.twist == Twist::PinkSlip) // (the sky's, and a stop of its own)
        r.twist = Twist::None;
    if (!stage && (r.twist == Twist::WornTyres || r.twist == Twist::FastWear || r.twist == Twist::Ballast || r.twist == Twist::HeadStart || r.twist == Twist::StartLast))
        r.twist = Twist::None;
    int share = elite ? 50 : hard ? 40 : 25;
    if (r.twist == Twist::Double)
        share *= 2;
    else if (r.twist != Twist::None)
        share = share * 6 / 5;
    if (stop == Stop::Duel || stop == Stop::Big) // (any car may, so there is always a way on)
        r.limit = Limit::None, r.twist = Twist::None;
    if (stop == Stop::Duel) // one against one, for each other's cars
        r.target = 1, r.cars = 2, r.start = 2, r.rival = 90 + d.Below(6), share = 10;
    if (stop == Stop::Final)
    {
        r.limit = Limit::None, r.twist = Twist::None;
        r.target = 1, r.cars = 2, r.start = 2, r.rival = 93 + step - kFinalFrom, r.minutes = 4, share = 40;
    }
    Dice more(seed, stage, step, lane, 0x42);
    if (stop == Stop::Big)
        r.cars = 10 + 2 * more.Below(stage ? 4 : 2), r.target = (r.cars + 2) / 3, r.rival = 86 + d.Below(7), r.minutes++, share = 45;
    else if (stop == Stop::Race && stage && more.Chance(30))
        r.cars = 8, r.target = 3;
    if (r.cars > 2)
        r.start = first ? 4 : StartPlace(r.cars, r.target);
    // what makes it harder is made up for in part
    constexpr int ease[int(Twist::Count)] = { 0, 0, 0, 5, 1, 2, 5, 0, 1, 1, 5, 1, 0, 0 };
    r.rival -= ease[int(r.twist)];
    if (r.twist == Twist::StartLast)
        r.start = r.cars;
    MakeSky(r, seed, stage, step, lane);
    r.pay = std::max(500, typical * share / 100 / 100 * 100);
    return r;
}
int FinalTheme(uint32_t seed, int step, int lane)
{
    std::array<int, 4> themes = { 2, 3, 4, 6 }; // (those with cars of any power)
    Dice d(seed, kFinale, 0, 0, kFinal);
    for (int i = 3; i > 0; i--)
        std::swap(themes[size_t(i)], themes[size_t(d.Below(i + 1))]);
    return themes[size_t(step + lane) % themes.size()];
}
Race MakeBoss(uint32_t seed, int stage, int courses, int typical)
{
    Dice d(seed, stage, 0, 0, kBossRace);
    Race r;
    r.course = d.Below(std::max(courses, 1));
    r.minutes = 5 + d.Below(3);
    r.target = 0, r.cars = 2, r.start = 2;
    r.rival = 95 + std::min(stage, kStages - 1);
    MakeSky(r, seed, stage, kSteps, 0);
    r.pay = std::max(1000, typical * 80 / 100 / 100 * 100);
    return r;
}

bool Fits(const Model& m, Limit l)
{
    switch (l) // (countries here: 1 Japan, 2 Europe, 3 America)
    {
    case Limit::Front: return m.drive == 1;
    case Limit::Rear: return m.drive == 0 || m.drive >= 3;
    case Limit::Four: return m.drive == 2;
    case Limit::Japan: return m.country == 1;
    case Limit::Europe: return m.country == 2;
    case Limit::America: return m.country == 3;
    case Limit::Old: return m.year < 1990;
    case Limit::Light: return m.kg < 1000;
    default: return true;
    }
}
int Laps(const Race& r, int hp, int metres)
{
    const int most = (hp < 150 ? 3 : hp < 250 ? 4 : hp < 400 ? 5 : 6) + (!r.target && hp >= 150);
    const double kmh = 85 + std::min(hp, 600) * 0.16;
    return std::clamp(int(std::lround(r.minutes / 60.0 * kmh * 1000 / std::max(metres, 500))), 1, most);
}

int UsedPrice(const Model& m, int km)
{
    const double worn = 0.75 - 0.5 * std::min(km, kMostKm) / kMostKm;
    return std::max(500, int(m.price * worn) / 100 * 100);
}
namespace
{
bool ForStage(const Model& m, int stage, bool cheap) // a lot has cars from what the stage before allowed up to its own cap
{
    const int low = cheap ? 0 : stage ? kCap[stage - 1] * (stage == kFinale ? 55 : 70) / 100 : 60; // (few cars are as strong as the finale's)
    return m.price > 0 && m.hp >= low && m.hp <= kCap[stage];
}
}
int Typical(const std::vector<Model>& models, int stage)
{
    std::vector<int> p;
    for (const Model& m : models)
        if (ForStage(m, stage, false))
            p.push_back(UsedPrice(m, kMostKm / 2));
    if (p.empty())
        return 5000 * (stage + 1);
    std::nth_element(p.begin(), p.begin() + p.size() / 2, p.end());
    return p[p.size() / 2];
}
int RivalPower(int hp, int parts, int stage, int rival)
{
    const int cap = kCap[std::min(stage, kFinale)];
    const double full = std::clamp((double(hp) / cap - 0.6) / 0.4, 0.0, 1.0);
    const int early = 3 * std::max(0, 2 - stage); // the first two stages lean the player's way: there is little to lose a car from yet
    return int(std::lround(std::min(hp, cap) * (rival - early - 1.5 * std::min(parts, 4) - 4 * full) / 100));
}
double Sprint(double hp, double kg)
{
    // 60 km/h out of a corner, 750 m on: engine at four fifths of its power, tyres that hold 0.45 g, the air on 0.7 square metres
    double v = 60 / 3.6, x = 0, t = 0;
    for (constexpr double dt = 0.02; x < 750 && t < 120; t += dt)
    {
        v += std::max(std::min(hp * 745.7 * 0.8 / v / (kg + 75), 4.4) - 0.6 * 0.7 * v * v / (kg + 75) - 0.15, -1.0) * dt;
        x += v * dt;
    }
    return t;
}
double Ahead(double hp, double kg, double thanHp, double thanKg)
{
    // by the straight, which has the air in it; and by power for weight, as tyres that spin hide what a very strong car has left
    return std::max(Sprint(thanHp, thanKg) / Sprint(hp, kg), std::cbrt(hp / kg / (thanHp / thanKg))) - 1;
}

int BarnFrom(Barn b)
{
    constexpr int from[int(Barn::Count)] = { 0, 2, 4, 6, kFinale + 1 };
    return from[int(b)];
}
Car MakeStarter(uint32_t seed, const std::vector<Model>& models, Barn barn)
{
    Dice d(seed, 0, 0, 0, kStart);
    std::vector<int> any;
    for (int pass = 0; pass < 2 && any.empty(); pass++)
        for (int i = 0; i < int(models.size()); i++)
        {
            const Model& m = models[size_t(i)];
            const bool kind = pass || (barn == Barn::Kei ? m.kg < 850 && m.country == 1 : barn == Barn::Classic ? m.year < 1980 : barn == Barn::Four ? m.drive == 2 : true);
            if (kind && m.hp >= (barn == Barn::Kei ? 45 : 60) && m.hp <= 100 && m.price > 0 && m.price < 30000)
                any.push_back(i);
        }
    Car c;
    if (any.empty())
        return c;
    c.model = any[d.Below(int(any.size()))];
    c.km = 90000 + d.Below(kMostKm - 90000);
    c.hp = models[c.model].hp;
    c.price = UsedPrice(models[c.model], c.km);
    return c;
}
std::vector<Car> MakeLot(uint32_t seed, int stage, int step, int lane, const std::vector<Model>& models, int money, bool roadside)
{
    Dice d(seed, stage, step, lane, roadside ? 0x50 : kLot);
    std::vector<int> any;
    for (int i = 0; i < int(models.size()); i++)
        if (ForStage(models[i], stage, roadside) && (!roadside || UsedPrice(models[i], kMostKm) <= money))
            any.push_back(i);
    std::vector<Car> lot;
    while (int(lot.size()) < kLotCars && !any.empty())
    {
        const int at = d.Below(int(any.size()));
        Car c;
        c.model = any[at];
        any.erase(any.begin() + at);
        c.km = 10000 + d.Below(kMostKm - 10000);
        if (roadside && UsedPrice(models[c.model], c.km) > money)
            c.km = kMostKm;
        c.hp = models[c.model].hp;
        c.price = UsedPrice(models[c.model], c.km);
        lot.push_back(c);
    }
    return lot;
}
Car MakePrize(uint32_t seed, int stage, int step, int lane, int what, const std::vector<Model>& models, int hp, int low, int high)
{
    Dice d(seed, stage, step, lane, kPrize);
    for (int i = 0; i < what; i++)
        d.Next();
    std::vector<int> any;
    for (int wide = 0; wide < 100 && any.size() < 3; wide += 10)
    {
        any.clear();
        for (int i = 0; i < int(models.size()); i++)
            if (models[i].price > 0 && models[i].hp * 100 >= hp * (low - wide) && models[i].hp * 100 <= hp * (high + wide))
                any.push_back(i);
    }
    Car c;
    if (any.empty())
        return c;
    c.model = any[size_t(d.Below(int(any.size())))];
    c.km = 4000 + d.Below(110000);
    c.hp = models[c.model].hp;
    c.price = UsedPrice(models[c.model], c.km);
    return c;
}
Luck MakeLuck(uint32_t seed, int stage, int step, int lane, Luck last, bool pending, bool insured)
{
    constexpr int weight[int(Luck::Count)] = { 0, 10, 9, 9, 8, 3, 7, 8, 8, 7, 7, 8, 6, 9, 8 };
    Dice d(seed, stage, step, lane, kLuck);
    if ((!stage && step < 2) || !d.Chance(45))
        return Luck::None;
    for (int tries = 0; tries < 50; tries++)
    {
        int r = d.Below(107), k = 0;
        while (r >= 0 && ++k < int(Luck::Count))
            r -= weight[k];
        const Luck l = Luck(std::min(k, int(Luck::Count) - 1));
        const bool next = l == Luck::Crowd || l == Luck::Colds || l == Luck::NoCrowd || l == Luck::Clouds || l == Luck::Practice || l == Luck::Bet;
        if (l != last && !(next && pending) && !(l == Luck::Letter && insured))
            return l;
    }
    return Luck::None;
}
int LuckMoney(Luck l, int typical)
{
    const int share = l == Luck::Sponsor ? 14 : l == Luck::Flat ? 9 : l == Luck::Ticket ? 5 : l == Luck::Stone ? 7 : l == Luck::Bet ? 18 : l == Luck::Lift ? 8 : 0;
    return share ? std::max(200, typical * share / 100 / 100 * 100) : 0;
}
int Cheapest(const std::vector<Model>& models, int stage)
{
    int least = INT32_MAX;
    for (const Model& m : models)
        if (ForStage(m, stage, true))
            least = std::min(least, UsedPrice(m, kMostKm));
    return least;
}
}
