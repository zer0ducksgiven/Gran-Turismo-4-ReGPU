// Plays the challenge run's rules (src/hal/run_core.h) thousands of times: first what must always hold for a map, then how far
// players of several strengths get. The players are a guess (a chance of reaching a target, by power and skill), good for finding
// dead ends and money that runs dry, not for telling how hard the races are.
//   clang++ -std=c++20 -O2 -Isrc tests/challenge/sim.cpp src/hal/run_core.cpp -o sim && ./sim [runs]
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "hal/run_core.h"
#include "hal/vspec_synth_cars.h"

using namespace run;
static int g_bad = 0;
#define MUST(x, ...) do { if (!(x)) { if (g_bad++ < 10) { printf("FAIL %s: ", #x); printf(__VA_ARGS__); puts(""); } } } while (0)

static std::vector<Model> Models()
{
    std::vector<Model> all; // the port's own table has power and weight; the rest is made up here, in likely shares
    Dice d(1, 0, 0, 0, 0);
    for (const SynthCar& c : kSynthCars)
        if (c.ps > 20 && !c.race)
            all.push_back({ c.car, int(c.ps * 0.986), c.kg, 1965 + d.Below(40), d.Below(100) < 60 ? 1 : d.Below(100) < 70 ? 2 : 3, d.Below(5),
                int(30 * std::pow(c.ps, 1.35)) / 10 * 10 });
    return all;
}
static void Paths(uint32_t seed, int stage, const Stage& s, int step, int lane, int races, int cars)
{
    const Stop at = s.at[step][lane].stop;
    races += IsRace(at), cars += at == Stop::Lot || at == Stop::Auction;
    if (step + 1 == kSteps)
    {
        MUST(races >= 3 && cars == 1, "seed %u stage %d: %d races, %d lots on a way", seed, stage, races, cars);
        return;
    }
    int open = 0;
    for (int next = 0; next < kLanes; next++)
        if (s.at[step][lane].ways >> next & 1)
        {
            const Stop to = s.at[step + 1][next].stop;
            open += !IsRace(to) || MakeRace(seed, stage, step + 1, next, to, 50, 9000).limit == Limit::None;
            Paths(seed, stage, s, step + 1, next, races, cars);
        }
    MUST(open, "seed %u stage %d step %d lane %d: no way on for every car", seed, stage, step, lane);
}

static int twists[int(Twist::Count)];
static int lucks[int(Luck::Count)], stops[16];
struct Result { int stage = 0, races = 0, deaths = 0; bool won = false; int champion = 0, cars = 0; double minutes = 0; int money = 0, stuck = 0; };
static Result Play(uint32_t seed, double skill, const std::vector<Model>& models)
{
    Result r;
    Dice luck(seed, 200, 0, 0, 99); // the driving
    std::vector<Car> garage{ MakeStarter(seed, models, Barn(seed % uint32_t(Barn::Count))) };
    MUST(garage[0].model >= 0, "seed %u: no starter", seed);
    int money = kStartMoney;
    bool insured = false;
    Luck last = Luck::None;
    const auto fresh = [&] { bool any = false; for (const Car& c : garage) any |= c.name != "spent"; return any; };
    const auto drive = [&](int stage, const Race& race, bool final = false) { // the best car that may enter; true: the target was met
        int best = -1;
        for (int i = 0; i < int(garage.size()); i++)
            if (!(final && garage[i].name == "spent" && fresh()) && Fits(models[garage[i].model], race.limit) && (best < 0 || garage[i].hp > garage[best].hp))
                best = i;
        if (best < 0)
            return -1;
        Car& c = garage[best];
        const double edge = std::log(double(RivalPower(c.hp, 0, stage, race.rival + (c.name == "spent" ? 6 : 0))) / c.hp);
        double x = skill - 2.2 * edge + (race.target >= 3 ? 1.6 : 0) - (race.twist == Twist::None ? 0 : 0.35);
        const bool met = luck.Below(10000) < 10000 / (1 + std::exp(-x));
        r.races++, r.minutes += race.minutes + 2;
        if (met && final)
            return money += race.pay, c.name = "spent", 1;
        if (met)
        {
            money += race.pay;
            c.hp += race.cars == 2 && race.target ? 0 : c.hp * (4 + luck.Below(7)) / 100; // the part picked, or their car
            if (race.cars == 2 && race.target && garage.size() < size_t(kGarage))
                garage.push_back(MakePrize(seed, stage, 0, 0, r.races % 50, models, c.hp, 90, 100));
            return 1;
        }
        r.deaths++;
        if (insured)
            insured = false;
        else
            garage.erase(garage.begin() + best);
        if (race.twist == Twist::Double && !garage.empty())
            garage.erase(garage.begin() + luck.Below(int(garage.size())));
        return 0;
    };
    const auto buy = [&](std::vector<Car> lot, int stage, bool must) {
        for (;;)
        {
            int best = -1, own = 0;
            for (const Car& c : garage)
                own = std::max(own, c.hp);
            for (int i = 0; i < int(lot.size()); i++)
                if (lot[i].price <= money && (must || garage.size() < 3 || lot[i].hp > own) && (best < 0 || lot[i].hp > lot[best].hp))
                    best = i;
            if (best < 0 || garage.size() >= size_t(kGarage))
                return;
            money -= lot[best].price;
            garage.push_back(lot[best]);
            lot.erase(lot.begin() + best);
            if (must)
                return;
        }
    };
    int asked = 0;
    const auto rescue = [&](int stage) { // no car that may race: the roadside lot, or the run is over
        if (!garage.empty())
            return true;
        const size_t before = garage.size();
        std::vector<Car> lot = MakeLot(seed, stage, 100 + asked++ % 100, 0, models, money, true);
        MUST(lot.empty() == (money < Cheapest(models, stage)), "seed %u: a roadside lot of %zu with %d Cr", seed, lot.size(), money);
        for (const Car& c : lot)
            MUST(c.price <= money, "seed %u: a roadside car for %d with %d Cr", seed, c.price, money);
        buy(lot, stage, true);
        return garage.size() > before;
    };
    for (int stage = 0; stage < kStages; stage++)
    {
        r.stage = stage;
        const Stage s = MakeStage(seed, stage);
        const int typical = Typical(models, stage);
        int lane = luck.Below(kLanes);
        for (int step = 0; step < kSteps; step++)
        {
            if (!rescue(stage))
                return r.money = money, r;
            if (step)
            {
                int to[kLanes], n = 0; // a way on that takes one of the cars
                for (int next = 0; next < kLanes; next++)
                    if (s.at[step - 1][lane].ways >> next & 1)
                    {
                        const Stop st = s.at[step][next].stop;
                        bool ok = !IsRace(st);
                        const Limit limit = ok ? Limit::None : MakeRace(seed, stage, step, next, st, 50, typical).limit;
                        for (const Car& c : garage)
                            ok |= Fits(models[c.model], limit);
                        if (ok)
                            to[n++] = next;
                    }
                MUST(n, "seed %u stage %d step %d: shut out", seed, stage, step);
                if (!n)
                    return r.stuck = 1, r;
                lane = to[luck.Below(n)];
            }
            const Luck l = MakeLuck(seed, stage, step, lane, last, false, insured);
            lucks[int(l)]++, last = l;
            const int sum = LuckMoney(l, typical);
            money = std::max(0, money + (l == Luck::Sponsor ? sum : l == Luck::Flat || l == Luck::Ticket || l == Luck::Stone ? -sum : 0));
            if (l == Luck::Raffle && garage.size() < size_t(kGarage))
                garage.push_back(MakePrize(seed, stage, step, lane, 0, models, kCap[stage], 55, 110));
            const Stop st = s.at[step][lane].stop;
            stops[int(st)]++;
            if (IsRace(st))
                drive(stage, MakeRace(seed, stage, step, lane, st, 50, typical));
            else if (st == Stop::Lot || st == Stop::Auction)
                buy(MakeLot(seed, stage, step, lane, models, money, false), stage, false);
            else if (st == Stop::Mystery && !insured && luck.Chance(8))
                insured = true;
        }
        for (;;)
        {
            if (!rescue(stage))
                return r.money = money, r;
            if (drive(stage, MakeBoss(seed, stage, 50, typical)) == 1)
                break;
        }
    }
    r.stage = kStages, r.won = true, r.cars = int(garage.size());
    const Stage s = MakeStage(seed, kFinale);
    const int typical = Typical(models, kFinale);
    for (int step = 0; step <= kSteps; step++)
    {
        const int lane = luck.Below(kLanes);
        const Stop st = step < kSteps ? s.at[step][lane].stop : Stop::Final;
        if (st == Stop::Final ? garage.empty() : !rescue(kFinale)) // (nobody sells cars once the finalists are up)
            return r.money = money, r;
        if (st == Stop::Lot || st == Stop::Auction)
            buy(MakeLot(seed, kFinale, step, lane, models, money, false), kFinale, false);
        else if (st == Stop::Final)
            while (drive(kFinale, step < kSteps ? MakeRace(seed, kFinale, step, lane, st, 50, typical) : MakeBoss(seed, kFinale, 50, typical), true) != 1)
                if (garage.empty())
                    return r.money = money, r;
    }
    r.champion = 1, r.money = money;
    return r;
}

int main(int argc, char** argv)
{
    const int runs = argc > 1 ? atoi(argv[1]) : 5000;
    const std::vector<Model> models = Models();
    for (uint32_t seed = 1; seed <= uint32_t(runs); seed++)
        for (int stage = 0; stage < kStages; stage++)
        {
            const Stage s = MakeStage(seed, stage), again = MakeStage(seed, stage);
            for (int lane = 0; lane < kLanes; lane++)
            {
                Paths(seed, stage, s, 0, lane, 0, 0);
                MUST(s.at[3][lane].stop == again.at[3][lane].stop && s.boss == again.boss, "seed %u: not the same twice", seed);
            }
        }
    MUST(MakeRace(7, 0, 0, 1, Stop::Race, 50, 5000).limit == Limit::None, "the first race has a limit");
    // rivals go by the car, not by the stage: none but an elite race's or a boss is stronger than it, and what is put into a car helps
    for (int stage = 0; stage < kStages; stage++)
        for (int hp = 40; hp <= kCap[stage] * 3 / 2; hp += 5)
            for (uint32_t seed = 1; seed < 40; seed++)
            {
                const Race easy = MakeRace(seed, stage, 1, 0, Stop::Race, 50, 5000);
                MUST(RivalPower(hp, 0, stage, easy.rival) <= std::min(hp, kCap[stage]), "stage %d: a race's rivals have %d HP against %d", stage, RivalPower(hp, 0, stage, easy.rival), hp);
                MUST(RivalPower(hp, 0, stage, MakeBoss(seed, stage, 50, 5000).rival) <= hp * 1.05 + 1, "stage %d: the boss against %d HP", stage, hp);
                MUST(RivalPower(hp, 2, stage, easy.rival) <= RivalPower(hp, 0, stage, easy.rival), "parts make the rivals stronger");
            }
    // laps by the car; a grid that can be beaten: room for the target, and never the pole's place to be won from the back of a big one
    for (uint32_t seed = 1; seed <= 400; seed++)
        for (int stage = 0; stage < kStages; stage++)
            for (int what = 0; what < 5; what++)
            {
                const Race r = what == 4 ? MakeBoss(seed, stage, 50, 5000) : MakeRace(seed, stage, 1 + int(seed % 5), int(seed % 3), what == 0 ? Stop::Race : what == 1 ? Stop::Elite : what == 2 ? Stop::Duel : Stop::Big, 50, 5000);
                for (int hp = 40; hp < 900; hp += 10)
                    for (int metres : { 1000, 2000, 4000, 8000, 20000 })
                    {
                        const int laps = Laps(r, hp, metres);
                        MUST(laps >= 1 && laps <= (hp < 150 ? 3 : 7), "%d laps with %d HP", laps, hp);
                    }
                MUST(r.cars >= 2 && r.cars <= 16 && r.start >= 1 && r.start <= r.cars && r.target < r.cars, "%d cars, from %d to %d", r.cars, r.start, r.target);
                MUST(r.cars <= 6 || r.target >= 3, "a win asked of %d cars", r.cars);
                MUST(stage || r.sky == Sky::Own || (r.sky != Sky::Storm && r.sky != Sky::Snow), "a storm in stage 1");
            }
    for (uint32_t seed = 1; seed <= 2000; seed++) // the finale: every way has a lot, a workshop and four finalists
    {
        const Stage s = MakeStage(seed, kFinale);
        for (int lane = 0; lane < kLanes; lane++)
        {
            MUST(s.at[0][lane].stop == Stop::Lot || s.at[0][lane].stop == Stop::Auction, "the finale has no lot");
            for (int step = kFinalFrom; step < kSteps; step++)
            {
                const Race r = MakeRace(seed, kFinale, step, lane, s.at[step][lane].stop, 50, 90000);
                MUST(s.at[step][lane].stop == Stop::Final && r.target == 1 && r.cars == 2 && r.limit == Limit::None && r.twist == Twist::None, "a finalist's race");
                MUST(FinalTheme(seed, step, lane) != FinalTheme(seed, step, (lane + 1) % kLanes), "two finalists of a kind");
            }
        }
        for (int stage = 0; stage <= kFinale; stage++)
        {
            MUST(stage < 1 || MakeLot(seed % 200, stage, 1, 0, models, 0, false).size() == kLotCars, "stage %d: a short lot", stage);
            const Race t = MakeRace(seed, stage, 1, 1, Stop::Race, 50, 5000);
            MUST(t.twist != Twist::StartLast || (t.start == t.cars && t.cars <= 8), "last of %d from %d", t.cars, t.start);
            twists[int(t.twist)]++;
        }
    }
    printf("%zu cars; a stage's typical car:", models.size());
    for (int i = 0; i <= kFinale; i++)
        printf(" %d", Typical(models, i));
    printf("\n%-10s %6s %6s %6s %6s %7s   runs that end in each stage\n", "skill", "won", "races", "deaths", "hours", "money");
    for (double skill : { 0.5, 1.0, 1.5, 2.0, 2.5, 3.0 })
    {
        double won = 0, champions = 0, cars = 0, races = 0, deaths = 0, minutes = 0, money = 0;
        int end[kStages + 1] = {};
        for (uint32_t seed = 1; seed <= uint32_t(runs); seed++)
        {
            const Result r = Play(seed, skill, models);
            end[r.stage]++;
            champions += r.champion, cars += r.cars, won += r.won, races += r.races, deaths += r.deaths, minutes += r.minutes, money += r.money;
        }
        printf("%-10.1f %5.1f%% %6.1f %6.1f %6.1f %7.0f  ", skill, won * 100 / runs, races / runs, deaths / runs, minutes / runs / 60, money / runs);
        for (int i = 0; i < kStages; i++)
            printf(" %4.1f%%", end[i] * 100.0 / runs);
        printf("   finale with %.1f cars, won by %.0f%%\n", cars / std::max(won, 1.0), champions * 100 / std::max(won, 1.0));
    }
    printf("stops:");
    for (int i = 1; i <= int(Stop::Swap); i++)
        printf(" %d", stops[i]);
    printf("\ntwists (none first):");
    for (int n : twists)
        printf(" %d", n);
    printf("\nluck (none first):");
    for (int n : lucks)
        printf(" %d", n);
    printf("\n%d broken rules\n", g_bad);
    return g_bad != 0;
}
