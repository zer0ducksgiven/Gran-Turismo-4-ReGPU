#include "hal/run_play.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <random>

#include "hal/car_facts.h"
#include "hal/challenge.h"
#include "game/include/rygar_weather.h"
#include "game/include/run_rules.h"
#include "hal/course_photos.h"
#include "hal/game_abi.h"
#include "hal/ini_text.h"
#include "hal/low_memory.h"
#include "hal/mod_events.h"
#include "hal/run_art.h"
#include "hal/run_core.h"
#include "hal/vspec.h"
#include "hal/vspec_synth_cars.h"
#include "host/log.h"
#include "host/settings.h"

extern "C" const char* GT4_GAME_ABI gt4_vspec_label_name(const char* label); // src/game/runtime/vspec_car.c
extern "C" int GT4_GAME_ABI gt4_vspec_car_price(const char* label);

namespace
{
using namespace run;
using hal::RunGet;
using hal::RunPut;
constexpr const char* kSeries = "am_zzrunx";
constexpr const char* kBase = "am_sunday_0001";
// The bosses, by theme. Their names are for the port's owner to give
static_assert(RUN_RULE_WORN_TYRES == int(Twist::WornTyres) && RUN_RULE_HEAD_START == int(Twist::HeadStart) && RUN_RULE_BONNET == int(Twist::BonnetView));
constexpr const char* kBosses[kStages] = { "Kei cars", "Hot hatches", "Drift", "Rally", "Muscle", "Classics", "Night racer", "Endurance" };

// tests: GT4_RUN_FORCE="stop=9,cars=16,sky=2,hour=5,luck=3,twist=6,stage=8,money=90000,best=8" (the numbers of run_core.h); -1: as it falls
int Forced(const char* what)
{
    static const std::string all = getenv("GT4_RUN_FORCE") ? std::string(",") + getenv("GT4_RUN_FORCE") : "";
    const size_t at = all.find(std::string(",") + what + "=");
    return at == std::string::npos ? -1 : atoi(&all[at + strlen(what) + 2]);
}
int Num(const std::string& key) { return atoi(RunGet(key).c_str()); }
void Put(const std::string& key, int n) { RunPut(key, std::to_string(n)); }
std::vector<std::string> Split(const std::string& s)
{
    std::vector<std::string> v(1);
    for (const char c : s)
        if (c == '|')
            v.emplace_back();
        else
            v.back() += c;
    return v;
}
std::string Money(int n)
{
    std::string s = std::to_string(std::abs(n));
    for (int i = int(s.size()) - 3; i > 0; i -= 3)
        s.insert(size_t(i), ",");
    return (n < 0 ? "-" : "") + s + " Cr.";
}

// ---- the disc's cars and courses
const std::vector<Model>& Models()
{
    static const std::vector<Model> all = [] {
        std::vector<Model> v;
        const auto& facts = hal::AllCarFacts();
        for (const SynthCar& c : kSynthCars)
        {
            const auto f = facts.find(c.car);
            if (c.race || !c.ps || f == facts.end())
                continue;
            Model m;
            m.label = c.car, m.hp = int(std::lround(c.ps * 0.98632)), m.kg = c.kg, m.year = f->second.year, m.drive = f->second.drive;
            const int country = f->second.country; // GENERIC_CAR's: 2 Japan, 3 USA, 4 to 7 Europe's
            m.country = country == 2 ? 1 : country == 3 ? 3 : country >= 4 && country <= 7 ? 2 : 0;
            m.price = gt4_vspec_car_price(hal::GameString(c.car));
            if (m.price > 0 && *gt4_vspec_label_name(hal::GameString(c.car)))
                v.push_back(m);
        }
        Log("run: %zu cars to meet", v.size());
        return v;
    }();
    return all;
}
int ModelOf(const std::string& label)
{
    const auto& all = Models();
    for (int i = 0; i < int(all.size()); i++)
        if (all[i].label == label)
            return i;
    return -1;
}
std::string CarName(const std::string& label) { return gt4_vspec_label_name(hal::GameString(label.c_str())); }
std::vector<const SynthCourse*> Courses(int stage) // circuits a lap of which fits a race
{
    std::vector<const SynthCourse*> v;
    for (const SynthCourse& c : kSynthCourses)
        if (const uint32_t m = hal::VspecLapMetres(c.course); c.grid >= 6 && !c.tire && strcmp(c.course, "testcourse") && m && m < uint32_t(6000 + stage * 1500))
            v.push_back(&c);
    return v;
}

// ---- the garage: a car by its place in the game's own. A lost one leaves it when the map is next up, and is remembered as lost.N
struct Own
{
    int at = 0, hp = 0, kg = 0, km = 0, wins = 0, parts = 0;
    bool alive = false, traded = false; // traded: gone, but not lost
    bool spent = false;                 // it has won a race of the finale
    int paint = 0;                      // what its colour was drawn from
    std::string label, name;
};
// The word before a car's name: what it has been through
std::string WordFor(int km, int wins, int parts)
{
    if (wins >= 8)
        return "Legendary";
    if (wins >= 4)
        return "Proven";
    if (parts >= 3)
        return "Tuned";
    return km < 15000 ? "Pristine" : km < 45000 ? "Tidy" : km < 90000 ? "" : km < 130000 ? "Tired" : km < 180000 ? "Worn" : "Rusty";
}
std::vector<Own> Garage(bool all = false)
{
    std::vector<Own> v;
    for (int i = 0; i < Num("cars"); i++)
    {
        const std::vector<std::string> f = Split(RunGet("car." + std::to_string(i)));
        if (f.size() < 6 || (!all && f[4] != "1"))
            continue;
        Own o;
        o.at = i, o.label = f[0], o.hp = atoi(f[1].c_str()), o.kg = atoi(f[2].c_str()), o.km = atoi(f[3].c_str()), o.alive = f[4] == "1", o.traded = f[4] == "2", o.wins = atoi(f[5].c_str());
        o.parts = f.size() > 6 ? atoi(f[6].c_str()) : 0;
        o.spent = f.size() > 7 && f[7] == "1", o.paint = f.size() > 8 ? atoi(f[8].c_str()) : 0;
        const std::string word = o.spent ? "Spent" : WordFor(o.km, o.wins, o.parts);
        o.name = (word.empty() ? "" : word + " ") + CarName(o.label);
        v.push_back(o);
    }
    return v;
}
void Keep(const Own& o)
{
    RunPut("car." + std::to_string(o.at),
        o.label + "|" + std::to_string(o.hp) + "|" + std::to_string(o.kg) + "|" + std::to_string(o.km) + "|" + (o.alive ? "1" : o.traded ? "2" : "0") + "|" + std::to_string(o.wins) + "|" + std::to_string(o.parts) + "|" + (o.spent ? "1" : "") + "|" + std::to_string(o.paint));
}
int LostCars()
{
    int n = Num("gone");
    for (const Own& o : Garage(true))
        n += !o.alive && !o.traded;
    return n;
}
bool Current(Own& o)
{
    for (const Own& g : Garage())
        if (g.at == Num("riding"))
            return o = g, true;
    return false;
}

// ---- where the run is
uint32_t Seed() { return uint32_t(strtoul(RunGet("seed").c_str(), nullptr, 10)); }
int StageNow() { return std::min(Num("stage"), kFinale); }
bool Finale() { return StageNow() == kFinale; }
int Step() { return Num("step"); } // the step to be chosen; kSteps: the boss
int Lane() { return Num("lane"); } // where the one before it was made
Stage MapNow()
{
    Stage s = MakeStage(Seed(), StageNow());
    if (const int f = Forced("stop"); f > 0 && !Finale())
        for (int step = Forced("stage") > 0 ? 0 : 1; step < kSteps; step++)
            s.at[size_t(step)][1].stop = Stop(f);
    return s;
}
int TypicalNow() { return Typical(Models(), StageNow()); }
bool DarkCourse(const char* c) { return strstr(c, "route5") || strstr(c, "hongkong"); } // (painted as a night)
Race RolledAt(int step, int lane)
{
    const int stage = StageNow(), courses = int(Courses(stage).size()), typical = Typical(Models(), stage);
    if (step >= kSteps)
        return MakeBoss(Seed(), stage, courses, typical);
    return MakeRace(Seed(), stage, step, lane, MapNow().at[size_t(step)][size_t(lane)].stop, courses, typical);
}
Race RaceAt(int step, int lane)
{
    Race r = RolledAt(step, lane);
    if (step == Step()) // what the way here brought for the next race
    {
        const std::string next = RunGet("next");
        r.pay = next == "crowd" ? r.pay * 3 / 2 / 100 * 100 : next == "quiet" ? r.pay * 3 / 4 / 100 * 100 : r.pay;
        r.rival += next == "colds" ? -6 : next == "practice" ? 3 : 0;
        if (next == "rain")
            r.sky = Sky::Rain;
    }
    if (const int f = Forced("cars"); f > 0 && r.cars > 2)
        r.cars = f, r.target = std::max(3, (f + 2) / 3), r.start = std::min(f, r.target + 2);
    if (const int f = Forced("twist"); f >= 0 && step < kSteps)
        r.twist = Twist(f), r.start = r.twist == Twist::StartLast ? r.cars : r.start;
    if (Own o; Finale() && Current(o) && o.spent) // (it races again when there is no other left, and is tired)
        r.rival += 6;
    if (const int f = Forced("sky"); f >= 0)
        r.sky = Sky(f);
    if (const int f = Forced("hour"); f >= 0)
        r.hour = Hour(f);
    if (OldRenderer()) // (it can't draw them)
        r.sky = Sky::Own, r.hour = Hour::Own;
    if (const auto courses = Courses(StageNow()); !courses.empty() && DarkCourse(courses[size_t(r.course) % courses.size()]->course))
        r.hour = r.sky == Sky::Own ? Hour::Own : Hour::Night;
    r.rival -= r.sky == Sky::Snow || r.sky == Sky::Storm ? 10 : r.sky == Sky::Rain ? 4 : 0; // (the computer's drivers don't mind a wet road as people do)
    if (r.sky == Sky::Storm && r.cars > 2) // (there is little overtaking in one)
        r.start = std::max(2, r.target);
    return r;
}
bool Open(int step, int lane) // the next step's stop can be chosen
{
    if (step != Step() || RunGet("view") != "map")
        return false;
    return step >= kSteps || !step || MapNow().at[size_t(step - 1)][size_t(Lane())].ways >> lane & 1;
}
const char* StopName(Stop s)
{
    constexpr const char* names[] = { "", "Race", "Elite race", "Used cars", "Mechanic", "Scrapyard", "Something by the road", "The sale", "Pink slips", "Full grid", "The funfair", "Two crates", "Swap meet", "Finalist" };
    return names[int(s)];
}
const char* LimitName(Limit l)
{
    constexpr const char* names[] = { "Any car", "Front-wheel drive only", "Rear-wheel drive only", "Four-wheel drive only", "Japanese cars only", "European cars only",
        "American cars only", "Cars from before 1990", "Under 1,000 kg" };
    return names[int(l)];
}
std::string Target(const Race& r) { return r.target == 0 ? "Beat the boss" : r.target == 1 ? "Win" : "Finish in the top " + std::to_string(r.target); }

// ---- the race under way
std::map<std::string, uint32_t> g_courses, g_enemies;
uint32_t g_key = 0;
std::vector<uint8_t> g_wear; // the row of a race of the disc's that wears tyres: @0x4F that it does, @0x6B to @0x73 how
Stop KindOf(int step, int lane) { return step >= kSteps ? Stop::Race : MapNow().at[size_t(step)][size_t(lane)].stop; }
bool Spare(const Own& o) // there is another car that has not had its race of the finale
{
    for (const Own& g : Garage())
        if (g.at != o.at && !g.spent)
            return true;
    return false;
}
const char* TwistName(Twist t)
{
    constexpr const char* names[int(Twist::Count)] = { "", "", "", "Worn tyres", "Tyres that wear fast", "You start last", "Ballast: a tenth more weight", "Driving aids off", "No instruments",
        "Manual gearbox", "The others get a head start", "View from the car only", "Double or nothing: 2 cars at stake", "" };
    return names[int(t)];
}
struct Live
{
    const SynthCourse* course = nullptr;
    int laps = 1, cars = 6, start = 5, sky = 0, hour = 0, pace = 90, throttle = 100, wear = 0;
    Twist twist = Twist::None;
    std::vector<uint32_t> pool;
} g_race;
std::mutex g_raceLock; // (the game's own reads of the race come from another thread than the page's)

int LapsNow(const Race& r, const SynthCourse& c)
{
    Own o;
    return Laps(r, Current(o) ? o.hp : kCap[StageNow()], int(hal::VspecLapMetres(c.course)));
}
std::string Refused(const Own& o, const Race& r)
{
    const int m = ModelOf(o.label);
    if (o.spent && Spare(o))
        return "It has had its race.";
    return m < 0 || !Fits(Models()[size_t(m)], r.limit) ? std::string(LimitName(r.limit)) + "." : "";
}
bool Themed(const Model& m, int boss)
{
    switch (boss)
    {
    case 0: return m.kg < 850 && m.country == 1;
    case 1: return m.drive == 1;
    case 2: return m.country == 1 && !m.drive;
    case 3: return m.drive == 2;
    case 4: return m.country == 3;
    case 5: return m.year < 1980;
    default: return true;
    }
}
// Who may race against a car: by how fast they are on a straight, the strongest as the race says, the rest slower. The disc has few
// cars as slow as a junker, so where it runs out the next ones up come, held back on the throttle (most: by how much they are too fast).
// None has more power than its stage allows, whatever the player has made of the car
struct Near { double off, ahead; uint32_t enemy; const char* car; };
std::vector<Near> Rivals(const Own& o, const Race& r, bool boss, double& most)
{
    const bool duel = !boss && KindOf(Step(), Num("pick")) == Stop::Duel, final = !boss && KindOf(Step(), Num("pick")) == Stop::Final, one = duel || boss || final;
    const int power = RivalPower(o.hp, o.parts, StageNow(), r.rival), theme = boss ? MapNow().boss : final ? FinalTheme(Seed(), Step(), Num("pick")) : -1, cap = kCap[StageNow()];
    // on a wet road driven wheels count for more than power: a rear-wheel drive car is no match for a four-wheel drive one of its own power,
    // so those with a better drive than the player's come after the others, on snow well after
    const auto grip = [](const std::string& label) { const int m = ModelOf(label), d = m < 0 ? 1 : Models()[size_t(m)].drive; return d == 2 ? 2 : d == 1 ? 1 : 0; };
    const double slip = r.sky == Sky::Snow ? 0.6 : r.sky == Sky::Rain || r.sky == Sky::Storm ? 0.12 : 0;
    const int mine = slip > 0 ? grip(o.label) : 2;
    std::vector<Near> close;
    for (int pass = 0; pass < 2 && close.empty(); pass++) // (a boss with no car of its theme near takes any)
    {
        for (const SynthCar& c : kSynthCars)
        {
            const auto e = *c.tarmac ? g_enemies.find(c.tarmac) : g_enemies.end();
            if (e == g_enemies.end() || c.race || c.ps < 40 || c.ps * 0.98632 > cap + 1) // (a Midget II or a 2CV is slower still than its power says)
                continue;
            const int m = one && !pass ? ModelOf(c.car) : 0;
            if (one && !pass && (m < 0 || !Themed(Models()[size_t(m)], theme)))
                continue;
            // ahead: how much faster than the strongest may be. One that is slower by up to an eighth is as good as any; a faster one is
            // taken when there are not enough of those
            const double ahead = Ahead(c.ps * 0.98632, c.kg, power, o.kg);
            double off = one ? std::fabs(ahead - (boss ? 0.01 : final ? 0.0 : -0.01)) : ahead > 0 ? 1 + ahead : ahead < -0.13 ? 2 - ahead : 0; // (one alone: the nearest)
            if (grip(c.car) > mine)
                off += !one && off < 1 ? 1 + slip : slip;
            if (!(boss || final) || pass || std::fabs(ahead) < 0.12)
                close.push_back({ off, ahead, e->second, c.car });
        }
        std::stable_sort(close.begin(), close.end(), [](const Near& a, const Near& b) { return a.off < b.off; });
        size_t fair = 0;
        while (fair < close.size() && close[fair].off < 1 && !one)
            fair++;
        if (duel && !close.empty()) // one of the eight nearest: it is the car to be won
        {
            const size_t k = size_t(Dice(Seed(), StageNow(), Step(), Num("pick"), 0x61).Below(int(std::min<size_t>(close.size(), 8))));
            std::swap(close[0], close[k]);
        }
        close.resize(std::min(close.size(), one ? size_t(1) : std::max(size_t(r.cars - 1), fair)));
    }
    most = 0;
    for (const Near& n : close)
        most = std::max(most, n.ahead);
    return close;
}
std::string DuelCar(int lane) // the car that is at stake against the player's at this stop
{
    static std::string key, car;
    Own o;
    if (!Current(o))
        return "";
    const std::string now = RunGet("seed") + "|" + RunGet("stage") + "|" + RunGet("step") + "|" + std::to_string(lane) + "|" + o.label + "|" + std::to_string(o.hp) + "|" + std::to_string(o.kg) + "|" + RunGet("next");
    if (key != now)
    {
        const std::string pick = RunGet("pick");
        Put("pick", lane);
        double most;
        const std::vector<Near> v = Rivals(o, RaceAt(Step(), lane), false, most);
        RunPut("pick", pick);
        key = now, car = v.empty() ? "" : v[0].car;
    }
    return car;
}
std::string Launch(const Own& o, const Race& r, bool boss)
{
    const auto courses = Courses(StageNow());
    if (courses.empty())
        return "No courses";
    Live live;
    live.course = courses[size_t(r.course) % courses.size()];
    live.laps = LapsNow(r, *live.course);
    live.cars = r.cars, live.start = r.start;
    if (r.sky != Sky::Own || r.hour != Hour::Own)
    {
        constexpr int skies[] = { RW_SKY_CLEAR, RW_SKY_CLOUDS, RW_SKY_RAIN, RW_SKY_STORM, RW_SKY_SNOW, RW_SKY_FOG };
        constexpr int hours[] = { RW_TIME_NOON, RW_TIME_DAWN, RW_TIME_MORNING, RW_TIME_NOON, RW_TIME_DUSK, RW_TIME_NIGHT };
        live.sky = skies[int(r.sky)], live.hour = hours[int(r.hour)];
    }
    live.pace = std::min(100, 80 + 5 * StageNow() / 2 + (r.target >= 3 && (StageNow() || Step()) ? 2 : 0)); // (85 is GT4's Sunday Cup, 100 its hardest races)
    live.twist = r.twist;
    live.wear = int(r.minutes * 60 * (5 + o.hp / 250.0)); // (driven gently, 57 HP wears a tyre by 4 a second in the dry and 499 HP by 5 in the rain)
    double most;
    const std::vector<Near> close = Rivals(o, r, boss, most);
    if (close.size() < size_t(live.cars - 1))
        return "Not enough rivals";
    for (const Near& n : close)
        live.pool.push_back(n.enemy);
    live.throttle = std::clamp(int(100 - 260 * most), 60, 100); // (a straight takes about the cube root of the power)
    if (!boss && KindOf(Step(), Num("pick")) == Stop::Duel)
        RunPut("stake", close[0].car);
    Log("run: %zu rivals to choose from, %s and such, %.1f%% too fast, throttle %d%%", close.size(), close[0].car, most * 100, live.throttle);
    Dice d(Seed(), StageNow(), Step(), Num("tries"), 0x60);
    for (size_t i = live.pool.size() - 1; i > 0; i--)
        std::swap(live.pool[i], live.pool[size_t(d.Below(int(i) + 1))]);
    Log("run: %s x%d, %d cars from place %d, sky %d hour %d, rivals of about %d HP for %s (%d HP, %d kg)", live.course->course, live.laps, live.cars, live.start, live.sky, live.hour,
        RivalPower(o.hp, o.parts, StageNow(), r.rival), o.label.c_str(), o.hp, o.kg);
    std::lock_guard guard(g_raceLock);
    g_race = std::move(live);
    return "";
}

// ---- what every run leaves behind: memorial.ini in the run's folder, with the records and the cars that were lost
std::map<std::string, std::string> g_kept;
bool Remember()
{
    g_kept.clear();
    for (const hal::IniSection& s : hal::IniParse(hal::IniRead(hal::RunFolder() / "memorial.ini")))
        for (const auto& [k, v] : s.keys)
            g_kept[k] = v;
    return !g_kept.empty();
}
int Record(const std::string& key) { const auto at = g_kept.find(key); return at == g_kept.end() ? 0 : atoi(at->second.c_str()); }
void Write()
{
    std::string text = "; What the runs leave behind: the records, and the cars that were lost.\r\n[memorial]\r\n";
    for (const auto& [k, v] : g_kept)
        text += k + "=" + v + "\r\n";
    if (!hal::IniWrite(hal::RunFolder() / "memorial.ini", text, CREATE_ALWAYS))
        Log("run: memorial.ini was not written (error %lu)", GetLastError());
}
void Record(const std::string& key, int n) { g_kept[key] = std::to_string(n), Write(); }
constexpr int kGraves = 24;
// label | paint | km | wins | course, if that is known | stage
void Bury(const Own& o, const char* course)
{
    const int at = Record("cars");
    g_kept["car." + std::to_string(at)] = o.label + "|" + std::to_string(o.paint) + "|" + std::to_string(o.km) + "|" + std::to_string(o.wins) + "|" + std::string(course) + "|" + std::to_string(StageNow());
    g_kept.erase("car." + std::to_string(at - kGraves));
    Record("cars", at + 1);
}
void Exhume(const std::string& label) // the last one was found again
{
    const int at = Record("cars") - 1;
    const auto car = g_kept.find("car." + std::to_string(at));
    if (car == g_kept.end() || Split(car->second)[0] != label)
        return;
    g_kept.erase(car), Record("cars", at);
}
std::vector<std::vector<std::string>> Dead() // the last one first
{
    std::vector<std::vector<std::string>> v;
    for (int i = Record("cars") - 1; i >= 0 && v.size() < size_t(kGraves); i--)
        if (const auto at = g_kept.find("car." + std::to_string(i)); at != g_kept.end())
            if (std::vector<std::string> f = Split(at->second); f.size() > 5 && ModelOf(f[0]) >= 0)
                v.push_back(std::move(f));
    return v;
}
std::string Records()
{
    const int runs = Record("runs"), won = Record("won"), champion = Record("champion"), best = Record("best");
    return "Runs: " + std::to_string(runs) + "     Races won: " + std::to_string(won) + "     " + (champion ? "Champion: " + std::to_string(champion) + (champion == 1 ? " time" : " times") : best >= kFinale ? "Best: the finale" : "Best: stage " + std::to_string(best + 1));
}
constexpr struct { const char *title, *what; } kBarns[int(Barn::Count)] = { { "", "" }, { "The small barn", "a little kei car" }, { "The old barn", "a classic" }, { "The barn on the hill", "a car with four-wheel drive" }, { "The empty barn", "a car and nothing else" } };

// ---- parts: what a win or a mechanic offers. The page asks the game which of them fit
struct PartKind
{
    int kind, stage;
    const char* name;
    int price, from = 0; // the run's stage it is found from
};
constexpr PartKind kParts[] = { { 13, 1, "NA tune 1", 3000 }, { 13, 2, "NA tune 2", 8000 }, { 13, 3, "NA tune 3", 16000, 4 }, { 14, 1, "Turbo 1", 4000 }, { 14, 2, "Turbo 2", 9000 }, { 14, 3, "Turbo 3", 17000, 4 },
    { 28, 1, "Supercharger", 6000 }, { 18, 1, "Racing chip", 1000 }, { 19, 1, "Intercooler", 1200 }, { 19, 2, "Racing intercooler", 3000, 2 }, { 20, 1, "Sports exhaust", 800 }, { 20, 2, "Semi-racing exhaust", 2500 },
    { 20, 3, "Racing exhaust", 5000, 3 }, { 15, 1, "Port polish", 1200 }, { 16, 1, "Engine balancing", 1800 }, { 17, 1, "Bigger displacement", 6000, 3 }, { 8, 1, "Weight cut 1", 1500 }, { 8, 2, "Weight cut 2", 4000 },
    { 8, 3, "Weight cut 3", 8000, 4 }, { 3, 1, "Sports suspension", 1200 }, { 3, 2, "Semi-racing suspension", 2800 }, { 3, 3, "Racing suspension", 5500, 3 }, { 1, 1, "Racing brakes", 1600 }, { 24, 1, "1-way diff", 1500 },
    { 22, 1, "Sports flywheel", 500 }, { 22, 2, "Semi-racing flywheel", 1100, 2 }, { 22, 3, "Racing flywheel", 2000, 4 }, { 21, 1, "Sports clutch", 500 }, { 21, 2, "Twin-plate clutch", 1200, 2 }, { 21, 3, "Triple-plate clutch", 2200, 4 },
    { 25, 3, "Sports tyres, hard", 1800 }, { 25, 4, "Sports tyres, medium", 3500 }, { 25, 5, "Sports tyres, soft", 6500, 2 }, { 25, 6, "Racing tyres, super hard", 11000, 2 }, { 25, 7, "Racing tyres, hard", 15000, 4 },
    { 25, 8, "Racing tyres, medium", 20000, 6 } };
constexpr int kTyres = 25; // the front pair: the shop's own script fits the rear one with it (grades: 0-2 road, 3-5 sports, 6-10 racing, 11 dirt, 12 snow)
bool Blown(int kind) { return kind == 13 || kind == 14 || kind == 28; } // one of these at a time: fitting another takes it off
bool Strong(int kind) { return Blown(kind) || (kind >= 15 && kind <= 20); } // for its power
struct Offer
{
    int kind, stage, hp, kg;
};
std::vector<Offer> g_offers;
bool g_chosen = false; // they are the three to choose from, not all that would do
// Whether a part makes the car better: more power, less weight, or a grade above the one that is on it. Never one that takes a turbo off
bool Better(const Offer& o, int fitted, int hp, int kg, bool turbo, bool blower)
{
    if (o.kind == kTyres && fitted > 10) // (dirt and snow tyres: no grade of these)
        fitted = 0;
    if (o.stage <= fitted || hp <= 0 || kg <= 0 || o.hp < hp)
        return false;
    if (o.kind == 13 && (turbo || blower))
        return false;
    if ((o.kind == 28 && turbo) || (o.kind == 14 && blower))
        return false;
    if (Strong(o.kind))
        return o.hp > hp;
    return o.kind != 8 || o.kg < kg;
}
void Choose() // three of them, one of each kind, and one for its power if there is any
{
    if (g_chosen)
        return;
    g_chosen = true;
    std::vector<Offer> to;
    const auto take = [&](bool strong) {
        for (const Offer& o : g_offers)
            if (to.size() < 3 && (!strong || Strong(o.kind)) && std::none_of(to.begin(), to.end(), [&](const Offer& t) { return t.kind == o.kind || (Blown(t.kind) && Blown(o.kind)); }))
            {
                to.push_back(o);
                if (strong)
                    return;
            }
    };
    take(true), take(false);
    g_offers = to;
}
std::vector<int> Candidates() // kParts in the order drawn for this place
{
    std::vector<int> v;
    for (int i = 0; i < int(std::size(kParts)); i++)
        if (kParts[i].from <= StageNow() && kParts[i].kind != kTyres)
            v.push_back(i);
    Dice d(Seed(), StageNow(), Step(), Lane(), 0x70 + Num("tries") % 16);
    for (size_t i = v.size() - 1; i > 0; i--)
        std::swap(v[i], v[size_t(d.Below(int(i) + 1))]);
    // Tyres go to the front of the row, where they are sure to be offered if they are better than the car's: sports ones often, and
    // more so for a car with the power to need them; racing ones hardly ever, and not in the first two stages
    Own o;
    const int stage = StageNow(), roll = d.Below(100), racing = stage < 2 ? 0 : stage < 5 ? 4 : 8, sports = racing + (Current(o) && o.hp >= 120 ? 60 : 38);
    const int grade = roll < racing ? 6 + d.Below(3) : 3 + (d.Below(100) < 30 + 5 * stage) + (d.Below(100) < 5 * stage);
    if (roll < sports)
        for (int g = roll < racing ? 8 : 5; g >= grade; g--) // (the grade drawn before the ones above it; those below never)
            for (int i = 0; i < int(std::size(kParts)); i++)
                if (kParts[i].kind == kTyres && kParts[i].stage == g && kParts[i].from <= stage)
                    v.insert(v.begin(), i);
    return v;
}
const PartKind* PartOf(int kind, int stage)
{
    for (const PartKind& p : kParts)
        if (p.kind == kind && p.stage == stage)
            return &p;
    return nullptr;
}

// ---- the mystery stops
struct Story
{
    const char *scene, *title, *text1, *text2, *yes, *no;
};
constexpr Story kStories[] = {
    { "barn", "The barn", "A barn door stands ajar, and there is something under the dust.", "The farmer wants 1,000 Cr. to let you look closer.", "Pay and look", "Drive on" },
    { "police", "Pulled over", "A policeman waves you down.", "You were going rather fast. The fine is 800 Cr.", "Pay the fine", "Argue" },
    { "coin", "Heads or tails", "A man in a very good suit steps out in front of you.", "He bets you 1,500 Cr. on the toss of a coin.", "Take the bet", "Walk away" },
    { "insurance", "The last policy", "An insurance man has one policy left, for 2,500 Cr.", "It saves one car from one lost race.", "Buy it", "No, thanks" },
    { "friend", "The mechanic's bet", "A mechanic has a part under a cloth. It may be just right, or junk.", "He wants $ for it, as it is.", "Take the chance", "No, thanks" },
    { "collector", "The collector", "A collector has fallen in love with your *.", "He offers you $ for it, far more than it is worth.", "Sell it", "Keep it" },
    { "scrap", "A familiar shape", "Someone has pulled your old * out of a ditch and mended it.", "You can have it back for $", "Buy it back", "Leave it" },
    { "wallet", "Lost property", "There is a wallet lying by the road.", "It has 1,200 Cr. in it.", "Keep it", "Hand it in" },
};
enum { kBarnStory, kPolice, kCoin, kPolicy, kBetPart, kCollector, kFound, kWallet };
Car Lost1() // the car that was lost last
{
    const std::vector<std::string> f = Split(RunGet("lost." + std::to_string(Num("gone") - 1)));
    Car c;
    if (f.size() > 3)
        c.model = ModelOf(f[0]), c.km = atoi(f[3].c_str());
    if (c.model >= 0)
        c.hp = Models()[size_t(c.model)].hp, c.price = UsedPrice(Models()[size_t(c.model)], c.km);
    return c;
}
bool CanBe(int story)
{
    Own o;
    return story == kCollector ? Current(o) && ModelOf(o.label) >= 0 && Garage().size() > 1 : story == kFound ? Lost1().model >= 0 && Garage().size() < size_t(kGarage) : story != kPolicy || !Num("insured");
}
int StoryAt() // what the road has: another one at each step of a stage
{
    int at = Dice(Seed(), StageNow(), 0, 0, 0xA0).Below(int(std::size(kStories))) + Step();
    while (!CanBe(at % int(std::size(kStories))))
        at++;
    return at % int(std::size(kStories));
}
int StorySum(int story)
{
    Own o;
    const auto hundreds = [](int n) { return std::max(300, n / 100 * 100); };
    switch (story)
    {
    case kBarnStory: return 1000;
    case kPolice: return 800;
    case kCoin: return 1500;
    case kPolicy: return 2500;
    case kBetPart: return hundreds(TypicalNow() * 8 / 100);
    case kCollector: return Current(o) && ModelOf(o.label) >= 0 ? hundreds(UsedPrice(Models()[size_t(ModelOf(o.label))], o.km) * 3 / 2) : 0;
    case kFound: return hundreds(Lost1().price / 2);
    default: return 0;
    }
}

void News(const std::string& scene, const std::string& title, const std::string& a, const std::string& b = "")
{
    RunPut("view", "news"), RunPut("scene", scene), RunPut("news1", title), RunPut("news2", a), RunPut("news3", b);
}
void Pay(int n) { Put("money", std::max(0, Num("money") + n)); }
// A car to be had: what it is, and what it is worth to who won't take it (0: it can't be turned down)
void Gift(const Car& c, const std::string& scene, const std::string& title, const std::string& text, int cash)
{
    if (c.model < 0)
        return RunPut("after", "");
    const std::string label = Models()[size_t(c.model)].label;
    const bool full = Garage().size() >= size_t(kGarage);
    RunPut("gift", full ? "" : label + "|" + std::to_string(c.km)), Put("cash", cash);
    News(scene, title, text, full ? "Your garage is full, but they pay " + Money(cash) + " instead." : CarName(label) + ", " + std::to_string(c.hp) + " HP");
    RunPut("view", "gift");
}
std::string LuckKey(Luck l)
{
    return l == Luck::Crowd ? "crowd" : l == Luck::NoCrowd ? "quiet" : l == Luck::Colds ? "colds" : l == Luck::Practice ? "practice" : l == Luck::Clouds ? "rain" : l == Luck::Bet ? "bet" : "";
}
void Roll() // something may happen on the way to the next stop
{
    if (Finale())
        return;
    const int from = Step() ? Lane() : 0;
    Luck l = MakeLuck(Seed(), StageNow(), Step(), from, Luck(Num("luck")), !RunGet("next").empty(), Num("insured"));
    if (const int f = Forced("luck"); f >= 0)
        l = Luck(f);
    if (l == Luck::Clouds && OldRenderer())
        l = Luck::None;
    if (l == Luck::None)
        return;
    Put("luck", int(l)), RunPut("view", "luck");
    Log("run: on the way: %d", int(l));
}
void Next() // the stop is done with
{
    RunPut("path", RunGet("path") + char('0' + Lane()));
    if (Step() >= kSteps)
    {
        RunPut("path", "");
        Put("stage", Num("stage") + 1), Put("step", 0), Put("lane", 0);
        const int best = Record("best"), now = Num("stage");
        Record("best", std::max(best, now));
        if (now > kFinale)
            return Record("champion", Record("champion") + 1), RunPut("fresh", best < now ? "1" : ""), RunPut("view", "won");
        RunPut("view", "map");
        for (int b = 1; b < int(Barn::Count); b++)
            if (BarnFrom(Barn(b)) > best && BarnFrom(Barn(b)) <= now)
                return News("barn", "Another barn", std::string("You have come far enough to know where there is ") + kBarns[b].what + ".", "A new run can start with it."), RunPut("then", now == kFinale ? "finale" : "stay");
        if (now == kFinale)
            return RunPut("view", "finale");
    }
    else
        Put("step", Step() + 1);
    RunPut("view", "map");
    Roll();
}
void Resume(); // of the same stop, after a car that was got there
void Done() // with a car or a part that was given: at a stop, or on the way to one
{
    const bool way = RunGet("after") == "map";
    RunPut("after", "");
    way ? RunPut("view", "map") : Next();
}
// What the luck that is due says. yes and no: the buttons
struct PopUp
{
    std::string scene, title, text1, text2, yes, no;
};
PopUp LuckPop()
{
    const Luck l = Luck(Num("luck"));
    const std::string sum = Money(LuckMoney(l, TypicalNow()));
    switch (l)
    {
    case Luck::Sponsor: return { "shop", "A sponsor!", "A tyre shop wants its sticker on your car.", "It pays you " + sum, "Stick it on", "" };
    case Luck::Friend: return { "friend", "An old friend", "A friend has cleared out the workshop, and there are parts to spare.", "Take one for the car you drive.", "See the parts", "" };
    case Luck::Raffle: return { "raffle", "The winning ticket", "Do you remember that raffle at the petrol station?", "You have won first prize!", "See the prize", "" };
    case Luck::Crowd: return { "crowd", "Word gets round", "People talk about you, and a crowd is coming to your next race.", "It pays half as much again.", "Good", "" };
    case Luck::Letter: return { "insurance", "Small print", "An old insurance policy of yours turns out to be good still.", "It saves one car from one lost race.", "Good", "" };
    case Luck::Colds: return { "crowd", "The morning after", "The other drivers were out late last night.", "They will be slower in your next race.", "Good", "" };
    case Luck::Flat: return { "flat", "A flat tyre", "There was a nail in the road.", "A new tyre costs you " + sum, "Pay", "" };
    case Luck::Ticket: return { "police", "A parking ticket", "You were only gone for five minutes.", "It costs you " + sum, "Pay", "" };
    case Luck::Stone: return { "flat", "A cracked windscreen", "A lorry in front of you throws up a stone.", "New glass costs you " + sum, "Pay", "" };
    case Luck::NoCrowd: return { "empty", "Football on the television", "Nobody is coming to your next race.", "It pays a quarter less.", "Never mind", "" };
    case Luck::Clouds: return { "storm", "Dark clouds", "The radio says rain for the rest of the day.", "Your next race will be a wet one.", "Drive on", "" };
    case Luck::Practice: return { "crowd", "Early risers", "The other drivers have been out practising since dawn.", "They will be a little faster in your next race.", "We'll see", "" };
    case Luck::Bet: return { "coin", "A loud man", "He says you will never win your next race, and he has " + sum, "Come first and it is yours. If not, you pay him.", "Take the bet", "Walk away" };
    default: return { "hitch", "A hitchhiker", "Someone is standing by the road with a thumb out.", "It would be a small detour.", "Stop", "Drive by" };
    }
}
void AnswerLuck(bool yes)
{
    const Luck l = Luck(Num("luck"));
    const int sum = LuckMoney(l, TypicalNow());
    const PopUp p = LuckPop();
    Dice d(Seed(), StageNow(), Step(), Lane(), 0xB1);
    RunPut("view", "map");
    if (const std::string key = LuckKey(l); !key.empty())
        return RunPut("next", l == Luck::Bet && !yes ? "" : key), Put("bet", sum);
    switch (l)
    {
    case Luck::Sponsor: return Pay(sum);
    case Luck::Flat: case Luck::Ticket: case Luck::Stone: return Pay(-sum);
    case Luck::Letter: return Put("insured", 1);
    case Luck::Friend: return g_offers.clear(), RunPut("after", "map"), RunPut("view", "parts");
    case Luck::Raffle:
    {
        const Car c = MakePrize(Seed(), StageNow(), Step(), Lane(), 0, Models(), kCap[StageNow()], 55, 115);
        return RunPut("after", "map"), Gift(c, "raffle", "First prize: a car", "It is yours, if you want it:", std::min(c.price / 2, TypicalNow()) / 100 * 100);
    }
    default: // the hitchhiker
        if (!yes)
            return;
        RunPut("after", "map");
        if (d.Chance(65))
            Pay(2 * sum), News("hitch", p.title, "It is a racing driver whose own car broke down!", "You get " + Money(2 * sum) + " for the lift.");
        else
            Pay(-sum), News("hitch", p.title, "A pleasant talk, but later your wallet feels lighter.", "You are " + Money(sum) + " short.");
    }
}
// ---- the stops with a choice
// The sale is held in the Auction's own room (auction.cpp), with the run's two cars for its lots. Without that feature it is a lot
std::vector<Car> LotNow();
bool SaleRoom() { return hal::VspecFeature("auction"); }
int LotSeed(int row) { return Dice(Seed(), StageNow(), Step(), row, 0x90).Below(1000000); } // a lot's car's colour
int SpinPrice() { return std::max(200, TypicalNow() * 6 / 100 / 100 * 100); }
PopUp StoryPop()
{
    Own o;
    switch (KindOf(Step(), Lane()))
    {
    case Stop::Fair: return { "wheel", Num("spins") ? "The wheel: again?" : "The wheel of fortune", "A spin costs " + Money(SpinPrice()), "There is money to win, a part, or even a car.", "Spin it", "Leave" };
    case Stop::Crates: return { "crates", "Two crates", "A dealer clears his stock: one big crate and one small one.", "You may keep what is in one of them.", "The big one", "The small one" };
    case Stop::Swap:
    {
        const Car c = Current(o) ? MakePrize(Seed(), StageNow(), Step(), Lane(), 0, Models(), o.hp, 88, 145) : Car{};
        const int from = c.model < 0 ? 0 : Models()[size_t(c.model)].country;
        return { "swap", "A swap", "He wants your " + (c.model < 0 ? std::string("car") : CarName(o.label)) + ", and has something under a cover.",
            c.model < 0 ? "" : "All he says: it is " + std::string(from == 1 ? "Japanese" : from == 3 ? "American" : from == 2 ? "European" : "a rare one") + ", from " + std::to_string(Models()[size_t(c.model)].year) + ".", "Swap", "Keep mine" };
    }
    default:
    {
        const int at = StoryAt();
        const Story& s = kStories[at];
        const auto filled = [&](std::string t) {
            if (const size_t sum = t.find('$'); sum != std::string::npos)
                t.replace(sum, 1, Money(StorySum(at)));
            if (const size_t car = t.find('*'); car != std::string::npos)
                t.replace(car, 1, at == kFound ? CarName(Models()[size_t(Lost1().model)].label) : Current(o) ? CarName(o.label) : "car");
            return t;
        };
        return { s.scene, s.title, filled(s.text1), filled(s.text2), s.yes, s.no };
    }
    }
}
std::string AnswerStop(bool yes) // the funfair, the crates and the swap
{
    const Stop s = KindOf(Step(), Lane());
    const int typical = TypicalNow();
    Dice d(Seed(), StageNow(), Step(), Lane(), 0xC0 + Num("spins"));
    const int r = d.Below(100);
    const auto prize = [&](int low, int high) { return MakePrize(Seed(), StageNow(), Step(), Lane(), Num("spins"), Models(), kCap[StageNow()], low, high); };
    if (s == Stop::Fair)
    {
        const int cost = SpinPrice();
        if (!yes)
            return Next(), "";
        if (Num("money") < cost)
            return "-";
        Pay(-cost), Put("spins", Num("spins") + 1);
        if (r >= 93)
        {
            const Car c = prize(50, 100);
            return Gift(c, "wheel", "The jackpot!", "The bells ring, and a car rolls out:", std::min(c.price / 2, typical) / 100 * 100), "";
        }
        if (r >= 83)
            return News("wheel", "A part!", "The wheel stops at the spanner.", "Take one for the car you drive."), RunPut("then", "parts"), "";
        const int back = r < 32 ? 0 : r < 48 ? 1 : r < 72 ? 2 : 4;
        Pay(back * cost);
        back ? News("wheel", back == 1 ? "Your money back" : "You win!", "The wheel stops at " + Money(back * cost)) : News("wheel", "Nothing", "The wheel stops just short of the car.");
        return RunPut("then", Num("spins") < 3 ? "story" : ""), "";
    }
    if (s == Stop::Crates)
    {
        const char *big = "The big crate", *small = "The small crate";
        if (yes && r < 40)
        {
            const Car c = prize(45, 90);
            return Gift(c, "crates", big, "There is a whole car in it:", std::min(c.price / 2, typical) / 100 * 100), "";
        }
        const int sum = std::max(300, typical * (yes ? r < 75 ? 22 : 3 : 14) / 100 / 100 * 100);
        if (yes)
            return Pay(sum), r < 75 ? News("crates", big, "Racing wheels, a whole set of them!", "You sell them for " + Money(sum)) : News("crates", big, "It is full of old newspapers.", "Someone collects them, and gives you " + Money(sum)), "";
        if (r < 30 && !Num("insured"))
            return Put("insured", 1), News("crates", small, "An insurance policy, and it is still good!", "It saves one car from one lost race."), "";
        if (r < 65)
            return News("crates", small, "Tuning parts, still in their boxes.", "Take one for the car you drive."), RunPut("then", "parts"), "";
        return Pay(sum), News("crates", small, "A watch that belonged to a racing driver.", "You sell it for " + Money(sum)), "";
    }
    Own o;
    if (!yes || !Current(o))
        return Next(), "";
    const Car c = MakePrize(Seed(), StageNow(), Step(), Lane(), 0, Models(), o.hp, 88, 145);
    if (c.model < 0)
        return "-";
    o.alive = false, o.traded = true, Keep(o);
    Gift(c, "swap", "Off comes the cover", "You shake hands, and it is yours:", 0);
    return "";
}
std::string AnswerStory(bool yes)
{
    if (KindOf(Step(), Lane()) >= Stop::Fair)
        return AnswerStop(yes);
    Dice d(Seed(), StageNow(), Step(), Lane(), 0x81);
    const int story = StoryAt(), have = Num("money"), sum = StorySum(story), cost = story == kCollector ? 0 : sum;
    if (yes && have < cost)
        return "-";
    const char *scene = kStories[story].scene, *title = kStories[story].title;
    if (story == kBetPart && yes)
    {
        Pay(-sum);
        d.Chance(60) ? (News(scene, title, "Off comes the cloth, and it is a good one!", "Take one for the car you drive."), RunPut("then", "parts")) : News(scene, title, "Off comes the cloth. It is a toaster.", "The mechanic is already gone.");
    }
    else if (Own o; story == kCollector && yes && Current(o))
        o.alive = false, o.traded = true, Keep(o), Pay(sum), News(scene, title, "He drives off in it with a tear in his eye.", "You get " + Money(sum));
    else if (story == kFound && yes)
    {
        const Car c = Lost1();
        Pay(-sum), Put("gone", Num("gone") - 1), RunPut("lost." + std::to_string(Num("gone")), "");
        Exhume(Models()[size_t(c.model)].label);
        Gift(c, scene, title, "A few scars, but it runs. It is yours again:", 0);
    }
    else if (story == 0 && yes)
    {
        Pay(-1000);
        const int find = d.Below(3);
        find == 0 ? News(scene, title, "Under the dust: another layer of dust.", "The farmer keeps your 1,000 Cr.") :
        find == 1 ? (Pay(3000), News(scene, title, "Behind the old car stand boxes of racing trophies!", "You sell them for 3,000 Cr.")) :
                    (Pay(1500), News(scene, title, "The car is beyond saving, but its parts are not.", "You sell them for 1,500 Cr."));
    }
    else if (story == 1)
    {
        const bool lucky = !yes && d.Chance(40);
        Pay(yes ? -800 : lucky ? 0 : -1600);
        yes ? News(scene, title, "You pay the 800 Cr. and drive on.", "Slowly.") : lucky ? News(scene, title, "He looks at your car, laughs, and lets you go.") :
                                                                      News(scene, title, "He is not amused.", "The fine is now 1,600 Cr.");
    }
    else if (story == 2 && yes)
    {
        const bool won = d.Chance(50);
        Pay(won ? 1500 : -1500);
        won ? News(scene, title, "Heads! He pays up with a smile.", "You win 1,500 Cr.") : News(scene, title, "Tails. He tips his hat and is gone.", "You lose 1,500 Cr.");
    }
    else if (story == 3 && yes)
        Pay(-2500), Put("insured", 1), News(scene, title, "You sign on the dotted line.", "The next car you would lose is saved, once.");
    else if (story == kWallet)
        yes ? (Pay(1200), News(scene, title, "Nobody saw you.", "You are 1,200 Cr. richer.")) : (Pay(500), News(scene, title, "The owner is delighted,", "and gives you 500 Cr. for your trouble."));
    else
        Next();
    return "";
}

std::vector<Car> LotNow()
{
    const bool roadside = RunGet("view") == "roadlot";
    std::vector<Car> lot = MakeLot(Seed(), StageNow(), roadside ? 100 + Num("tries") % 100 : Step(), Lane(), Models(), Num("money"), roadside);
    if (!roadside && Step() < kSteps && KindOf(Step(), Lane()) == Stop::Auction)
        std::sort(lot.begin(), lot.end(), [](const Car& a, const Car& b) { return a.hp > b.hp; }), lot.resize(std::min<size_t>(lot.size(), 2)); // (the sale: the best two)
    return lot;
}
bool Sold(int i) { return RunGet("sold").find(char('0' + i)) != std::string::npos; }

void Resume()
{
    const std::string to = RunGet("resume");
    RunPut("resume", "");
    Num("spins") && Num("spins") < 3 && RunGet("after").empty() ? RunPut("view", "story") : Done();
}

// no car that may race here: what now
void Stranded()
{
    if (!Garage().empty() || !RunGet("gift").empty())
        return;
    RunPut("sold", "");
    RunPut("view", !(Finale() && Step() >= kFinalFrom) && Num("money") >= Cheapest(Models(), StageNow()) && Garage().size() < size_t(kGarage) ? "roadside" : "over");
}

// ---- what the pages show
std::string Tally()
{
    const int won = Num("won"), lost = LostCars();
    return std::to_string(won) + (won == 1 ? " race won, " : " races won, ") + std::to_string(lost) + (lost == 1 ? " car lost." : " cars lost.");
}
PopUp Pop() // the pop-up that is due
{
    const std::string view = RunGet("view");
    if (view == "begin")
    {
        const int b = std::clamp(Num("barn"), 0, int(Barn::Count) - 1);
        return { "barn", b ? kBarns[b].title : "Your first car", b ? std::string("Behind this door: ") + kBarns[b].what + "." : "It has stood in this barn for years, and it is yours.",
            b == int(Barn::Poor) ? "There is not one credit to go with it." : "Lose a race with it, and it is gone for good.", "See the car", Record("best") >= BarnFrom(Barn(1)) ? "Another barn" : "" };
    }
    if (view == "finale")
        return { "finale", "The finale", "Four finalists and then the champion, and a car that has won is done.", "From the first of them on, nobody sells you another car.", "Go on", "" };
    if (view == "news")
        return { RunGet("scene"), RunGet("news1"), RunGet("news2"), RunGet("news3"), "OK", "" };
    if (view == "story")
        return StoryPop();
    if (view == "luck")
        return LuckPop();
    if (view == "gift")
    {
        const std::string cash = Num("cash") ? "Take " + Money(Num("cash")) : "";
        const bool full = RunGet("gift").empty();
        return { RunGet("scene"), RunGet("news1"), RunGet("news2"), RunGet("news3"), full ? cash : "Take the car", full ? "" : cash };
    }
    if (view == "roadside")
        return { "over", "An empty garage", "You have no car left.", "A dealer by the road can still sell you one.", "See the cars", "" };
    if (view == "won")
        return { "champion", "You are the champion!", Tally(), RunGet("fresh").empty() ? "That makes " + std::to_string(Record("champion")) + " runs won." : "There is a new barn to start from: a car, and no money at all.", "Start a new run", "" };
    return { "over", "The run is over", Finale() && Step() >= kFinalFrom ? "No car, and nobody sells you one now." : "No car, and no money for another one.",
        (Finale() ? std::string("You reached the finale: ") : "You reached stage " + std::to_string(Num("stage") + 1) + ": ") + Tally(), "Start a new run", "" };
}
const SynthCourse* CourseOf(const Race& r)
{
    const auto courses = Courses(StageNow());
    return courses.empty() ? nullptr : courses[size_t(r.course) % courses.size()];
}
std::string LapsOf(const Race& r)
{
    const SynthCourse* c = CourseOf(r);
    const int laps = c ? LapsNow(r, *c) : 1;
    return std::to_string(laps) + (laps == 1 ? " lap" : " laps");
}
std::string Weather(const Race& r) // "Night, rain"
{
    constexpr const char *skies[] = { "", "clouds", "rain", "a storm", "snow", "fog" }, *hours[] = { "", "dawn", "morning", "midday", "dusk", "night" };
    std::string s = hours[int(r.hour)];
    if (r.sky != Sky::Own)
        s += (s.empty() ? "" : ", ") + std::string(skies[int(r.sky)]);
    if (!s.empty())
        s[0] = char(toupper(s[0]));
    return s;
}
std::string Rules(const Race& r) // whom it is for, its weather, and its twist
{
    const std::string sky = Weather(r);
    return std::string(LimitName(r.limit)) + (sky.empty() ? "" : "     " + sky) + (r.twist == Twist::None ? "" : std::string("     ") + TwistName(r.twist));
}
std::string Field(const Race& r, bool boss) { return r.cars == 2 ? boss ? "one against one" : "one against one, for the cars" : std::to_string(r.cars) + " cars"; }
bool StopAt(const std::string& name, int& step, int& lane)
{
    if (name == "Boss")
        return step = kSteps, lane = 0, true;
    if (name.size() != 3 || name[0] != 'N')
        return false;
    step = name[1] - '0', lane = name[2] - '0';
    return step >= 0 && step < kSteps && lane >= 0 && lane < kLanes;
}
std::string BossName() { return Finale() ? "The champion" : std::string("Boss: ") + kBosses[MapNow().boss]; }
std::string RaceName(int step, int lane)
{
    if (step >= kSteps)
        return BossName();
    const Stop s = KindOf(step, lane);
    return s == Stop::Final ? "Finalist " + std::to_string(step - kFinalFrom + 1) + " of 4: " + kBosses[FinalTheme(Seed(), step, lane)] : StopName(s);
}
std::vector<std::string> StopLines(const std::string& name) // the map's: of the stop looked at
{
    int step, lane;
    if (name == "Garage")
        return { "Garage", "Change cars, or sell one.", std::to_string(Garage().size()) + " of " + std::to_string(kGarage) + " places taken" };
    if (name == "Memorial")
        return { "Memorial", "The cars that were lost, in every run.", Records(), "" };
    if (!StopAt(name, step, lane))
        return { "Choose where to go next." };
    const Stop s = KindOf(step, lane);
    if (step >= kSteps || IsRace(s))
    {
        const Race r = RaceAt(step, lane);
        const SynthCourse* c = CourseOf(r);
        return { RaceName(step, lane), c ? std::string("@") + c->course : "", LapsOf(r) + (r.cars > 6 ? ", " + Field(r, false) : "") + "     " + Target(r) + "     " + Money(r.pay),
            s == Stop::Duel && step == Step() && !DuelCar(lane).empty() ? "Win, and you get their " + CarName(DuelCar(lane)) + "." + (Weather(r).empty() ? "" : "     " + Weather(r)) : Rules(r) };
    }
    switch (s)
    {
    case Stop::Lot: return { StopName(s), "Four cars, and you only pass by once." };
    case Stop::Auction: return { StopName(s), "Two of the better cars about, to the highest bidder." };
    case Stop::Mechanic: return { StopName(s), "Three parts for the car you drive." };
    case Stop::Scrapyard: return { StopName(s), "One free part, off the cars you have lost." };
    case Stop::Fair: return { StopName(s), "Try your luck at the wheel of fortune." };
    case Stop::Crates: return { StopName(s), "Something for nothing, if you choose well." };
    case Stop::Swap: return { StopName(s), "Your car for another one, unseen." };
    default: return { StopName(s), "It could go either way." };
    }
}
std::vector<std::string> RaceCard() // title, course, laps, target, pay, rules, the car, why it can't go
{
    const int lane = Num("pick");
    const Race r = RaceAt(Step(), lane);
    const SynthCourse* c = CourseOf(r);
    Own o;
    const bool riding = Current(o);
    const bool boss = Step() >= kSteps, duel = !boss && KindOf(Step(), lane) == Stop::Duel;
    const std::string next = RunGet("next"), won = duel ? DuelCar(lane) : "", sky = Weather(r);
    const std::string twist = r.twist != Twist::None ? TwistName(r.twist) : next == "crowd" ? "A big crowd: half as much pay again" : next == "quiet" ? "No crowd: a quarter less pay" :
        next == "colds" ? "Tired rivals" : next == "practice" ? "Rivals who have practised" : next == "bet" ? "A bet of " + Money(Num("bet")) + " that you come first" : "None";
    return { RaceName(Step(), lane), c ? std::string("@") + c->course : "", LapsOf(r) + ", " + Field(r, !duel) + (r.cars > 2 ? ", from place " + std::to_string(r.start) : ""), Target(r),
        won.empty() ? Money(r.pay) : "Their " + CarName(won) + ", and " + Money(r.pay), LimitName(r.limit), twist, riding ? o.name : "No car",
        riding ? std::to_string(o.hp) + " HP     " + std::to_string(o.kg) + " kg     " + std::to_string(o.wins) + (o.wins == 1 ? " win" : " wins") : "", riding ? Refused(o, r) : "Choose a car in the garage.",
        sky.empty() ? "Fine" : sky };
}
// what the page is to do next: "map", "pop" (a pop-up), "lot", "race", "parts"
std::string State()
{
    const std::string view = RunGet("view");
    if (view == "sale")
        return SaleRoom() ? "auction" : "lot";
    return view == "map" || view == "race" ? view : view == "lot" || view == "roadlot" || view == "memorial" ? "lot" : view == "parts" || view == "shop" || view == "scrap" ? "parts" : "pop";
}
const char* GroupOf(int kind) // the tuning shop's colours for a kind of part
{
    switch (kind)
    {
    case 1: return "brake";
    case 3: return "suspension";
    case 20: return "muffler";
    case 14: case 19: case 28: return "turbo";
    case 21: case 22: case 24: return "drivetrain";
    case kTyres: return "tire";
    case 8: return "others";
    default: return "engine";
    }
}

std::string Press(const std::string& name)
{
    const std::string view = RunGet("view");
    int step, lane;
    if (name == "Memorial")
    {
        if (view != "map")
            return "-";
        if (!Dead().empty())
            return RunPut("view", "memorial"), "";
        return News("memorial", "The memorial", "No car has been lost yet.", "Long may it last."), RunPut("then", "stay"), "";
    }
    if (StopAt(name, step, lane))
    {
        if (!Open(step, lane))
            return "-";
        const Stop s = KindOf(step, lane);
        Put("pick", lane);
        if (step >= kSteps || IsRace(s))
            return RunPut("view", "race"), "";
        Put("lane", lane);
        g_offers.clear();
        RunPut("sold", ""), RunPut("spins", ""), RunPut("sale0", ""), RunPut("sale1", "");
        RunPut("view", s == Stop::Lot ? "lot" : s == Stop::Auction ? SaleRoom() ? "sale" : "lot" : s == Stop::Mechanic ? "shop" : s == Stop::Scrapyard ? "scrap" : "story");
        if (s == Stop::Scrapyard && !LostCars())
            News("scrap", "The scrapyard", "Nothing here is yours: you have lost no car yet.", "Long may it last.");
        return "";
    }
    if (name.size() != 2 || name[0] != 'R')
        return "-";
    const bool yes = name[1] == '0';
    if (view == "race")
    {
        if (!yes)
            return RunPut("view", "map"), "";
        Own o;
        const Race r = RaceAt(Step(), Num("pick"));
        if (!Current(o) || !Refused(o, r).empty())
            return "-";
        if (const std::string why = Launch(o, r, Step() >= kSteps); !why.empty())
            return Log("run: no race: %s", why.c_str()), "-";
        static const char* places = getenv("GT4_RUN_PLACES"); // (tests: the places of the next races, which are not driven)
        if (places && *places)
        {
            if (!hal::runplay::Placed(*places++ - '0'))
                hal::runplay::Lost();
            return "done";
        }
        return "start";
    }
    if (view == "begin")
    {
        if (yes)
            return "car";
        int b = Num("barn");
        do
            b = (b + 1) % int(Barn::Count);
        while (Record("best") < BarnFrom(Barn(b)));
        return Put("barn", b), "";
    }
    if (view == "finale")
        return RunPut("view", "map"), Stranded(), "";

    if (view == "roadside")
        return RunPut("view", "roadlot"), "";
    if (view == "news")
    {
        const std::string then = RunGet("then");
        RunPut("then", "");
        if (then == "finale")
            return RunPut("view", "finale"), "";
        if (then == "parts" || then == "story")
            return g_offers.clear(), RunPut("view", then), "";
        if (then == "stake") // a duel won: its car
        {
            Car c;
            c.model = ModelOf(RunGet("stake"));
            if (c.model >= 0)
            {
                const Model& m = Models()[size_t(c.model)];
                c.hp = m.hp, c.km = 20000 + Dice(Seed(), StageNow(), Step(), Lane(), 0x62).Below(80000), c.price = UsedPrice(m, c.km);
                return Gift(c, "keys", "The keys, please", "A deal is a deal. It is yours:", std::max(500, c.price / 2 / 100 * 100)), "";
            }
        }
        then == "stay" ? RunPut("view", "map") : Done(); // (stay: a boss not beaten yet)
        return Stranded(), "";
    }
    if (view == "luck")
        return AnswerLuck(yes), Stranded(), "";
    if (view == "gift")
    {
        if (yes && !RunGet("gift").empty())
            return "car";
        RunPut("gift", ""), Pay(Num("cash"));
        Resume();
        return Stranded(), "";
    }
    if (view == "story")
    {
        const std::string done = AnswerStory(yes);
        return Stranded(), done;
    }
    return view == "over" || view == "won" ? "again" : "-";
}
}

// The next race's luck is over with it; a bet is paid. place 0: lost
static std::string Settle(int place)
{
    const std::string next = RunGet("next");
    RunPut("next", "");
    if (next != "bet")
        return "";
    Pay(place == 1 ? Num("bet") : -Num("bet"));
    return place == 1 ? " and win the bet: " + Money(Num("bet")) : place ? " but lose the bet: " + Money(Num("bet")) : " The bet cost you " + Money(Num("bet"));
}
void hal::runplay::Begin()
{
    const char* const set = getenv("GT4_RUN_SEED"); // (tests)
    RunPut("seed", set ? set : std::to_string(std::random_device{}() % 1000000000));
    Put("money", kStartMoney), Put("stage", 0), Put("step", 0), Put("lane", 0), Put("cars", 0), Put("riding", -1);
    RunPut("view", "begin"), RunPut("path", "");
    Remember(), Record("runs", Record("runs") + 1);
    if (const int f = Forced("stage"); f > 0) // (tests: from there on)
        Put("stage", f), Put("money", Forced("money")), Record("best", std::max(Record("best"), Forced("best")));
    Log("run: seed %s", RunGet("seed").c_str());
}

bool hal::runplay::Placed(int place)
{
    const bool boss = Step() >= kSteps;
    const Race r = RaceAt(Step(), Num("pick"));
    if (place > (r.target ? r.target : 1))
        return Lost(), false;
    if (!boss)
        Put("lane", Num("pick"));
    Pay(r.pay);
    const bool duel = !boss && KindOf(Step(), Lane()) == Stop::Duel, final = Finale();
    const std::string bet = Settle(place);
    Put("won", Num("won") + 1), Put("tries", Num("tries") + 1), Record("won", Record("won") + 1);
    Own o;
    if (Current(o))
        o.wins++, o.spent = final, Keep(o);
    if (final)
        return News(boss ? "champion" : "won", boss ? "The champion is beaten!" : "Finalist " + std::to_string(Step() - kFinalFrom + 1) + " is out!", "You are paid " + Money(r.pay), boss ? "Nobody is left to race." : "This car has done its part. Take another one for the next."), RunPut("then", ""), true;
    News(boss ? "boss" : "won", boss ? "The boss is beaten!" : place == 1 ? "You won!" : "Place " + std::to_string(place) + ": that will do", "You are paid " + Money(r.pay) + bet, duel ? "And the keys to the other car." : "And you may choose one part for your car.");
    RunPut("then", duel ? "stake" : "parts");
    return true;
}
void hal::runplay::Lost()
{
    const bool boss = Step() >= kSteps;
    const bool stay = boss || Finale(); // (these are raced until they are won)
    const Race r = RaceAt(Step(), Num("pick"));
    const SynthCourse* const course = CourseOf(r);
    if (!stay)
        Put("lane", Num("pick"));
    Put("tries", Num("tries") + 1);
    const std::string bet = Settle(0);
    RunPut("then", stay ? "stay" : "");
    Own o;
    if (!Current(o))
        return;
    if (Num("insured"))
        return Put("insured", 0), News("insurance", "Saved by the insurance", "You missed the target, but the policy covers your car." + bet, "The policy is used up now.");
    o.alive = false, Keep(o), Bury(o, course ? course->course : "");
    std::string also;
    if (const std::vector<Own> left = Garage(); r.twist == Twist::Double && !left.empty())
    {
        Own second = left[size_t(Dice(Seed(), StageNow(), Step(), Num("tries"), 0xA0).Below(int(left.size())))];
        second.alive = false, Keep(second), Bury(second, course ? course->course : ""), also = second.name;
    }
    also.empty() ? News("lost", "Lost", "You missed the target, and your car is gone for good:", o.name) :
                   News("lost", "Lost", "Double or nothing, and it is nothing. Two cars are gone for good:", o.name + ", " + also);
}

// What the pages ask. The map: "state" (State()), "first" (the stop to look at), "look|name", "line|n" and "chart" (its course's map) of the one
// looked at, "node|k" ("name|model"), "mark|name" ("1" open, "2" been there, "3" passed by, "" ahead), "way|k" ("name|1" from here to it, "2" been
// along, "" else), "pin" ("x|y"), "head|n", "place" (this stage and step). Its stock-taking: "sync|money" (the money now), "dead" (a lost car's place), "buried|place", "seen|place",
// "counted", "spare" (a car to drive), "riding|place|hp|kg|metres". A pop-up: "pop|n". The race's card: "card|n", "photo", "chart".
// "press|name": "" done, "-" it can't be, "start", "car", "again". The lots: "car|n" ("label|seed|metres|price|sold"), "lot" (its title), "picked|n" and "starter|"
// set the car and the price the game is told, "own|place|hp|kg" when it is bought; "leave": done with this stop. Parts: "wants", "cand|n", "offer|..." (as Better wants it), "none" (nothing fits), "part|n"
// ("kind|stage|price|group"), "fitted|kind|stage|hp|kg" ("1": one is all you get)
namespace
{
int g_price = 0;       // of the car being bought
bool g_told = false;   // the game has the run's money
int g_cash = 0;        // what it was told
std::string g_seen;    // the cars the game has
constexpr const char* kModels[] = { "", "flag", "elite", "car", "spanner", "tyres", "question", "gavel", "key", "lights", "wheel", "crates", "swap", "elite" };
}
static Car Given() // the car that is given: a gift, or the run's first
{
    if (RunGet("gift").empty())
        return MakeStarter(Seed(), Models(), Barn(std::clamp(Num("barn"), 0, int(Barn::Count) - 1)));
    const std::vector<std::string> f = Split(RunGet("gift"));
    Car c;
    c.model = ModelOf(f[0]), c.km = f.size() > 1 ? atoi(f[1].c_str()) : 50000;
    return c;
}
std::string hal::runplay::Do(const std::string& what)
{
    static std::string focus;
    const std::vector<std::string> a = Split(what);
    const std::string& w = a[0];
    const auto n = [&](size_t i) { // (the game writes 3,000)
        std::string t = i < a.size() ? a[i] : "";
        std::erase(t, ',');
        return atoi(t.c_str());
    };
    const std::string b = a.size() > 1 ? a[1] : "";
    const auto nth = [&](const std::vector<std::string>& v) { return size_t(n(1)) < v.size() ? v[size_t(n(1))] : std::string(); };
    if (w == "state")
        return State();
    if (w == "place")
        return std::to_string(Num("stage"));
    if (w == "first") // the first stop that can be chosen
    {
        for (int lane = 0; lane < kLanes && Step() < kSteps; lane++)
            if (Open(Step(), lane))
                return "N" + std::to_string(Step()) + std::to_string(lane);
        return "Boss";
    }
    if (w == "look")
        return focus = b, "";
    if (w == "line")
        return nth(StopLines(focus));
    if (w == "head")
        return nth({ Finale() ? std::string("The finale") : "Stage " + std::to_string(StageNow() + 1) + " of " + std::to_string(kStages), "Rivals: up to " + std::to_string(kCap[StageNow()]) + " HP",
            Num("again") ? "Cut off: race it again" : Num("insured") ? "Insured, once" : std::to_string(Num("won")) + " won, " + std::to_string(LostCars()) + (LostCars() == 1 ? " car lost" : " cars lost") });
    if (w == "chart" || w == "photo")
    {
        int step = Step(), lane = Num("pick");
        if (State() == "map" && (!StopAt(focus, step, lane) || (step < kSteps && !IsRace(KindOf(step, lane)))))
            return "";
        const SynthCourse* c = CourseOf(RaceAt(step, lane));
        return !c ? "" : w == "chart" ? CourseMapPath(c->course) : CoursePhotoPath(c->course);
    }
    if (w == "node") // the boss last
    {
        const int k = n(1), step = k / kLanes, lane = k % kLanes;
        if (k >= kSteps * kLanes)
            return "Boss|image/run/crown.mdl";
        return "N" + std::to_string(step) + std::to_string(lane) + "|image/run/" + kModels[int(KindOf(step, lane))] + ".mdl";
    }
    const auto been = [&](int step) { const std::string p = RunGet("path"); return size_t(step) < p.size() ? p[size_t(step)] - '0' : -1; };
    if (w == "mark")
    {
        int step, lane;
        if (!StopAt(b, step, lane))
            return "";
        return step < Step() ? (been(step) == lane ? "2" : "3") : Open(step, lane) ? "1" : "";
    }
    if (w == "way")
    {
        const run_art::Way& y = run_art::kWays[size_t(std::clamp(n(1), 0, int(std::size(run_art::kWays)) - 1))];
        const std::string name = "W" + std::to_string(y.step) + std::to_string(y.from) + std::to_string(y.to);
        if (y.step < kSteps - 1 && !(MapNow().at[size_t(y.step)][size_t(y.from)].ways >> y.to & 1))
            return name + "|-"; // (no such way here)
        if (y.step + 1 < Step() || (y.step + 1 == Step() && been(y.step) != y.from))
            return name + (been(y.step) == y.from && (y.step + 1 >= kSteps || been(y.step + 1) == y.to) ? "|2" : "|3");
        if (y.step + 1 == Step())
            return name + "|1";
        return name + "|";
    }
    if (w == "pin")
    {
        const int l = Step() ? been(Step() - 1) : -1;
        const run_art::Spot s = l < 0 ? run_art::Spot{ 8, run_art::kNodes[0][1].y } : run_art::kNodes[Step() - 1][l];
        return std::to_string(s.x) + "|" + std::to_string(s.y);
    }
    if (w == "sync") // (what was won, bought and sold on the game's own pages is in its money; what the run paid is in ours)
    {
        if (g_told)
            Pay(n(1) - g_cash);
        g_told = true, g_cash = Num("money"), g_seen = "|", g_price = 0;
        return std::to_string(g_cash);
    }
    if (w == "dead")
    {
        for (const Own& o : Garage(true))
            if (!o.alive)
                return std::to_string(o.at);
        return "";
    }
    if (w == "buried" || w == "counted")
    {
        for (const Own& o : Garage(true))
            if (w == "buried" ? o.at == n(1) : g_seen.find("|" + std::to_string(o.at) + "|") == std::string::npos)
            {
                if (o.traded)
                    Log("run: %s is swapped", o.name.c_str());
                else if (!o.alive)
                    RunPut("lost." + std::to_string(Num("gone")), RunGet("car." + std::to_string(o.at))), Put("gone", Num("gone") + 1);
                else
                    Log("run: %s is sold", o.name.c_str());
                RunPut("car." + std::to_string(o.at), "");
            }
        if (w == "counted" && RunGet("view") == "map")
            Stranded();
        return RunWrite(), "";
    }
    if (w == "seen") // (the save and run.ini can be a step apart when the game was cut off between them)
    {
        for (const Own& o : Garage(true))
            if (o.at == n(1) && a.size() > 2 && o.label == a[2])
                return g_seen += b + "|", "";
        return Log("run: the car in place %s (%s) is not the run's", b.c_str(), a.size() > 2 ? a[2].c_str() : ""), "stranger";
    }
    if (w == "spare")
    {
        for (const Own& o : Garage()) // (the one that was got last, or else the first)
            if (o.at == Num("newest"))
                return std::to_string(o.at);
        return Garage().empty() ? "" : std::to_string(Garage().front().at);
    }
    if (w == "riding")
    {
        Put("riding", n(1));
        Own o;
        if (Current(o) && n(2) > 0)
            o.hp = n(2), o.kg = n(3), o.km = n(4) > 0 ? n(4) / 1000 : o.km, Keep(o);
        return RunWrite(), "";
    }
    if (w == "pop")
    {
        const PopUp p = Pop();
        return nth({ "piece/run/" + p.scene + "_l.img", "piece/run/" + p.scene + "_r.img", p.title, p.text1, p.text2, p.yes, p.no });
    }
    if (w == "card")
        return nth(RaceCard());
    if (w == "press")
    {
        const std::string r = Press(b);
        RunWrite();
        return r;
    }
    if (w == "leave")
        return Done(), Stranded(), RunWrite(), "";
    if (w == "back") // out of the roadside lot
        return RunPut("view", RunGet("view") == "roadlot" ? "roadside" : RunGet("view") == "memorial" ? "map" : RunGet("view")), "";
    if (w == "tip")
        return RunGet("view") == "memorial" ? Records() : "You pass by here only once: what you leave is gone.";
    if (w == "note") // (under a car of the memorial: where it was lost)
        return RunGet("view") == "memorial" && size_t(n(1)) < Dead().size() ? "@" + Dead()[size_t(n(1))][4] + "|" + Dead()[size_t(n(1))][3] + (Dead()[size_t(n(1))][3] == "1" ? " win" : " wins") : "";
    if (w == "lot")
    {
        if (RunGet("view") == "roadlot")
            return "By the road";
        if (RunGet("view") == "memorial")
            return "Memorial";
        return KindOf(Step(), Lane()) == Stop::Auction ? "The sale" : "Used cars";
    }
    if (w == "car" && RunGet("view") == "memorial")
    {
        const auto dead = Dead();
        if (size_t(n(1)) >= dead.size())
            return "";
        const std::vector<std::string>& f = dead[size_t(n(1))];
        return f[0] + "|" + f[1] + "|" + std::to_string(atoi(f[2].c_str()) * 1000) + "|" + (atoi(f[5].c_str()) >= kStages ? "The finale" : "Stage " + std::to_string(atoi(f[5].c_str()) + 1)) + "|";
    }
    if (w == "car")
    {
        const std::vector<Car> lot = LotNow();
        const size_t i = size_t(n(1));
        if (i >= lot.size())
            return "";
        return Models()[size_t(lot[i].model)].label + "|" + std::to_string(Dice(Seed(), StageNow(), Step(), int(i), 0x90).Below(1000000)) + "|" + std::to_string(lot[i].km * 1000) + "|" + Money(lot[i].price) + "|" + (Sold(int(i)) ? "1" : "");
    }
    if (w == "picked")
    {
        if (RunGet("view") == "memorial")
            return "-";
        const std::vector<Car> lot = LotNow();
        if (size_t(n(1)) >= lot.size())
            return "-";
        if (Garage().size() >= size_t(kGarage))
            return "full";
        Put("buying", n(1)), g_price = lot[size_t(n(1))].price;
        return "";
    }
    if (w == "starter")
    {
        const Car c = Given();
        if (c.model < 0)
            return "";
        RunPut("buying", "-1"), g_price = 0;
        return "car|" + Models()[size_t(c.model)].label + "|" + std::to_string((Seed() + uint32_t(Num("cars")) * 7919) % 1000000) + "|" + std::to_string(c.km * 1000);
    }
    if (w == "own")
    {
        Own o;
        o.at = n(1), o.hp = n(2), o.kg = n(3), o.alive = true;
        const bool won = a.size() > 5; // at the sale: what was bid for it, and which it was
        const int row = won ? n(5) : Num("buying");
        const std::vector<Car> lot = row < 0 ? std::vector<Car>{ Given() } : LotNow();
        if (size_t(std::max(row, 0)) >= lot.size())
            return "";
        const Car& c = lot[size_t(std::max(row, 0))];
        o.label = Models()[size_t(c.model)].label, o.km = c.km;
        o.paint = row < 0 ? int((Seed() + uint32_t(Num("cars")) * 7919) % 1000000) : LotSeed(row);
        Put("cars", std::max(Num("cars"), o.at + 1));
        Keep(o);
        if (row >= 0) // (the game takes the money itself, on its next page)
        {
            const int price = won ? n(4) : c.price;
            Pay(-price), g_cash -= price, RunPut("sold", RunGet("sold") + char('0' + row));
            if (RunGet("view") == "roadlot")
                RunPut("view", "map");
        }
        else if (RunGet("view") == "gift")
        {
            RunPut("gift", "");
            Resume();
        }
        else
        {
            RunPut("view", "map");
            if (Num("barn") == int(Barn::Poor))
                Put("money", 0);
        }
        Put("newest", o.at);
        RunWrite();
        Log("run: a car for %d Cr: %s, %d HP, %d kg, place %d", row < 0 ? 0 : c.price, o.label.c_str(), o.hp, o.kg, o.at);
        return "";
    }
    if (w == "fitted")
    {
        const PartKind* p = PartOf(n(1), n(2));
        Own o;
        if (!p || !Current(o))
            return "";
        Log("run: %s fitted: %d HP and %d kg to %d HP and %d kg", p->name, o.hp, o.kg, n(3), n(4));
        o.hp = n(3), o.kg = n(4), o.parts++, Keep(o);
        const bool shop = RunGet("view") == "shop";
        if (shop)
            Pay(-p->price), g_cash -= p->price;
        else
            Done(), Stranded();
        return RunWrite(), shop ? "" : "1";
    }
    if (w == "wants")
        return State() == "parts" && g_offers.empty() ? (g_chosen = false, "1") : "";
    if (w == "cand")
    {
        const std::vector<int> v = Candidates();
        if (size_t(n(1)) >= v.size())
            return "";
        const PartKind& p = kParts[size_t(v[size_t(n(1))])];
        return std::to_string(p.kind) + "|" + std::to_string(p.stage);
    }
    if (w == "offer")
    { // kind, grade, what the car has with it, the grade it has, what the car has now, whether it has a turbo or a supercharger
        const Offer o{ n(1), n(2), n(3), n(4) };
        const bool better = Better(o, n(5), n(6), n(7), n(8) == 1, n(8) == 2);
        if (const PartKind* p = PartOf(o.kind, o.stage))
            Log("run: %s (has %d): %d HP and %d kg to %d HP and %d kg, %s", p->name, n(5), n(6), n(7), o.hp, o.kg, better ? "better" : "no");
        if (better)
            g_offers.push_back(o);
        return "";
    }
    if (w == "none")
    {
        Choose();
        if (!g_offers.empty())
            return "";
        const int sum = std::max(300, TypicalNow() * 15 / 100 / 100 * 100);
        if (RunGet("view") == "parts") // (won, and there is nothing left to improve)
            Pay(sum), News("shop", "Nothing left to improve", "Your car has every part there is for it.", "You get " + Money(sum) + " instead.");
        else
            News("scrap", "No luck", "Nothing here would make your car any better.");
        return RunWrite(), "1";
    }
    if (w == "part")
    {
        if (size_t(n(1)) >= g_offers.size())
            return "";
        const Offer& o = g_offers[size_t(n(1))];
        return std::to_string(o.kind) + "|" + std::to_string(o.stage) + "|" + std::to_string(RunGet("view") == "shop" ? PartOf(o.kind, o.stage)->price : 0) + "|" + GroupOf(o.kind);
    }
    return "";
}
std::vector<hal::runplay::SaleLot> hal::runplay::SaleLots()
{
    std::vector<SaleLot> lots;
    int row = 0;
    for (const Car& c : LotNow())
        lots.push_back({ Models()[size_t(c.model)].label, LotSeed(row++), c.km * 1000, c.price });
    return lots;
}
std::string hal::runplay::SaleWas(int lot) { return RunGet("sale" + std::to_string(lot)); }
void hal::runplay::SaleIs(int lot, const std::string& what) { RunPut("sale" + std::to_string(lot), what), RunWrite(); }
bool hal::runplay::SaleFull() { return Garage().size() >= size_t(kGarage); }
uint32_t hal::runplay::SaleSeed() { return Dice(Seed(), StageNow(), Step(), Lane(), 0x5A).Below(0x3FFFFFFF) | 1; }
int hal::runplay::SaleLevel() { return 1 + 3 * StageNow(); }
void hal::runplay::Entered()
{
    g_told = false, g_price = 0, g_offers.clear();
    const bool first = !Remember();
    if (first) // (a run from before there was a memorial)
    {
        Record("runs", 1), Record("best", Num("stage")), Record("won", Num("won"));
        for (int i = 0; i < Num("gone"); i++)
            if (const std::vector<std::string> f = Split(RunGet("lost." + std::to_string(i))); f.size() > 5)
            {
                Own o;
                o.label = f[0], o.km = atoi(f[3].c_str()), o.wins = atoi(f[5].c_str());
                Bury(o, "");
            }
    }
    if (RunGet("view") == "won" && Num("stage") == kFinale) // (and one that ended where the finale now is)
        Record("best", std::max(Record("best"), kFinale)), Put("step", 0), Put("lane", 0), RunPut("path", ""), RunPut("view", "finale");
}

// what the car being looked at costs on the game's own pages; 0: what the game says
extern "C" int GT4_GAME_ABI gt4_run_price(void) { return hal::RunOn() ? g_price : 0; }
// a car's name with the word for its state before it
extern "C" const char* GT4_GAME_ABI gt4_run_name(int index, unsigned metres, const char* name)
{
    if (!name || !*name || !hal::RunOn())
        return name;
    static std::map<std::string, const char*> made; // (the game keeps none of them long, but they are few)
    const std::vector<std::string> f = index >= 0 ? Split(RunGet("car." + std::to_string(index))) : std::vector<std::string>{};
    const std::string word = f.size() > 7 && f[7] == "1" ? "Spent" : WordFor(int(metres / 1000), f.size() > 5 ? atoi(f[5].c_str()) : 0, f.size() > 6 ? atoi(f[6].c_str()) : 0);
    if (word.empty())
        return name;
    const auto [at, isNew] = made.try_emplace(word + " " + name, nullptr);
    if (isNew)
        at->second = hal::GameString(at->first.c_str());
    return at->second;
}

// ---- its race
void hal::RunStart()
{
    std::map<std::string, uint32_t> races;
    if (!VspecNames("ENEMY_CARS", g_enemies) || !VspecNames("COURSE", g_courses) || !VspecNames("RACE", races) || !races.count(kBase))
        return Log("run: the disc's tables did not read, no challenge run's races");
    const std::string race = std::string(kSeries) + "_0001";
    g_key = VspecNewKey(race);
    if (std::map<uint32_t, std::vector<uint8_t>> rows; races.count("en_grandvalley300_0001") && VspecRows("RACE", rows))
        g_wear = rows[races.at("en_grandvalley300_0001")];
    ModEventsOwn(kSeries, "Carzlocke", "A race of the run", kBase, "",
        "RACE +" + race + " from " + kBase + " @0x45:u8=0 @0x46:u8=0 @0x48:u8=0 @0x49:u8=0 @0x4A:u8=0 @0x38:s16=0 @0x3A:s16=0 @0x92:u8=0 @0x94:u8=0 @0x95:u8=0 @0x96:u8=0\n");
}
static std::atomic<bool> g_live{ false }; // the last race row the game read was a run's
bool hal::RunRow(uint32_t key, void* row)
{
    g_live = g_key && key == g_key;
    if (!g_live)
        return false;
    std::lock_guard guard(g_raceLock);
    if (!g_race.course || !g_courses.count(g_race.course->course))
        return false;
    uint8_t* r = static_cast<uint8_t*>(row);
    const uint32_t course = g_courses.at(g_race.course->course);
    memcpy(r, &course, 4);
    memset(r + 0x18, 0, 2);     // no time limit
    memset(r + 0x20, 0, 12);    // the run pays, not the race
    memset(r + 0x2C, 0, 2);
    r[0x43] = uint8_t(g_race.laps), r[0x3E] = uint8_t(g_race.cars), r[0x4A] = g_race.course->tire;
    memset(r + 0x57, g_race.pace, 8); // the drivers' speed and braking, percent
    memset(r + 0x5F, g_race.throttle, 4);
    const bool wear = g_race.twist == Twist::WornTyres || g_race.twist == Twist::FastWear;
    if (wear && g_wear.size() >= 0x74)
        r[0x4F] = g_wear[0x4F], memcpy(r + 0x6B, &g_wear[0x6B], 9);
    return true;
}
int hal::RunPool(uint32_t key, void* to)
{
    if (!g_key || key != g_key)
        return 0;
    std::lock_guard guard(g_raceLock);
    if (g_race.pool.empty())
        return 0;
    if (uint32_t* w = static_cast<uint32_t*>(to))
    {
        *w++ = uint32_t(g_race.pool.size()), *w++ = 0;
        for (const uint32_t e : g_race.pool)
            *w++ = e, *w++ = 38, *w++ = ~0u, *w++ = ~0u;
    }
    return int(8 + 16 * g_race.pool.size());
}
// The rivals of a run's race are cars as they are sold, like the player's (func_00444690). 2: on N3 tyres too, as those are with Z-tune's
// road tyres. GT4's own rows have S2 and, half of them, an event's tuning
extern "C" int GT4_GAME_ABI gt4_run_stock(void)
{
    return !g_live ? 0 : hal::VspecFeature("road_tyres") ? 2 : 1;
}
int hal::RunRule()
{
    if (!g_live)
        return 0;
    std::lock_guard guard(g_raceLock);
    return int(g_race.twist);
}
bool hal::RunNoAids() { return RunRule() == RUN_RULE_NO_AIDS; }
extern "C" int GT4_GAME_ABI gt4_run_rule(void) { return hal::RunRule(); }
// how far this race should wear a tyre, in the game's own count
extern "C" int GT4_GAME_ABI gt4_run_wear(void)
{
    std::lock_guard guard(g_raceLock);
    return std::max(g_race.wear, 1000);
}

// its grid: how many cars it has (0: this is no run's race), and the player's place in it from 0
extern "C" int GT4_GAME_ABI gt4_run_cars(const char* label)
{
    if (!label || strncmp(label, kSeries, strlen(kSeries)) || !hal::RunOn())
        return 0;
    std::lock_guard guard(g_raceLock);
    return g_race.course ? g_race.cars : 0;
}
extern "C" int GT4_GAME_ABI gt4_run_place(void)
{
    std::lock_guard guard(g_raceLock);
    return std::clamp(g_race.start, 1, g_race.cars) - 1;
}
// its weather (RW_TIME_*, RW_SKY_*): false for a race that is not a run's. Rygar Edition's, whether that is on or not
bool hal::RunWeather(std::string_view label, int& time, int& sky)
{
    if (!label.starts_with(kSeries))
        return false;
    std::lock_guard guard(g_raceLock);
    time = g_race.hour, sky = g_race.sky;
    return true;
}
