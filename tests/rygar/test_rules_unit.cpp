// Rygar Edition's rules without the game: src/game/include/rygar_rules.h, src/hal/event_info.h, src/hal/rygar/scope.h,
// src/hal/rygar/road_map.h. tests/rygar/run_unit.sh builds and runs it; with a file of RACE's names (tools/specdb.py) as its
// argument it also checks what every event of the disc is.
#include "game/include/race_options.h"
#include "game/include/rygar_rules.h"
#include "hal/rygar/road_map.h"
#include "hal/rygar/road_place.h"
#include "hal/rygar/ground_map.h"
#include "hal/rygar/roofs.h"
#include "hal/rygar/casters.h"
#include "hal/rygar/day_paint.h"
#include "hal/rygar/head_lamps.h"
#include "hal/rygar/car_lamps.h"
#include "hal/rygar/lamp_heads.h"
#include "hal/rygar/lamp_models.h"
#include "hal/rygar/sun.h"
#include "hal/rygar/sunlight.h"
#include "hal/rygar/dealer_list.h"
#include "hal/rygar/forecast.h"
#include "hal/rygar/icons.h"
#include "hal/rygar/storm_sound.h"
#include "hal/rygar/circuit_prize.h"
#include "hal/rygar/circuit_data.h"
#include "hal/rygar/circuit_gates.h"
#include "hal/rygar/circuit_hall.h"
#include "hal/rygar/circuit_record.h"
#include "hal/rygar/clouds.h"
#include "hal/rygar/cup_model.h"
#include "hal/rygar/gadgets.h"
#include "hal/mod_switches.h"
#include "hal/engine_body.h"
#include "hal/engine_space.h"
#include "hal/rygar/scope.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <set>

static int g_bad = 0, g_done = 0;
#define CHECK(x) (g_done++, (x) ? void() : (void)(g_bad++, printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))
#define SAME(a, b) (g_done++, (a) == (b) ? void() : (void)(g_bad++, printf("%s:%d: %s is %lld, not %lld\n", __FILE__, __LINE__, #a, (long long)(a), (long long)(b))))
using namespace hal;

static void Payouts()
{
    SAME(rygar_prize(500, 0, 15), 800); // half up to 100 Cr, as 1.3.3
    SAME(rygar_prize(1000, 1, 15), 1500);
    SAME(rygar_prize(300, 2, 15), 500);
    SAME(rygar_prize(5000, 3, 15), 0);
    SAME(rygar_prize(5000, 5, 10), 0); // past third nothing, whatever the multiplier
    SAME(rygar_prize(5000, 0, 10), 5000);
    SAME(rygar_prize(0, 0, 30), 0);
    SAME(rygar_times(3000000, 15), 4500000); // Formula GT's bonus, too large for the race table's 16 bits
    SAME(rygar_times(6553500, 30), 19660500);
    for (int t = 10; t <= 30; t++)
        for (long long c = 0; c <= 20000; c += 100)
        {
            const long long p = rygar_times(c, t);
            CHECK(p % 100 == 0 && std::llabs(p * 10 - c * t) <= 500 && p >= c);
        }
}

static void Objects() // a pylon costs time the first time it is hit, by whomever
{
    char pylon[RYGAR_OBJECTS + 1];
    RygarKnocked k{};
    CHECK(!rygar_knocked(&k, &pylon[3])); // it still stood
    CHECK(rygar_knocked(&k, &pylon[3]));
    CHECK(!rygar_knocked(&k, &pylon[4]) && rygar_knocked(&k, &pylon[3]) && rygar_knocked(&k, &pylon[4]));
    k.count = 0; // another race
    for (int i = 0; i < RYGAR_OBJECTS; i++)
        CHECK(!rygar_knocked(&k, &pylon[i]));
    CHECK(!rygar_knocked(&k, &pylon[RYGAR_OBJECTS]) && k.count == RYGAR_OBJECTS); // (GT4 has no more; nothing is written past them)
    for (int i = 0; i < RYGAR_OBJECTS; i++)
        CHECK(rygar_knocked(&k, &pylon[i]));
}

static void Wheels()
{
    const auto run = [](const char* steps) { // four wheels a frame: In, Out, Air
        RygarWheelRule r{};
        int n = 0, side[4], k = 0;
        for (const char* c = steps; *c; c++)
            if (*c != ' ' && (side[k++] = *c == 'I' ? RYGAR_WHEEL_IN : *c == 'O' ? RYGAR_WHEEL_OUT : RYGAR_WHEEL_AIR, k == 4))
                n += rygar_wheels(&r, side), k = 0;
        return n;
    };
    SAME(run("IIII"), 0);
    SAME(run("OOOI"), 0);
    SAME(run("OOOO"), 1);
    SAME(run("OOOO OOOO OOOO"), 1); // once
    SAME(run("OOOO OOOI OOOO"), 2); // again after a wheel came back
    SAME(run("OOOO AAAA OOOO"), 1); // a jump out there does not arm it (1.3.3 did)
    SAME(run("IIII AAAA AAAA IIOO"), 0); // a jump from inside, landing half in
    SAME(run("IIII AAAA OOOO"), 1);                 // judged where it lands
    SAME(run("OOOI OOOA"), 0);                                 // the wheel in the air was inside
    SAME(run("OOOI OOAO"), 1);                                 // the one in the air was outside
    SAME(run("OOII AAOO"), 1);
    SAME(run("OOOO AAAI OOOO"), 2);
}

static double Drive(const std::vector<std::array<double, 3>>& velocities) // the hardest impact of a drive, a velocity a frame
{
    RygarImpact w{};
    double p[3] = { 100, 5, -200 }, most = 0;
    for (const auto& v : velocities)
    {
        float at[3];
        for (int i = 0; i < 3; i++)
            p[i] += v[i] / 60, at[i] = float(p[i]);
        most = std::max(most, rygar_impact(&w, at));
    }
    return most;
}
static std::vector<std::array<double, 3>> Stop(double from, double to, int frames) // slowing evenly along z
{
    std::vector<std::array<double, 3>> v(20, { 0, 0, from });
    for (int i = 1; i <= frames; i++)
        v.push_back({ 0, 0, from + (to - from) * i / frames });
    v.insert(v.end(), 20, { 0, 0, to });
    return v;
}
static void Impacts()
{
    const auto near_ = [](double a, double b) { return std::abs(a - b) < 0.05; };
    CHECK(near_(Drive(Stop(40, 40, 1)), 0));
    CHECK(near_(Drive(Stop(40, 0, 1)), 40 / 9.80665 / 0.1)); // a wall: all of 40 m/s in a tenth of a second
    CHECK(near_(Drive(Stop(40, 40 - 6 * 9.80665 * 0.1, 1)), 6));
    CHECK(Drive(Stop(60, 0, 300)) < 1.5); // hard braking, 5 s
    CHECK(Drive(Stop(4, 0, 1)) == 0);     // below 18 km/h
    CHECK(Drive(Stop(20, 60, 1)) <= 0);   // hit from behind
    std::vector<std::array<double, 3>> v(20, { 0, 0, 40 }); // hit from the side: 30 m/s across
    v.insert(v.end(), 20, { 30, 0, 40 });
    CHECK(near_(Drive(v), 0));
    v.assign(20, { 0, 0, 40 }); // put elsewhere: 900 m in a frame, then standing
    v.push_back({ 0, 0, 54000 });
    v.insert(v.end(), 20, { 0, 0, 0 });
    CHECK(near_(Drive(v), 0));
}

static void Events()
{
    const auto is = [](const char* code, Hall h, EventOrigin o, const char* series, int round) {
        const EventInfo e = EventOf(code);
        g_done++;
        if (e.hall != h || e.origin != o || e.series != series || e.round != round)
            g_bad++, printf("%s: hall %d, origin %d, %s round %d\n", code, int(e.hall), int(e.origin), e.series.c_str(), e.round);
    };
    is("am_sunday_0003", Hall::Beginner, EventOrigin::GT4, "am_sunday", 3);
    is("am_sunday_0000", Hall::Beginner, EventOrigin::GT4, "am_sunday", 0);
    is("jprjgtc_0011", Hall::Japanese, EventOrigin::GT4, "jprjgtc", 11);
    is("usrmuscle_old_0002", Hall::American, EventOrigin::GT4, "usrmuscle_old", 2);
    is("eur1000mile_0001", Hall::European, EventOrigin::GT4, "eur1000mile", 1);
    is("jp_toyota_vitz_0001", Hall::OneMake, EventOrigin::GT4, "jp_toyota_vitz", 1);
    is("rh_tahiti_maze_e_0001", Hall::Rally, EventOrigin::GT4, "rh_tahiti_maze_e", 1);
    is("am_zzs2fourcylx_0001", Hall::Beginner, EventOrigin::SpecII, "am_fourcyl", 1);
    is("jp_zzs2jgtc300x_0001", Hall::Japanese, EventOrigin::SpecII, "jp_jgtc300", 1);
    is("jp_zzs2honda_beatx_0001", Hall::OneMake, EventOrigin::SpecII, "jp_honda_beat", 1);
    is("am_zzmy_cupx_0001", Hall::Beginner, EventOrigin::ModEvent, "am_zzmy_cupx", 1);
    is("am_zzsynthx_0001", Hall::Beginner, EventOrigin::Synthesizer, "am_zzsynthx", 1);
    is("am_zzcb05x_0002", Hall::Beginner, EventOrigin::Builder, "am_zzcb05x", 2);
    is("sample_entry_6", Hall::None, EventOrigin::Arcade, "sample_entry_6", 0);
    for (const char* none : { "usl0a0001", "uslib0016", "usl0m0034", "sample_entry_1", "sample_timetrial", "photo_drive", "freerun", "s_sunday_b_0001", "mt400_testcourse", "", "_", "am__", "0001", "_0001", "a_0001" })
        CHECK(EventOf(none).origin == EventOrigin::None || printf("%s\n", none) < 0);

    const auto of = [](const char* c) { return EventOf(c); };
    CHECK(rygar::PayoutFor(of("en_nur24h_0001")) && !rygar::PayoutFor(of("de_audi_tt_0001")) && rygar::PayoutFor(of("am_zzcb05x_0002")) && rygar::PayoutFor(of("am_zzsynthx_0001")) && !rygar::PayoutFor(of("am_zzmy_cupx_0001")) && !rygar::PayoutFor(of("sample_entry_6")));
    CHECK(rygar::PenaltiesFor(of("de_audi_tt_0001")) && rygar::PenaltiesFor(of("sample_entry_6")) && rygar::PenaltiesFor(of("am_zzsynthx_0001")) && !rygar::PenaltiesFor(of("rh_icerace_e_0001")) && !rygar::PenaltiesFor(of("usl0m0034")));
    CHECK(rygar::QualifyingFor(of("pr_na_0001")) && !rygar::QualifyingFor(of("jp_honda_civic_0001")) && !rygar::QualifyingFor(of("am_zzmy_cupx_0001")) && rygar::QualifyingFor(of("am_zzsynthx_0001")) && rygar::QualifyingFor(of("am_zzcb05x_0002")) && rygar::QualifyingFor(of("am_zzcbe03x_0001")));
    for (const char* race : { "am_spider_0001", "pr_clubman_0002", "ex_gtallstar_1001", "en_nur24h_0001", "jprjapan_0502", "usrmuscle_0001", "eur1000mile_0400", "de_audi_tt_0303", "rh_capri_e_0001", "sample_entry_6", "sample_entry_2", "family", "am_zzsynthx_0001",
             "am_zzcb05x_0002", "am_zzmy_cupx_0001", "am_zzs2sixcylx_0001" })
        CHECK(rygar::TwoFilesFor(race) || printf("%s\n", race) < 0);
    CHECK(!rygar::TwoFilesFor("usl0a0001") && !rygar::TwoFilesFor("usl0m0034") && !rygar::TwoFilesFor(""));
    // whether it rolls: the player's or the cup's choice, else the course's; on Spec II's Valencia never
    CHECK(gt4_start_rolls(GT4_START_GAME, 1, 0, 1) && !gt4_start_rolls(GT4_START_GAME, 0, 0, 1) && gt4_start_rolls(GT4_START_ROLLING, 0, 0, 1) && !gt4_start_rolls(GT4_START_STANDING, 1, 0, 1));
    CHECK(!gt4_start_rolls(GT4_START_ROLLING, 0, 0, 0) && gt4_start_rolls(GT4_START_STANDING, 1, 0, 0) && !gt4_start_rolls(GT4_START_ROLLING, 1, 1, 1) && !gt4_start_rolls(GT4_START_GAME, 1, 1, 0));
    CHECK(gt4_start_free(2, 2, 0) && !gt4_start_free(2, 1, 0) && !gt4_start_free(2, 2, 1) && !gt4_start_free(1, 6, 0));
    CHECK(rygar::WearOffFor(of("am_zzs2wagonx_0001")) && !rygar::WearOffFor(of("pr_na_0001")) && !rygar::WearOffFor(of("am_zzmy_cupx_0001")));
    SAME(rygar::StartFor(of("am_sunday_0001")), 2);
    SAME(rygar::StartFor(of("am_zzs2fourcylx_0001")), 2);
    SAME(rygar::StartFor(of("am_spider_0001")), 1);
    SAME(rygar::StartFor(of("am_zzs2sixcylx_0001")), 1);
    SAME(rygar::StartFor(of("pr_na_0001")), 0);
    SAME(rygar::StartFor(of("am_zzcb05x_0002")), 0);
}

static void Disc(const char* file) // every event of the disc's RACE table
{
    std::ifstream in(file);
    std::set<std::string> none;
    int halls[16] = {}, n = 0;
    for (std::string code; std::getline(in, code); n++)
    {
        const EventInfo e = EventOf(code);
        halls[int(e.hall)]++;
        if (e.origin == EventOrigin::None)
            none.insert(code.substr(0, 4));
    }
    SAME(n, 709);
    SAME(halls[int(Hall::Beginner)], 34); // 4WD, FF, FR, MR, Sunday 5 each, K-Car, Pickup, Spider 3 each
    SAME(halls[int(Hall::Endurance)], 16);
    for (const std::string& f : none)
        if (!std::set<std::string>{ "usl0", "usli", "samp", "prev", "prac", "form", "fami", "free", "phot", "gt4m", "gt4s", "mt10", "mt40", "mtma", "s_ja", "s_su", "jpl0" }.count(f))
            g_bad++, printf("%s...: an event of no kind\n", f.c_str());
    printf("the disc's %d races: %d Beginner, %d Professional, %d Extreme, %d Endurance, %d Japanese, %d American, %d European, %d one-make, %d rally\n", n,
        halls[1], halls[2], halls[3], halls[4], halls[5], halls[6], halls[7], halls[8], halls[9]);
}

static void Roads() // a small course: a straight road of two triangles a square, a pit lane, a cut, a loose piece
{
    std::vector<float> v;
    std::vector<uint8_t> t, c;
    const auto strip = [&](float x, float z0, float z1, int squares, uint8_t type) {
        for (int i = 0; i < squares; i++)
        {
            const uint16_t base = uint16_t(v.size() / 4);
            const float a = z0 + (z1 - z0) * i / squares, b = z0 + (z1 - z0) * (i + 1) / squares;
            for (const auto& [px, pz] : { std::pair{ x, a }, { x + 8, a }, { x, b }, { x + 8, b } })
                for (const float f : { px, 0.0f, pz, 1.0f })
                    v.push_back(f);
            const uint16_t tri[2][3] = { { base, uint16_t(base + 1), uint16_t(base + 2) }, { uint16_t(base + 1), uint16_t(base + 3), uint16_t(base + 2) } };
            for (const auto& s : tri)
            {
                const uint8_t* p = reinterpret_cast<const uint8_t*>(s);
                t.insert(t.end(), p, p + 6);
                t.insert(t.end(), { type, 0, 0, 0, 0, 0 });
            }
        }
    };
    strip(0, 0, 400, 1, 0);      // 0, 1: the road
    strip(20, 100, 200, 1, 0);   // 2, 3: beside the boxes
    strip(-300, 0, 300, 20, 0);  // 4 to 43: another road, a cut
    strip(-10, 50, 60, 1, 3);    // 44, 45: grass
    strip(10, 380, 385, 1, 0);   // 46, 47: a small piece beside the road
    for (int i = 0; i < 10; i++)
    {
        float r[10] = {};
        r[3] = 4, r[5] = float(i * 40 + 5), r[9] = float(i * 40);
        const uint8_t* p = reinterpret_cast<const uint8_t*>(r);
        c.insert(c.end(), p, p + 40);
    }
    float boxes[24];
    for (int i = 0; i < 6; i++)
        boxes[i * 4] = 25, boxes[i * 4 + 1] = 0, boxes[i * 4 + 2] = float(110 + i * 8), boxes[i * 4 + 3] = 0;
    rygar::RoadMesh m{ c.data(), 10, v.data(), int(v.size() / 4), t.data(), int(t.size() / 12), boxes };
    const rygar::RoadMap r = rygar::MakeRoadMap(m);
    SAME(r.legal.size(), 48u);
    if (r.legal.size() == 48)
        CHECK(r.legal[0] && r.legal[1] && r.legal[2] && r.legal[3] && !r.legal[4] && !r.legal[43] && !r.legal[44] && r.legal[46] && r.legal[47]);
    boxes[0] = 90000;
    CHECK(rygar::MakeRoadMap(m).legal.empty());
}

static uint32_t Fnv(uint32_t h, const void* p, size_t n)
{
    for (const uint8_t* b = static_cast<const uint8_t*>(p); n--; b++)
        h = (h ^ *b) * 16777619u;
    return h;
}
// The plans of 1.3.3 themselves: check values made with the mod's own code (rygar_weather_plan.c) from the same numbers, 3000
// plans a kind, each looked at four times
static void Plans()
{
    static_assert(sizeof(RygarWeatherRow) == 64);
    static const uint32_t theirs[] = { 0x7A2EE247u, 0x730BB07Fu, 0xEADC7DE6u, 0x468582E7u, 0x6065B60Fu, 0x29512F58u, 0x5FB6F390u };
    static RygarWeatherPlan a;
    for (int kind = 1; kind < 8; kind++)
    {
        uint32_t h = 2166136261u, s = 1000u + uint32_t(kind);
        for (int k = 0; k < 3000; k++)
        {
            const uint32_t seed = rw_word(&s);
            const int month = int(rw_word(&s) % 12) + 1, day = int(rw_word(&s) % 28) + 1;
            const uint32_t ms = kind == RW_ENDURANCE ? (rw_word(&s) % 24 + 1) * 3600000u : rw_word(&s) % 5600000u;
            char label[] = "am_sunday_0001";
            label[13] = "1234"[k % 4];
            rygar_weather_plan(&a, label, kind, seed, 2005, month, day, ms, 1);
            h = Fnv(h, a.rows, 64 * size_t(a.count));
            for (int j = 0; j < 4; j++)
            {
                rygar_weather_at(&a, rw_word(&s) % (ms + 60000));
                const float along = rw_random(&s), v[3] = { rygar_weather_heavy(&a, along), rygar_weather_shower(&a.now, along), rygar_weather_wet_at(&a.now, along) };
                h = Fnv(Fnv(Fnv(h, &a.now, 64), v, 12), &a.lamps, 4);
            }
        }
        SAME(h, theirs[kind - 1]);
    }
}
// The ways before 5 stay what they were, down to the last bit: a replay made with one has only its seed. Check values from the header as
// it was before way 5, 400 races a way and kind
static void OldWays()
{
    static const uint32_t were[] = { 0xB83184CBu, 0x73FD434Bu, 0xEB4AD01Du, 0x89D2F16Cu };
    static RygarWeatherPlan a;
    for (int way = 1; way < 5; way++)
    {
        uint32_t h = 2166136261u, s = 77;
        for (int k = 0; k < 2800; k++)
        {
            const uint32_t seed = rw_word(&s), ms = rw_word(&s) % 5600000u;
            const int month = int(rw_word(&s) % 12) + 1, day = int(rw_word(&s) % 28) + 1, time = k % 9 ? 0 : int(k % 6), sky = k % 11 ? 0 : int(k % 7);
            rygar_weather_plan(&a, "", k % 7 + 1, seed, 2005, month, day, ms, 1);
            a.way = way;
            if (way >= 3)
                rygar_weather_clear(&a);
            rygar_weather_choose(&a, time, sky);
            for (int j = 0; j < 4; j++)
            {
                const uint32_t at = rw_word(&s) % (ms + 60000);
                RygarGrip g;
                rygar_weather_at(&a, at), rygar_weather_grip(&a, at, &g);
                const float along = rw_random(&s), v[6] = { a.wet_out, a.wet_in, a.cover_out, a.cover_in, rygar_weather_precip_shower(&a, along), g.wet };
                const float weight = rw_random(&s), white = rw_random(&s); // (not among the arguments: compilers take those in their own order)
                const int ground = rygar_weather_ground(&a, &g, along, weight, white, 0);
                h = Fnv(Fnv(Fnv(Fnv(h, &a.now, 64), v, 24), &ground, 4), &a.lamps, 4);
            }
        }
        SAME(h, were[way - 1]);
    }
}

// Way 5 (rygar_climate.h): a sky without steps, and a ground that fills and dries
namespace climate
{
constexpr float kLap = 5000;
struct Course // a round one
{
    float x[RW_CELLS], z[RW_CELLS];
    Course()
    {
        for (int i = 0; i < RW_CELLS; i++)
            x[i] = kLap / 6.2831853f * std::cos((float(i) + .5f) / RW_CELLS * 6.2831853f), z[i] = kLap / 6.2831853f * std::sin((float(i) + .5f) / RW_CELLS * 6.2831853f);
    }
} const course;
RygarWeatherSeed Seed(int kind, uint32_t seed, int month = 7, unsigned minutes = 14, int time = 0, int sky = 0)
{
    RygarWeatherSeed s{};
    s.seed = seed, s.duration_ms = minutes * 60000, s.year = 2005, s.category = uint8_t(kind), s.month = uint8_t(month), s.day = 5, s.odds = 10, s.time = uint8_t(time), s.sky = uint8_t(sky), s.way = 5;
    return s;
}
RygarWeatherPlan Steady(float falls, float degrees, float scatter = 0) // as if it had begun with the race, everywhere alike
{
    static RygarWeatherPlan p;
    const RygarWeatherSeed s = Seed(RW_EXTREME, 9, 7, 60, RW_TIME_NIGHT, RW_SKY_RAIN);
    rygar_weather_make(&p, &s);
    RygarClimate& c = p.climate;
    c.front[0] = { 0, 1, 3e8f, 3.1e8f, falls }, c.degrees = degrees, c.swing = 0, c.scatter = scatter, c.size = 850, c.gaps = .3f, c.shower_seed = 5;
    return p;
}
struct Surface // of so many places all over the road, how many are how
{
    float film = 0, soaked = 0, puddles = 0, white = 0, grip = 0; // means and shares
};
Surface Look(const RygarGround& g, float degrees = 15, float speed = 35, float aside = 4)
{
    Surface r;
    uint32_t s = 3;
    constexpr int n = 4000;
    for (int i = 0; i < n; i++)
    {
        float cell[5];
        RygarSpot at;
        RygarHold h;
        rygar_ground_cell(&g, rw_random(&s), cell);
        const float x = rw_random(&s) * 3000, z = rw_random(&s) * 3000;
        rygar_climate_spot(cell, x, z, aside, 1, 7, &at);
        rygar_climate_hold(&at, degrees, speed, .62f, .45f, &h);
        r.film += at.film / n, r.soaked += float(rygar_climate_soaked(at.film) > .9f) / n, r.puddles += float(at.pool > .5f) / n, r.white += float(at.white > .5f) / n, r.grip += h.left / n;
    }
    return r;
}
}
static void Climates()
{
    using namespace climate;
    static RygarWeatherPlan p;
    static RygarGround g, other;
    const auto go = [](RygarGround& to, const RygarWeatherPlan& of, uint32_t ms) { rygar_ground_go(&to, &of, ms, course.x, course.z); };
    // Every race, all through it: nothing jumps, and nothing leaves its range
    uint32_t s = 12;
    for (int k = 0; k < 350; k++)
    {
        const int kind = k % 7 + 1, month = int(rw_word(&s) % 12) + 1;
        const RygarWeatherSeed seed = Seed(kind, rw_word(&s), month, kind == RW_ENDURANCE ? 240 : 12);
        rygar_weather_make(&p, &seed);
        const bool slow = kind == RW_ENDURANCE;
        RygarWeatherRow was = p.now;
        bool fell = false, still = true;
        for (uint32_t ms = 0; ms <= seed.duration_ms; ms += slow ? 1000 : 200)
        {
            rygar_weather_at(&p, ms);
            const RygarWeatherRow& r = p.now;
            CHECK(r.clouds >= 0 && r.clouds <= 2 && r.rain >= 0 && r.snow >= 0 && r.rain + r.snow <= 1.0001f && r.fog >= 0 && r.fog <= 1);
            CHECK(std::abs(r.rain - was.rain) + std::abs(r.snow - was.snow) < .02f && std::abs(r.clouds - was.clouds) < .02f && std::abs(r.fog - was.fog) < .01f && std::abs(r.minute - was.minute) < .25f);
            CHECK(!(r.rain + r.snow > .05f) || r.clouds > 1); // (it falls from clouds)
            fell |= r.rain + r.snow > 0, still &= r.minute == was.minute || ms == 0;
            was = r;
        }
        CHECK(kind != RW_BEGINNER || !fell);
        CHECK(!still); // (the clock goes in every race)
    }
    // The same from every compiler: a replay goes from one computer to another
    {
        uint32_t h = 2166136261u, w = 31;
        for (int k = 0; k < 2100; k++)
        {
            const uint32_t word = rw_word(&w);
            const RygarWeatherSeed seed = Seed(k % 7 + 1, word, k % 12 + 1, k % 7 + 1 == RW_ENDURANCE ? 240 : 12);
            rygar_weather_make(&p, &seed);
            h = Fnv(Fnv(h, p.climate.front, sizeof p.climate.front), &p.climate.degrees, 4);
        }
        SAME(h, 2574576337u);
    }
    // How often: near to what the ways before had, and in most of those races it begins or ends
    const auto often = [&](int kind, unsigned minutes, int least, int most, int turns) {
        int falls = 0, turn = 0;
        uint32_t s = 5;
        for (int k = 0; k < 1500; k++)
        {
            const RygarWeatherSeed seed = Seed(kind, rw_word(&s), 7, minutes);
            rygar_weather_make(&p, &seed);
            int wet = 0;
            for (uint32_t i = 0; i <= 60; i++)
                rygar_weather_at(&p, seed.duration_ms / 60 * i), wet += p.now.rain > .005f;
            falls += wet > 0, turn += wet > 0 && wet < 61;
        }
        const int percent = falls * 100 / 1500, changes = turn * 100 / std::max(falls, 1);
        CHECK((percent >= least && percent <= most && changes >= turns) || printf("kind %d: it rains in %d%% of the races, and changes in %d%% of those\n", kind, percent, changes) < 0);
    };
    often(RW_LIGHT, 6, 31, 43, 80), often(RW_LIGHT_A, 8, 48, 62, 80), often(RW_LIGHT_IB, 8, 72, 90, 50), often(RW_LIGHT_IA, 12, 88, 99, 65), often(RW_EXTREME, 14, 57, 73, 90), often(RW_ENDURANCE, 1440, 57, 73, 90);
    // The ground is the same however the frames fall
    for (const uint32_t seed : { 13u, 58u, 100u })
    {
        const RygarWeatherSeed one = Seed(RW_EXTREME, seed, seed == 100 ? 1 : 7);
        rygar_weather_make(&p, &one);
        g = {}, other = {};
        for (uint32_t ms = 0; ms <= 300000; ms += 17)
            go(g, p, ms);
        go(other, p, 299999);
        go(g, p, 299999);
        CHECK(!memcmp(&g, &other, sizeof g) && g.most_wet > 0);
        go(g, p, 100000), go(other = {}, p, 100000); // (and one that goes back begins again)
        CHECK(!memcmp(&g, &other, sizeof g));
    }
    // It never floods in seconds, and a drizzle not at all
    const auto after = [&](float falls, float degrees, uint32_t seconds) {
        const RygarWeatherPlan of = Steady(falls, degrees);
        g = {}, go(g, of, seconds * 1000);
        return Look(g, degrees);
    };
    CHECK(after(.3f, 15, 10).soaked < .01f && after(.3f, 15, 10).film > .05f);
    CHECK(after(1, 15, 10).soaked < .10f);
    CHECK(after(.10f, 15, 1800).soaked < .02f && after(.10f, 15, 1800).puddles < .03f);
    CHECK(after(.30f, 15, 60).puddles < .03f && after(.30f, 15, 1800).puddles < .15f);
    CHECK(after(.95f, 15, 600).soaked > .95f && after(.95f, 15, 600).puddles > .35f);
    {
        float last = 1.01f;
        int kinds = 0;
        for (const float falls : { .05f, .10f, .15f, .2f, .3f, .4f, .55f, .75f, 1.0f }) // each worse than the one before
        {
            const Surface r = after(falls, 15, 900);
            CHECK(r.grip < last);
            kinds += last - r.grip > .01f, last = r.grip;
        }
        CHECK(kinds >= 8);
    }
    CHECK(after(.10f, 15, 900).grip > .85f); // light rain is easier than it was (a wet road all over: .67)
    CHECK(after(.95f, 15, 900).grip > .50f && after(.95f, 15, 900).grip < .62f); // a storm about as hard (.58)
    // It dries again, the racing line first where cars drive, the hollows last
    {
        RygarWeatherPlan of = Steady(.5f, 15);
        of.climate.front[0].ease = 300000, of.climate.front[0].gone = 360000;
        g = {};
        for (uint32_t ms = 0; ms <= 560000; ms += 500)
        {
            for (int i = 0; ms > 0 && ms % 20000 == 0 && i < RW_CELLS / 2; i++) // six cars every 20 s, over half of the lap
                g.passed[i] = 6;
            go(g, of, ms);
        }
        CHECK(g.line[50] < .6f * g.wet[50] && g.line[200] > .85f * g.wet[200] && g.pool[200] > g.wet[200]);
        go(g, of, 1500000);
        CHECK(g.most_wet == 0 && g.most_snow == 0 && Look(g).grip > .9999f); // and is as if nothing had been
    }
    // Showers: soft at their edges (they went from nothing to all in 1.5 % of a lap), dry between, and they come along
    {
        const RygarWeatherPlan of = Steady(.6f, 15, 1);
        int dry = 0, hard = 0, moves = 0;
        for (int i = 0; i < 20000; i++)
        {
            const float x = float(i % 200) * 40, z = float(i / 200) * 80, a = rygar_climate_shower(&of.climate, x, z, 0), b = rygar_climate_shower(&of.climate, x + 10, z, 0);
            CHECK(a >= 0 && a <= RW_SHOWER_MOST && std::abs(a - b) < .10f);
            dry += a == 0, hard += a > 1, moves += std::abs(a - rygar_climate_shower(&of.climate, x, z, 120000)) > .1f;
        }
        CHECK(dry > 1000 && hard > 1000 && moves > 6000);
    }
    // By how cold it is: rain, sleet, snow. Snow lies beside the road first, then on it, and more of it all the time
    {
        const auto share = [](float degrees) { static RygarWeatherPlan of; of = Steady(.6f, degrees); rygar_weather_at(&of, 60000); return of.now.snow / (of.now.rain + of.now.snow); };
        CHECK(share(5) == 0 && share(-3) == 1 && share(1) > .2f && share(1) < .8f);
        const float beside = (after(.4f, -3, 60), g.mean_beside), road = g.mean_snow;
        CHECK(beside > 1.3f * road && road > .01f);
        const float a = after(.4f, -3, 60).white, b = after(.4f, -3, 120).white, c = after(.4f, -3, 400).white;
        CHECK(a < .10f && b > .2f && b < .9f && c > .95f);
        CHECK(after(.12f, -3, 300).white < .7f); // (and a little snow takes its time)
        CHECK(after(.4f, 1.6f, 900).white < .1f && g.mean_wet > .2f); // (sleet melts on the road: a wet one)
        CHECK(after(.4f, -8, 400).grip < after(.4f, -2, 400).grip && after(.4f, -2, 400).grip < .5f);
    }
    // A wheel that goes from any ground to any other: what is left of its grip changes little by little
    {
        const float dry = 1;
        for (int kind = 0; kind < 3; kind++) // film, puddle, snow
        {
            float last = dry;
            int ground = RYGAR_DRY;
            for (int i = 0; i <= 1000; i++)
            {
                const float a = float(i) / 1000;
                RygarSpot at{ kind == 0 ? a * 3 : kind == 1 ? .5f : .3f * a, kind == 1 ? a : 0, kind == 2 ? a : 0 };
                RygarHold h;
                rygar_climate_hold(&at, -8, 60, .62f, .45f, &h);
                CHECK(h.left > .15f && h.left <= 1 && h.loose >= 0 && h.loose <= 1 && (i == 0 || std::abs(h.left - last) < .006f));
                CHECK(h.ground >= ground); // (dry, wet, white: each once)
                last = h.left, ground = h.ground;
            }
            CHECK(kind != 2 || ground == RYGAR_ICE), CHECK(kind != 0 || ground == RYGAR_WET);
        }
    }
    // The first Sunday Cup is as it was: a dry one, a dry one, and rain that is hard on the second half of the lap. Its road is full of it
    for (int race = 1; race <= 3; race++)
    {
        RygarWeatherSeed one = Seed(RW_BEGINNER, 5);
        one.sunday = uint8_t(race);
        rygar_weather_make(&p, &one);
        rygar_weather_at(&p, 1000);
        g = {}, go(g, p, 1000);
        CHECK(int(p.now.minute) / 60 == (race == 1 ? 5 : race == 2 ? 19 : 12) && (p.now.rain > 0) == (race == 3) && (g.most_wet > 0) == (race == 3));
        CHECK(race != 3 || (g.wet[200] > 2 && g.wet[60] < .8f && g.wet[60] > .3f));
    }
    // Arcade's choices: that sky from the grid, and it stays
    for (int sky = 1; sky < RW_SKIES; sky++)
    {
        const RygarWeatherSeed one = Seed(RW_EXTREME, 99, 7, 22, RW_TIME_NOON, sky);
        rygar_weather_make(&p, &one);
        for (const uint32_t ms : { 0u, 700000u })
        {
            rygar_weather_at(&p, ms), go(g = {}, p, ms);
            CHECK((p.now.rain > 0) == (sky == RW_SKY_RAIN || sky == RW_SKY_STORM) && (p.now.snow > 0) == (sky == RW_SKY_SNOW) && (p.now.fog > .4f) == (sky == RW_SKY_FOG) && p.now.minute == 750);
            CHECK((g.most_wet > 0) == (sky == RW_SKY_RAIN || sky == RW_SKY_STORM) && (g.mean_snow > .5f) == (sky == RW_SKY_SNOW) && (p.now.clouds < .1f) == (sky == RW_SKY_CLEAR));
        }
        CHECK(rygar_climate_noises(&p) == (sky == RW_SKY_RAIN || sky == RW_SKY_STORM ? 4 : sky == RW_SKY_SNOW ? 12 : 0));
    }
}
// The odds, what a plan never does, the seasons, Arcade's choices
static void Weathers()
{
    static RygarWeatherPlan a, b;
    const auto wetShare = [&](int kind, float odds, int month, int* snowed = nullptr) {
        uint32_t s = 77;
        int falls = 0;
        const int n = 4000;
        for (int k = 0; k < n; k++)
        {
            rygar_weather_plan(&a, "pr_x_0001", kind, rw_word(&s), 2005, month, 10, 1200000, odds);
            bool fell = false;
            for (int i = 0; i < a.count; i++)
            {
                const RygarWeatherRow& r = a.rows[i];
                fell |= r.rain > 0 || r.snow > 0;
                if (snowed)
                    *snowed += r.snow > 0;
                if (!(r.rain >= 0 && r.rain <= 1 && r.snow >= 0 && r.snow <= 1 && r.wet >= 0 && r.wet <= 1 && r.cover >= 0 && r.cover <= 1 && r.fog >= 0 && r.fog <= 1 && r.clouds >= 0 && r.clouds <= 2) || (r.rain > 0 && r.snow > 0) || (r.wet > 0 && r.cover > 0))
                    return -1.0;
                if (i && (r.at_ms <= a.rows[i - 1].at_ms || r.minute < a.rows[i - 1].minute))
                    return -2.0;
            }
            falls += fell;
        }
        return double(falls) / n;
    };
    for (const int kind : { RW_LIGHT, RW_LIGHT_A, RW_LIGHT_IB, RW_LIGHT_IA, RW_EXTREME, RW_ENDURANCE })
    {
        const double never = wetShare(kind, 0, 5), half = wetShare(kind, .5f, 5), normal = wetShare(kind, 1, 5), twice = wetShare(kind, 2, 5);
        CHECK(never == 0 && half > .05 && half < normal && normal < twice || printf("kind %d: %.2f %.2f %.2f %.2f\n", kind, never, half, normal, twice) < 0);
    }
    CHECK(wetShare(RW_BEGINNER, 2, 5) == 0); // Beginner's races are dry, whatever the odds
    int summer = 0, winter = 0;
    wetShare(RW_LIGHT_A, 1, 7, &summer), wetShare(RW_LIGHT_A, 1, 1, &winter);
    CHECK(summer == 0 && winter > 1000);
    rygar_weather_plan(&a, "am_sunday_0003", RW_BEGINNER, 5, 2005, 5, 5, 0, 1);
    CHECK(a.now.rain > .17f && a.heavy_rain > .8f && a.sheltered && rygar_weather_heavy(&a, .25f) == 0 && rygar_weather_heavy(&a, .75f) == 1);
    rygar_weather_plan(&a, "am_sunday_0003", RW_BEGINNER, 5, 2005, 5, 5, 0, 0);
    CHECK(a.now.rain == 0 && a.now.wet == 0 && a.heavy_rain == 0);
    // Arcade's choices: the hour stands still, the sky is what was asked for; without any the seed's own
    for (int time = 0; time < RW_TIMES; time++)
        for (int sky = 0; sky < RW_SKIES; sky++)
        {
            rygar_weather_plan(&a, "sample_entry_6", RW_EXTREME, 99, 2005, 5, 5, 1320000, 1);
            b = a;
            rygar_weather_choose(&a, time, sky);
            if (!time && !sky)
                CHECK(!memcmp(&a, &b, sizeof a));
            const float at0 = a.now.minute;
            rygar_weather_at(&a, 700000);
            CHECK(!time || a.now.minute == at0);
            CHECK(!sky || ((a.now.rain > 0) == (sky == RW_SKY_RAIN || sky == RW_SKY_STORM) && (a.now.snow > 0) == (sky == RW_SKY_SNOW) && (a.now.fog > .5f) == (sky == RW_SKY_FOG)));
            if (time == RW_TIME_NIGHT)
                CHECK(a.lamps && rygar_weather_night(a.now.minute) == 1);
            if (time == RW_TIME_NOON && sky != RW_SKY_FOG && sky)
                CHECK(!a.lamps && rygar_weather_night(a.now.minute) == 0);
        }
    // Clear means no cloud since way 3; a replay from before keeps the few it had
    for (const int way : { 2, 3 })
    {
        rygar_weather_plan(&a, "sample_entry_6", RW_EXTREME, 99, 2005, 5, 5, 1320000, 1);
        a.way = way;
        rygar_weather_choose(&a, RW_TIME_NOON, RW_SKY_CLEAR);
        CHECK((a.now.clouds == 0) == (way == 3));
    }
    // Three dry races in ten have no cloud at all, and nothing but the clouds is changed by it; none goes where something falls or is about to
    for (int kind = RW_BEGINNER; kind <= RW_LIGHT_IA; kind++)
    {
        uint32_t s = 78;
        int dry = 0, clear = 0;
        for (int k = 0; k < 20000; k++)
        {
            rygar_weather_plan(&a, "pr_x_0001", kind, rw_word(&s), 2005, 5, 10, 1200000, 1);
            b = a;
            rygar_weather_clear(&a);
            const auto falls = [&](int i) { return i < a.count && a.rows[i].rain + a.rows[i].snow > 0; };
            bool fell = false, cloud = false;
            for (int i = 0; i < a.count; i++)
            {
                fell |= falls(i), cloud |= a.rows[i].clouds > 0;
                CHECK(a.rows[i].clouds == b.rows[i].clouds || (a.rows[i].clouds == 0 && !falls(i) && !falls(i + 1)));
                b.rows[i].clouds = a.rows[i].clouds;
            }
            CHECK(!memcmp(a.rows, b.rows, sizeof a.rows) && a.lamps == b.lamps);
            dry += !fell, clear += !fell && !cloud;
        }
        CHECK(dry < 1000 || std::abs(double(clear) / dry - RW_CLEAR) < .05 || printf("kind %d: %d of %d\n", kind, clear, dry) < 0);
    }
    // The sun: seen by day, gone from dusk to dawn and behind weather, and never at once
    const auto sun = [](float minute, float clouds, float fog, float rain, float snow) {
        RygarWeatherRow r = {};
        r.minute = minute, r.clouds = clouds, r.fog = fog, r.rain = rain, r.snow = snow;
        return rygar_weather_sun(&r);
    };
    for (int m = 0; m < 2880; m++)
    {
        const float s = sun(float(m), .3f, 0, 0, 0), next = sun(float(m + 1), .3f, 0, 0, 0);
        const int day = m % 1440;
        CHECK(s >= 0 && s <= 1 && std::abs(next - s) < .03f);
        CHECK(day >= 1110 || day < 360 ? s == 0 : day < 440 || day > 1050 || s == 1); // (none from 18:30 to 06:00, all of it from 07:20 to 17:30)
        CHECK(sun(float(m), 2, 0, 0, 0) == 0 && sun(float(m), 0, 1, 0, 0) == 0 && sun(float(m), 0, 0, .3f, 0) == 0 && sun(float(m), 0, 0, 0, .3f) == 0);
    }
    // Grip: 1.3.3's table, from full at the start to the worst after many minutes
    RygarGrip g;
    a = {};
    a.month = 1, a.day = 10, a.now.rain = 1, a.now.snow = 1;
    rygar_weather_grip(&a, 0, &g);
    CHECK(g.wet == 1 && g.snow == 1 && g.ice == .70f);
    rygar_weather_grip(&a, 120000, &g);
    CHECK(std::abs(g.wet - .86f) < 1e-5f);
    rygar_weather_grip(&a, 180000, &g);
    CHECK(std::abs(g.snow - .90f) < 1e-5f && std::abs(g.ice - .575f) < 1e-5f && std::abs(g.ice_cover - .29f) < 1e-5f);
    // The ground: snow before water, ice in the innermost of the snow, a roof only where the plan asks for it
    a.now.cover = .5f, a.now.wet = 0, a.now.rain = 0;
    CHECK(rygar_weather_ground(&a, &g, 0, .9f, .10f, 0) == RYGAR_ICE && rygar_weather_ground(&a, &g, 0, .9f, .4f, 0) == RYGAR_SNOW && rygar_weather_ground(&a, &g, 0, .1f, .6f, 0) == RYGAR_DRY);
    a.now.cover = 0, a.now.wet = .5f;
    CHECK(rygar_weather_ground(&a, &g, 0, .4f, 0, 1) == RYGAR_WET && rygar_weather_ground(&a, &g, 0, .6f, 0, 0) == RYGAR_DRY);
    a.sheltered = 1;
    CHECK(rygar_weather_ground(&a, &g, 0, .4f, 0, 1) == RYGAR_DRY);
    // The way of the game now (2): GT4's own wet road and snow carry the loss, these numbers go round it, all from the start
    a = {};
    a.way = 2, a.month = 7, a.now.rain = .2f, a.now.wet = 1, a.now.cover = 0;
    rygar_weather_grip(&a, 0, &g);
    const float light = g.wet;
    a.now.rain = 1, a.now.snow = 1;
    rygar_weather_grip(&a, 0, &g);
    CHECK(light > g.wet && std::abs(g.wet - .92f) < 1e-5f && std::abs(g.snow - .64f) < 1e-5f && g.ice < g.snow);
    CHECK(rygar_weather_ground(&a, &g, 0, .4f, 0, 0) == RYGAR_WET && rygar_weather_ground(&a, &g, 0, .4f, 0, RYGAR_ROOF_LISTED) == RYGAR_WET);
    CHECK(rygar_weather_ground(&a, &g, 0, .4f, 0, RYGAR_ROOF) == RYGAR_DRY); // under a roof of the course: dry
    a.now.cover = 1;
    CHECK(rygar_weather_ground(&a, &g, 0, .4f, .5f, 0) == RYGAR_SNOW && rygar_weather_ground(&a, &g, 0, .4f, .5f, RYGAR_ROOF) == RYGAR_DRY);
    // Way 4: puddles and snow only form where precipitation actually falls; pre-existing puddles/snow at t=0 may sit outside the shower and only dry
    {
        for (const int is_snow : { 0, 1 })
        {
            for (const int mode : { RW_ALL, RW_SECTOR, RW_PATCHES })
            {
                // 1) Starts dry, then localized rain/snow starts in row 1: outside the shower stays strictly dry!
                a = {};
                a.way = 4, a.count = 2, a.month = is_snow ? 1 : 6, a.day = 15;
                a.rows[0].at_ms = 0, a.rows[0].minute = 720, a.rows[0].ground_mode = mode, a.rows[0].air_mode = mode;
                a.rows[0].ground_seed = 0x12345678u, a.rows[0].air_seed = 0xA0004000u; // size = 0.625 (>= 0.5: localized in RW_ALL too)
                a.rows[1] = a.rows[0];
                a.rows[1].at_ms = 60000, a.rows[1].transition_ms = 60000;
                if (is_snow)
                    a.rows[1].snow = .5f, a.rows[1].cover = mode == RW_ALL ? 1.0f : mode == RW_SECTOR ? .5f : .15f;
                else
                    a.rows[1].rain = .5f, a.rows[1].wet = mode == RW_ALL ? 1.0f : mode == RW_SECTOR ? .5f : .15f;
                rygar_weather_at(&a, 60000);
                rygar_weather_grip(&a, 60000, &g);
                float s0 = 0, sl = 1;
                CHECK(rygar_weather_shower_span(&a, &s0, &sl) == 1 && sl > .1f && sl < .9f);
                const float inside = rw_wrap(s0 + sl * .5f), outside = rw_wrap(s0 + sl + (1 - sl) * .5f);
                CHECK(rygar_weather_precip_shower(&a, inside) > .99f && rygar_weather_precip_shower(&a, outside) == 0.0f);
                CHECK(rygar_weather_ground(&a, &g, inside, .30f, .30f, 0) == (is_snow ? RYGAR_SNOW : RYGAR_WET));
                if (is_snow)
                    CHECK(rygar_weather_ground(&a, &g, inside, .05f, .05f, 0) == RYGAR_ICE);
                CHECK(rygar_weather_ground(&a, &g, outside, .01f, .01f, 0) == RYGAR_DRY);

                // 2) Starts with pre-existing puddles/snow (dry sky) in RW_PATCHES/RW_ALL, then localized shower begins:
                //    pre-existing puddles/snow exist at t=0, and outside the shower they never increase!
                if (mode != RW_SECTOR)
                {
                    a.rows[0].wet = is_snow ? 0.0f : .18f;
                    a.rows[0].cover = is_snow ? .18f : 0.0f;
                    rygar_weather_at(&a, 0);
                    const float out0 = is_snow ? a.cover_out : a.wet_out;
                    const float in0 = is_snow ? a.cover_in : a.wet_in;
                    CHECK(std::abs(out0 - .18f) < 1e-4f);
                    CHECK(mode != RW_PATCHES || std::abs(in0 - .18f) < 1e-4f); // no telepathic pre-soaking before rain falls
                    rygar_weather_at(&a, 60000);
                    const float out1 = is_snow ? a.cover_out : a.wet_out;
                    const float in1 = is_snow ? a.cover_in : a.wet_in;
                    CHECK(out1 <= out0 + 1e-5f); // never grows where it is not raining/snowing
                    CHECK(in1 > out0);           // accumulates inside the shower
                }
            }
        }
        // Row-0 localized RW_ALL snow stays dry outside the shower outside December week, and stays full-course during Dec 22..28
        for (const int dec : { 0, 1 })
        {
            a = {};
            a.way = 4, a.count = 1, a.month = dec ? 12 : 1, a.day = dec ? 25 : 15;
            a.rows[0].minute = 720, a.rows[0].ground_mode = RW_ALL, a.rows[0].air_mode = RW_ALL;
            a.rows[0].ground_seed = 0x12345678u, a.rows[0].air_seed = 0xA0004000u;
            a.rows[0].snow = .4f, a.rows[0].cover = 1.0f;
            rygar_weather_at(&a, 0);
            rygar_weather_grip(&a, 0, &g);
            float s0 = 0, sl = 1;
            CHECK(rygar_weather_shower_span(&a, &s0, &sl) == 1);
            const float out = rw_wrap(s0 + sl + (1 - sl) * .5f);
            CHECK((rygar_weather_ground(&a, &g, out, .3f, .3f, 0) >= RYGAR_SNOW) == (dec != 0));
        }
        // Seasonal daylight & twilight alignment (way 4)
        float sr_jun, ss_jun, sr_dec, ss_dec, sr_eq, ss_eq;
        rygar_weather_daylight(6, 21, &sr_jun, &ss_jun);
        rygar_weather_daylight(12, 21, &sr_dec, &ss_dec);
        rygar_weather_daylight(0, 0, &sr_eq, &ss_eq);
        CHECK(sr_jun < sr_eq - 50.0f && ss_jun > ss_eq + 50.0f);
        CHECK(sr_dec > sr_eq + 50.0f && ss_dec < ss_eq - 50.0f);
        CHECK(rygar_weather_warm_at(sr_eq, sr_eq, ss_eq) > .99f && rygar_weather_warm_at(ss_eq, sr_eq, ss_eq) > .99f);
        CHECK(rygar_weather_night_at(750.0f, sr_dec, ss_dec) == 0.0f && rygar_weather_night_at(1380.0f, sr_jun, ss_jun) == 1.0f);
    }
    // the game's surfaces for it: asphalt, kerbs, paint; grass and gravel stay what they are, a wet course's road too
    CHECK(rygar_weather_surface(0, RYGAR_WET) == 20 && rygar_weather_surface(1, RYGAR_WET) == 21 && rygar_weather_surface(9, RYGAR_WET) == 22);
    for (const int ground : { RYGAR_DRY, RYGAR_WET, RYGAR_SNOW, RYGAR_ICE })
        for (const int own : { 2, 3, 4, 20, 21, 22 })
            SAME(rygar_weather_surface(own, ground), own);
    CHECK(rygar_weather_surface(0, RYGAR_DRY) == 0 && rygar_weather_surface(0, RYGAR_SNOW) == 5 && rygar_weather_surface(1, RYGAR_ICE) == 5);
    // A field of patches or of the 64 m kind covers about its share of the ground, and is seamless over 0
    for (const int mode : { RW_ALL, RW_PATCHES })
    {
        int below = 0, n = 0;
        for (float x = -3000; x < 3000; x += 37)
            for (float z = -3000; z < 3000; z += 41)
                below += rygar_weather_region(x, z, 0, mode, 1234) < .5f, n++;
        CHECK(std::abs(double(below) / n - .5) < .05);
        for (float x = -20; x < 20; x += .25f)
            CHECK(std::abs(rygar_weather_region(x, 3, 0, mode, 9) - rygar_weather_region(x + .001f, 3, 0, mode, 9)) < .01f);
    }
    // Which race has which weather
    const auto of = [](const char* c) { return rygar::WeatherFor(EventOf(c)); };
    SAME(of("am_sunday_0001").category, RW_BEGINNER);
    SAME(of("ex_dream_0001").category, RW_EXTREME);
    SAME(of("en_nur24h_0001").category, RW_ENDURANCE);
    SAME(of("en_nur24h_0001").minutes, 1440);
    SAME(of("en_fuji1000_0001").laps, 228);
    SAME(of("jp_honda_typer_0001").category, RW_LIGHT_IB);
    SAME(of("am_zzs2fourcylx_0001").category, RW_BEGINNER);
    SAME(of("rh_icerace_e_0001").category, RW_NONE);
    SAME(of("usl0a0001").category, RW_NONE);
    CHECK(of("sample_entry_6").anyDay && of("am_zzsynthx_0001").anyDay && !of("am_zzcb05x_0002").anyDay && of("am_zzcb05x_0002").category != RW_NONE);
}
// How far round the lap the triangles of a ring are: 1000 m in 20 posts, the line at angle 0
static void Places()
{
    std::vector<float> v;
    std::vector<uint8_t> t, c;
    const double radius = 1000 / (2 * 3.14159265358979);
    const auto put = [](std::vector<uint8_t>& to, const void* p, size_t n) { to.insert(to.end(), static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n); };
    for (int i = 0; i < 200; i++)
        for (const double r : { radius - 5, radius + 5 })
            for (const double f : { r * std::cos(i * 6.283185307 / 200), 3.0, r * std::sin(i * 6.283185307 / 200), 1.0 })
                v.push_back(float(f));
    for (int i = 0; i < 200; i++)
        for (int half = 0; half < 2; half++)
        {
            const uint16_t a = uint16_t(i * 2), b = uint16_t((i * 2 + 2) % 400), k[3] = { uint16_t(a + half), uint16_t(half ? b + 1 : a + 1), b };
            const uint8_t rest[6] = { uint8_t(i % 2 ? 0 : 3), 0, 0, 0, 0, 0 };
            put(t, k, 6), put(t, rest, 6);
        }
    for (int i = 0; i <= 20; i++)
    {
        const float r[10] = { 0, 0, 0, float(radius * std::cos(i * 6.283185307 / 20)), 0, float(radius * std::sin(i * 6.283185307 / 20)), 0, 0, 0, float(i * 50) };
        put(c, r, 40);
    }
    rygar::RoadMesh m{ c.data(), 21, v.data(), 400, t.data(), 400, nullptr };
    const rygar::RoadPlaces p = rygar::MakeRoadPlaces(m);
    SAME(p.places.size(), 400u);
    SAME(int(p.lap), 1000);
    int far = 0, road = 0;
    for (size_t i = 0; i < p.places.size(); i++)
    {
        double at = std::atan2(p.places[i].z, p.places[i].x) / 6.283185307;
        at -= std::floor(at);
        const double d = std::abs(at - p.places[i].along);
        far += std::min(d, 1 - d) > .004;
        road += p.places[i].road;
    }
    SAME(far, 0);
    SAME(road, 200);
    // the corners' own places, with a racing line 2 m inside the middle: the tyres' and the picture's
    std::vector<float> corners;
    std::vector<uint32_t> index;
    for (int i = 0; i < 400; i++)
        corners.insert(corners.end(), v.begin() + i * 4, v.begin() + i * 4 + 3);
    for (int i = 0; i < 400; i++)
        for (int k = 0; k < 3; k++)
        {
            uint16_t c1;
            memcpy(&c1, &t[size_t(i * 12 + k * 2)], 2);
            index.push_back(c1);
        }
    rygar::LinePoints line;
    for (int i = 0; i < 250; i++)
        line.push_back({ float((radius - 2) * std::cos(i * 6.283185307 / 250)), 3, float((radius - 2) * std::sin(i * 6.283185307 / 250)) });
    const rygar::GroundMap map = rygar::MakeGroundMap(p, corners, index, line, RW_CELLS);
    int wrong = 0, seen = 0;
    for (size_t i = 0; i < p.places.size(); i++)
        if (p.places[i].road)
        {
            const float x = p.places[i].x, z = p.places[i].z;
            float along = 0, aside = 0, up = 0;
            double at = std::atan2(z, x) / 6.283185307;
            const bool found = map.At(corners, index, i, x, z, along, aside, up);
            at -= along, at -= std::floor(at + .5);
            const double beside = std::hypot(double(x), double(z)) - (radius - 2);
            wrong += !found || std::abs(at) > .004 || std::abs(std::abs(aside) - std::abs(beside)) > .1 || up < .9999f, seen++;
        }
    SAME(wrong, 0);
    SAME(seen, 200);
    CHECK(map.lapAt.size() == RW_CELLS && std::abs(std::atan2(map.lapAt[63][1], map.lapAt[63][0]) / 6.283185307 - .248) < .006);
}

// The storm's sound: silent when it should be, as loud as it should be, thunder when its sound is here
static void Storm()
{
    using hal::rygar::StormSound;
    const auto level = [](StormSound& s, const StormSound::Wanted& w, float seconds) {
        std::vector<float> b(size_t(48000 * seconds) * 2);
        s.Render(b.data(), uint32_t(b.size() / 2), w);
        double sum = 0;
        float peak = 0;
        for (const float v : b)
            sum += double(v) * v, peak = std::max(peak, std::abs(v));
        CHECK(peak < 1.6f && std::isfinite(sum)); // the storm never clips badly
        return float(std::sqrt(sum / double(b.size())));
    };
    StormSound s;
    CHECK(s.Silent() && level(s, { 1, 1, 0, 0 }, .5f) == 0); // no volume, no sound
    StormSound rain;
    level(rain, { 1, 0, 0, 1 }, 1);
    const float heavy = level(rain, { 1, 0, 0, 1 }, 2), light = (level(rain, { .15f, 0, 0, 1 }, 1), level(rain, { .15f, 0, 0, 1 }, 2)), under = (level(rain, { 1, 0, 1, 1 }, 1), level(rain, { 1, 0, 1, 1 }, 2));
    StormSound wind;
    level(wind, { 0, 1, 0, 1 }, 4);
    const float gale = level(wind, { 0, 1, 0, 1 }, 6);
    StormSound bolt;
    level(bolt, { 0, 0, 0, 1 }, .2f);
    bolt.Thunder(1020); // three seconds away
    const float before = level(bolt, { 0, 0, 0, 1 }, 2.9f), after = level(bolt, { 0, 0, 0, 1 }, 2), later = (level(bolt, { 0, 0, 0, 1 }, 8), level(bolt, { 0, 0, 0, 1 }, 1));
    printf("storm: heavy rain %.3f, light %.3f, under a roof %.3f, wind %.3f, thunder %.3f\n", heavy, light, under, gale, after);
    CHECK(heavy > .07f && heavy < .2f); // heavy rain's level
    CHECK(light > .005f && light < heavy * .6f); // light rain's level
    CHECK(under > .003f && under < heavy * .5f); // rain under a roof
    CHECK(gale > .02f && gale < .15f); // the wind's level
    CHECK(before == 0 && after > .03f && after < .35f && later == 0); // thunder comes with its sound, and goes
    CHECK(bolt.Silent()); // and it is quiet again
}

// The icons in the menu before a race
static void Forecasts()
{
    const auto say = [](std::initializer_list<RygarWeatherRow> rows, int month = 7) {
        RygarWeatherPlan p{};
        p.month = month, p.day = 1;
        for (RygarWeatherRow r : rows)
            r.at_ms = unsigned(p.count) * 60000, p.rows[p.count++] = r;
        const hal::rygar::ForecastShown f = hal::rygar::Forecast(p);
        for (const std::string& name : { f.sky, f.road, f.later }) // each has its drawing
            CHECK(name.empty() || std::any_of(std::begin(hal::rygar::kIcons), std::end(hal::rygar::kIcons), [&](const auto& i) { return i.name == name; }));
        return f.hour + " " + f.sky + " " + f.road + " " + f.later;
    };
    const auto row = [](float minute, float clouds, float rain = 0, float snow = 0, float wet = 0, float cover = 0, float fog = 0) {
        RygarWeatherRow r{};
        r.minute = minute, r.clouds = clouds, r.rain = rain, r.snow = snow, r.wet = wet, r.cover = cover, r.fog = fog;
        return r;
    };
    const RygarWeatherRow fair = row(720, .2f), wet = row(600, 1.8f, .3f, 0, 1);
    CHECK(say({}) == "   ");
    CHECK(say({ fair }) == "12:00 clear road_dry ");
    CHECK(say({ row(1380, .2f) }) == "23:00 night road_dry ");
    CHECK(say({ row(720, 1) }) == "12:00 sun_clouds road_dry ");
    CHECK(say({ row(120, 1) }) == "02:00 night_clouds road_dry ");
    CHECK(say({ row(720, 1.7f, 0, 0, 1) }) == "12:00 clouds road_wet ");
    CHECK(say({ wet }) == "10:00 rain road_wet ");
    CHECK(say({ row(0, 2, .9f, 0, 1) }) == "00:00 storm road_wet ");
    CHECK(say({ row(1439, 1, 0, 0, 0, 0, .5f) }) == "23:59 fog road_dry ");
    CHECK(say({ row(1500, 1, 0, .4f, 0, .6f) }) == "01:00 snow road_snow ");
    CHECK(say({ fair, fair, fair }) == "12:00 clear road_dry ");
    CHECK(say({ fair, row(600, 1.5f), fair }) == "12:00 clear road_dry rain_maybe");
    CHECK(say({ fair, row(600, 1.5f), fair }, 1) == "12:00 clear road_dry snow_maybe");
    CHECK(say({ fair, wet, fair, fair }) == "12:00 clear road_dry rain");
    CHECK(say({ fair, wet, fair, fair, fair, fair }) == "12:00 clear road_dry rain_maybe");
    CHECK(say({ fair, fair, row(0, 2, 0, .5f), row(0, 2, 0, .5f) }) == "12:00 clear road_dry snow");
    CHECK(say({ wet, wet, fair }) == "10:00 rain road_wet clouds_maybe");
    CHECK(say({ wet, wet }) == "10:00 rain road_wet ");
    // since way 5 there are no rows: the sky itself is looked at
    const auto of = [](int month, std::initializer_list<RygarFront> fronts, float degrees) {
        RygarWeatherPlan p{};
        p.way = 5, p.count = 1, p.month = month, p.day = 5, p.rows[0].minute = 720;
        RygarClimate& c = p.climate;
        c.whole = 600000, c.minute = 720, c.slow = 1, c.steady = 1, c.lead = 75000, c.degrees = degrees;
        for (const RygarFront& f : fronts)
            c.front[c.fronts++] = f;
        const hal::rygar::ForecastShown f = hal::rygar::Forecast(p);
        return f.sky + " " + f.later;
    };
    CHECK(of(7, {}, 20) == "clear ");
    CHECK(of(7, { { 200000, 250000, 500000, 600000, .3f } }, 20) == "clear rain");
    CHECK(of(7, { { 400000, 430000, 440000, 480000, .3f } }, 20) == "clear rain_maybe");
    CHECK(of(1, { { 200000, 250000, 500000, 600000, .3f } }, -4) == "clear snow");
    CHECK(of(7, { { -200000, -150000, 200000, 300000, .3f } }, 20) == "rain clouds_maybe");
    CHECK(of(1, { { -200000, -150000, 900000, 999000, .3f } }, -4) == "snow ");
}

// The used car dealer's list
static void Dealer()
{
    using List = hal::rygar::DealerList;
    List l;
    const auto id = [&](int card) { const List::Car* c = l.At(l.CarOf(card)); return c ? c->id : std::string("-"); };
    const auto at = [&] { return l.CardAt() < 0 ? std::string("-") : id(l.CardAt()); };
    const auto shown = [&] { // the page as it is read, row by row
        std::string s;
        for (int row = 0; row < List::kRows; row++)
            for (int side = 0; side < 2; side++)
                for (int c = 0; c < List::kCards; c++)
                    if (l.PlaceOf(c) == row && c % 2 == side)
                        s += id(c) + " ";
        return s;
    };
    l.Refresh(); // no cars at all
    CHECK(l.Shown() == 0 && l.CardAt() == -1 && l.CarOf(0) == -1 && l.Rows() == 0);
    for (int k = 0; k < 6; k++)
        CHECK(l.Press(List::Key(k)) == List::kToFilters);
    const auto fill = [&](std::string sold = {}) {
        l.Clear();
        // id, price, power, weight, year, train, country, maker
        const List::Car cars[] = { { "a", "a", 900, 90, 900, 1990, "FF", "JP", "honda" }, { "b", "b", 300, 60, 700, 1985, "FF", "JP", "honda" },
            { "c", "c", 500, 200, 1000, 1995, "FR", "JP", "nissan" }, { "d", "d", 700, 300, 1500, 1970, "FR", "US", "ford" },
            { "e", "e", 100, 0, 800, 1960, "RR", "DE", "vw" }, { "f", "f", 800, 150, 1200, 2000, "4WD", "JP", "subaru" },
            { "g", "g", 600, 100, 1000, 1988, "MR", "JP", "toyota" }, { "h", "h", 400, 80, 800, 1988, "FF", "FR", "renault" }, { "i", "i", 200, 40, 600, 1975, "FF", "FR", "renault" } };
        for (List::Car c : cars)
            c.sold = c.id == sold, l.Add(c);
        l.Refresh();
    };
    l.Reset(), fill();
    CHECK(l.All() == 9 && l.Shown() == 9 && l.Rows() == 5 && !l.Filtered());
    CHECK(shown() == "e i b h c g " && at() == "e"); // by price
    CHECK(l.At(l.CarOf(4)) && l.Best(l.CarOf(4))); // c: 2500 Cr. x kg/PS, against i's 3000; e has no power to judge by
    // the cursor
    CHECK(l.Press(List::kLeft) == List::kStay && l.Press(List::kUp) == List::kToFilters);
    CHECK(l.Press(List::kRight) == List::kMoved && at() == "i" && l.Press(List::kRight) == List::kStay);
    CHECK(l.Press(List::kDown) == List::kMoved && at() == "h" && l.Press(List::kDown) == List::kMoved && at() == "g" && l.Top() == 0);
    CHECK(l.Press(List::kDown) == List::kMoved && at() == "f" && l.Top() == 1 && shown() == "b h c g d f ");
    CHECK(id(0) == "d" && id(2) == "b"); // the row that left is the one that came in, the others keep their cars
    CHECK(l.Press(List::kDown) == List::kMoved && at() == "a" && l.Top() == 2 && shown() == "c g d f a - "); // the last row has one
    CHECK(l.Press(List::kDown) == List::kStay && l.Press(List::kRight) == List::kStay && l.Press(List::kPageDown) == List::kStay);
    CHECK(l.Press(List::kPageUp) == List::kMoved && at() == "b" && l.Top() == 0 && l.Press(List::kPageUp) == List::kMoved && at() == "e" && l.Press(List::kPageUp) == List::kStay);
    CHECK(l.Press(List::kPageDown) == List::kMoved && at() == "d");
    l.Focus(1); // (a card with a car)
    CHECK(at() == id(1));
    // choices
    CHECK(l.Options(List::kCountry) == std::vector<std::string>({ "DE", "FR", "JP", "US" }) && l.Options(List::kTrain).size() == 5);
    l.Choose(List::kCountry, "JP"), l.Refresh();
    CHECK(l.Filtered() && l.Shown() == 5 && shown() == "b c g f a - " && at() == "b");
    CHECK(l.Options(List::kMaker) == std::vector<std::string>({ "honda", "nissan", "subaru", "toyota" })); // those of Japan
    CHECK(l.Options(List::kCountry).size() == 4); // but any other country can still be chosen
    l.Choose(List::kMaker, "honda"), l.Refresh();
    CHECK(shown() == "b a - - - - " && l.Options(List::kTrain) == std::vector<std::string>({ "FF" }));
    l.Choose(List::kCountry, "FR"), l.Refresh(); // no Honda is French: that choice goes, not the new one
    CHECK(l.Chosen(List::kCountry) == "FR" && l.Chosen(List::kMaker).empty() && l.Shown() == 2);
    l.Choose(List::kCountry, ""), l.SortBy(List::kPowerful), l.Refresh();
    CHECK(shown() == "d c f g a h ");
    l.SortBy(List::kNewest), l.Refresh();
    CHECK(shown() == "f c a h g b "); // (h and g are of one year: the cheaper first)
    l.SortBy(List::kOldest), l.Refresh();
    CHECK(shown() == "e d i b h g ");
    l.SortBy(List::kDear), l.Refresh();
    CHECK(shown() == "a f d g c h ");
    l.SortBy(99);
    CHECK(l.Sorting() == List::kOldest);
    // the prices, both of them in it
    l.Reset(), fill(), l.SetPrice(List::kLeast, 300), l.Refresh();
    CHECK(l.Filtered() && l.Shown() == 7 && at() == "b" && l.Options(List::kCountry) == std::vector<std::string>({ "FR", "JP", "US" }));
    l.SetPrice(List::kMost, 600), l.Refresh();
    CHECK(shown() == "b h c g - - " && l.Price(List::kLeast) == 300 && l.Price(List::kMost) == 600);
    l.Choose(List::kMaker, "nissan"), l.SetPrice(List::kMost, 400), l.Refresh(); // no Nissan is that cheap: any maker again
    CHECK(shown() == "b h - - - - " && l.Chosen(List::kMaker).empty());
    l.SetPrice(List::kMost, 200), l.Refresh(); // under the least one: that one goes
    CHECK(shown() == "e i - - - - " && l.Price(List::kLeast) == 0 && l.Price(List::kMost) == 200);
    l.SetPrice(List::kLeast, 900), l.Refresh();
    CHECK(shown() == "a - - - - - " && l.Price(List::kMost) == 0);
    l.SetPrice(List::kLeast, 0), l.Choose(List::kMaker, "ford"), l.SetPrice(List::kLeast, 9000), l.Refresh(); // dearer than any: the choice waits
    CHECK(l.Shown() == 0 && l.Chosen(List::kMaker) == "ford" && l.Options(List::kMaker) == std::vector<std::string>({ "ford" }) && l.CardAt() == -1);
    l.SetPrice(List::kLeast, 0), l.Refresh();
    CHECK(shown() == "d - - - - - ");
    l.Reset(), l.SetPrice(List::kMost, 100), l.Reset(), l.Refresh();
    CHECK(l.Shown() == 9 && !l.Filtered());
    // back from a car's page: the list and the cursor as they were, also where it is sold now
    l.Reset(), fill(), l.Choose(List::kTrain, "FF"), l.Refresh();
    CHECK(shown() == "i b h a - - ");
    l.Press(List::kDown);
    CHECK(at() == "h");
    fill("h");
    l.Select("h"), l.Refresh();
    CHECK(at() == "h" && l.At(l.CarOf(l.CardAt()))->sold && l.Chosen(List::kTrain) == "FF");
    l.Reset(), fill("c");
    CHECK(!l.Best(2) && l.Best(8)); // sold: the next best
    // for an event: only its cars, in the filters too
    l.Clear();
    for (int i = 0; i < 3; i++)
        l.Add({ std::string(1, char('p' + i)), "", 100, 100, 100, 1990, "FF", i ? "JP" : "US", "m", false, i == 1, false });
    l.Reset(), l.Refresh();
    CHECK(l.Shown() == 1 && l.All() == 3 && at() == "q" && l.Options(List::kCountry) == std::vector<std::string>({ "JP" }));
    // any order of keys on any number of cars: the cursor is on a card with a car, and every card's car is its own
    for (int cars = 1; cars < 20; cars++)
    {
        l.Clear(), l.Reset();
        for (int i = 0; i < cars; i++)
            l.Add({ std::to_string(i), "", i / 2 * 100, 100, 100, 1990, "FF", "JP", "m" });
        l.Refresh();
        unsigned seed = unsigned(cars);
        bool good = true;
        for (int step = 0; step < 300; step++)
        {
            seed = seed * 1103515245 + 12345;
            l.Press(List::Key(seed / 65536 % 6));
            std::set<int> seen;
            int with = 0;
            for (int c = 0; c < List::kCards; c++)
                if (l.CarOf(c) >= 0)
                    with++, seen.insert(l.CarOf(c));
            good &= l.CarOf(l.CardAt()) >= 0 && int(seen.size()) == with && with >= std::min(cars, 5) && l.Top() >= 0 && l.Top() <= std::max(l.Rows() - 3, 0);
        }
        CHECK(good);
    }
}

// ---- the Circuit Experience
static void Prizes() // the credits of a trial's cups go over as a race's do: tens, and ten times as many or more with a button held
{
    using hal::rygar::PrizeCount;
    PrizeCount c{ 900 };
    int steps = 0;
    while (c.left)
        c.Step(), steps++;
    SAME(steps, 90);
    c = { 3500 };
    SAME(c.Step(), 3490);
    c.Fast();
    SAME(c.Step(), 2490);
    SAME(c.Step(), 1490);
    SAME(c.Step(), 490);
    SAME(c.Step(), 390); // hundreds when there is no thousand left
    c.Slow();
    SAME(c.Step(), 380);
    c.Fast();
    for (steps = 0; c.left; steps++)
        c.Step();
    SAME(steps, 3 + 8);
    for (int credits : { 0, 5, 125, 875, 99999 }) // to nothing and no further, whatever is pressed on the way
        for (int press = 0; press < 3; press++)
        {
            c = { credits };
            for (steps = 0; c.left && steps < 100000; steps++)
            {
                if (press && steps % 3 == press)
                    c.Fast();
                else if (press)
                    c.Slow();
                const int was = c.left;
                CHECK(c.Step() < was && c.left >= 0);
            }
            SAME(c.left, 0);
        }
}
static void Circuits() // the table made from the author's data and the disc
{
    using namespace hal::rygar;
    SAME(std::size(kCircuits), 49);
    std::set<int> codes, ids;
    int open = 0;
    size_t next = 0;
    for (const Circuit& c : kCircuits)
    {
        CHECK(ids.insert(c.id).second && c.id < 100 && c.licence <= 4 && c.sectors >= 2 && c.sectors <= 12 && c.own < 60);
        SAME(c.first, next);
        float at = 0;
        for (size_t i = c.first; i <= size_t(c.first) + c.sectors; i++, next++)
        {
            const Trial& t = kTrials[i];
            CHECK(codes.insert(t.code).second && t.code == c.id * 100 + int(i - c.first) + 1 && &kCircuits[t.circuit] == &c);
            CHECK(t.full == (i == size_t(c.first) + c.sectors) && t.goal - t.start > 100);
            if (t.full)
                CHECK(t.start == 0 && t.goal == c.length);
            else // a sector starts where the one before it ended
                CHECK(t.start == at), at = t.goal;
            if (c.open)
                CHECK(t.times[1] > 5000 && t.times[1] < t.times[2] && t.times[2] < t.times[3] && (t.full ? t.times[0] && t.times[0] < t.times[1] : !t.times[0]));
            else
                CHECK(!t.times[0] && !t.times[1] && !t.times[2] && !t.times[3]);
            const float speed = t.times[1] ? (t.goal - t.start) / float(t.times[1]) * 3600 : 100;
            CHECK(speed > 50 && speed < 320); // km/h
        }
        CHECK(at == c.length);
        open += c.open;
    }
    SAME(next, std::size(kTrials));
    SAME(open, 25);
    for (int k = 1; k < 5; k++)
        CHECK(kSectorPrize[k] > kSectorPrize[k - 1] && kLapPrize[k] > kLapPrize[k - 1] && kLapPrize[k] > kSectorPrize[k]);
    // every sector has its START and FINISH, of pieces the course has or is given
    SAME(std::size(kGateSets), std::size(kTrials) - std::size(kCircuits));
    size_t pieces = 0;
    for (const GateSet& g : kGateSets)
    {
        const auto t = std::find_if(std::begin(kTrials), std::end(kTrials), [&](const Trial& x) { return x.code == g.code; });
        CHECK(t != std::end(kTrials) && !t->full && g.first == pieces && g.count >= 6 && g.count <= 8);
        const auto c = std::find_if(std::begin(kGateCourses), std::end(kGateCourses), [&](const GateCourse& x) { return !strcmp(x.course, kCircuits[t->circuit].course); });
        CHECK(c != std::end(kGateCourses));
        for (size_t i = g.first; i < size_t(g.first) + g.count; i++)
            CHECK(kGates[i].object < c->own + c->more && std::isfinite(kGates[i].x + kGates[i].y + kGates[i].z) && std::abs(kGates[i].heading) < 3.15f);
        pieces += g.count;
    }
    SAME(pieces, std::size(kGates));
}
static void CircuitCursor()
{
    using hal::rygar::CircuitHall;
    CircuitHall h;
    CHECK(!h.Key("down") && h.At() == 0);
    const std::vector<int> groups = { 0, 0, 0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 2 }; // rows: 0 1 2 / 3 / 4 5 / 6 7 8 / 9 10 11 / 12
    h.Fill(groups);
    SAME(h.Rows(), 6);
    CHECK(h.Card(0) == 0 && h.Card(2) == 2 && h.Card(3) == 3 && h.Card(4) == -1 && h.Card(6) == 4 && h.Card(8) == -1);
    CHECK(h.Head(0) == 0 && h.Head(1) == 1 && h.Head(2) == -1);
    CHECK(h.Key("right") && h.Key("right") && !h.Key("right") && h.At() == 2);
    CHECK(h.Key("down") && h.At() == 3 && h.Key("down") && h.At() == 4 && h.Top() == 0); // a short row takes the nearest
    CHECK(h.Key("down") && h.At() == 6 && h.Top() == 1);
    CHECK(h.Card(0) == 6 && h.Card(3) == 3 && h.Slot(6) == 0); // the row's cards take the place of the one that left
    CHECK(h.Key("pageup") && h.At() == 4 && h.Key("pageup") && h.At() == 0 && !h.Key("pageup") && h.At() == 0);
    CHECK(h.Key("pagedown") && h.At() == 4 && h.Key("pagedown") && h.At() == 6 && !h.Key("pagedown") && h.At() == 6);
    h.Go(99);
    SAME(h.At(), 12);
    SAME(h.Top(), 3);
    static const char* const kKeys[] = { "up", "down", "left", "right", "pageup", "pagedown" };
    for (int n = 1; n < 40; n += 3)
    {
        std::vector<int> g;
        for (int i = 0; i < n; i++)
            g.push_back(i * i / 60);
        CircuitHall any;
        any.Fill(g);
        unsigned seed = unsigned(n);
        bool good = true;
        const CircuitHall::Layout l{ 22, 86, 14 };
        for (int step = 0; step < 400; step++)
        {
            seed = seed * 1103515245 + 12345;
            const int before = any.At();
            good &= any.Key(kKeys[seed / 65536 % 6]) == (any.At() != before);
            good &= any.At() >= 0 && any.At() < n && any.Slot(any.At()) >= 0 && any.Slot(any.At()) < CircuitHall::kCards && any.Card(any.Slot(any.At())) == any.At();
            good &= any.Head(0) == g[size_t(any.Card(any.Top() % 3 * 3))]; // the first row shown always has its licence's name
            std::set<int> places;
            for (int c = 0; c < CircuitHall::kCards; c++)
                if (any.Card(c) >= 0)
                    good &= places.insert(any.CardY(c, l) * 10 + c % 3).second;
        }
        CHECK(good);
    }
}
static void Records()
{
    using namespace hal::rygar::record;
    Record k;
    Clear(k);
    CHECK(Written(k).empty() && CupOf(k) == 0);
    // written, read again, and the same bytes come back
    k.record = 0xFF90, k.paid = 3;
    for (int i = 0; i < 3; i++)
    {
        k.unit.runs[i].time = 61234 + uint32_t(i) * 500, k.unit.runs[i].year = 2005, k.unit.runs[i].month = 4, k.unit.runs[i].day = 3, k.unit.runs[i].cup = uint8_t(kCupGold + i);
        for (size_t b = 0; b < sizeof k.unit.runs[i].rest; b++)
            k.unit.runs[i].rest[b] = uint8_t(i * 77 + b * 13);
    }
    k.unit.splits[0] = 20000, k.unit.splits[1] = 41000;
    SAME(CupOf(k), 3);
    const std::string text = Written(k);
    Record back;
    Clear(back);
    CHECK(Understood(text, true, back) && !memcmp(&back, &k, sizeof k) && Written(back) == text);
    k.record = 0xFFA0;
    SAME(CupOf(k), 2);
    k.record = 0xFFB0;
    SAME(CupOf(k), 1);
    k.record = 0xFFF0;
    SAME(CupOf(k), 0);
    // the platinum's car is a lap's only; damaged text is refused, whatever the damage
    Clear(back);
    CHECK(Understood("4,FF90,", true, back) && back.paid == 4);
    Clear(back);
    CHECK(!Understood("4,FF90,", false, back));
    for (const char* bad : { "", "3", "3,FF90", "9,FF90,", "-1,FF90,", "3,FF90,123", "3,FF90,1234567G", "3,FF90,,00", "3,FF90,,,,,,,,,,,,," })
        Clear(back), CHECK(!Understood(bad, true, back));
    for (size_t cut = 1; cut < text.size(); cut += 7)
    {
        Clear(back);
        if (Understood(text.substr(0, cut), true, back)) // (cut between two runs it is a shorter record)
            CHECK(text[cut] == ',' || text[cut - 1] == ',' || cut < 24);
    }
    std::swap(k.unit.runs[0], k.unit.runs[2]); // the best run is first
    Clear(back);
    CHECK(!Understood(Written(k), true, back));
}
static std::vector<uint8_t> File(const std::string& name)
{
    std::ifstream f(name, std::ios::binary);
    std::vector<uint8_t> d;
    char b[65536];
    while (f.read(b, sizeof b), f.gcount())
        d.insert(d.end(), b, b + f.gcount());
    return d;
}
// The gates' models and the cup's fourth colour, made from the disc's own files (tests/rygar/unit_files.py)
static void Models(const std::string& folder)
{
    using namespace hal::rygar;
    std::map<std::string, std::vector<uint8_t>> files;
    const auto file = [&](const std::string& name) -> const std::vector<uint8_t>& { return files.try_emplace(name, File(folder + "/crs_" + name)).first->second; };
    unsigned seed = 1;
    for (const GateCourse& c : kGateCourses)
    {
        const Gadgets own(file(c.course));
        CHECK(own.Good());
        SAME(own.Count(), c.own);
        std::vector<std::unique_ptr<Gadgets>> from;
        std::vector<GadgetMerge::More> more;
        for (int i = 0; i < c.more; i++)
            from.push_back(std::make_unique<Gadgets>(file(c.from[i].course))), more.push_back({ from.back().get(), c.from[i].object });
        GadgetMerge merge;
        const std::vector<uint8_t> made = merge.Make(own, more, c.night);
        CHECK(!made.empty() && !*merge.what());
        // it reads as a course's objects do, all of them, and is within the room there is
        std::vector<uint8_t> course(0xC0);
        const uint32_t at = 0xC0;
        memcpy(&course[0xBC], &at, 4);
        course.insert(course.end(), made.begin(), made.end());
        const Gadgets all(course);
        CHECK(all.Good() && made.size() < 512u << 10);
        SAME(all.Count(), c.own + c.more);
        // and can be added to once more
        CHECK(!GadgetMerge().Make(all, { { &all, uint32_t(c.own + c.more) - 1 } }, false).empty());
        // damaged files are refused or read, never read past their end (the test runs with bounds checked)
        for (int i = 0; i < 40 && c.more; i++)
        {
            std::vector<uint8_t> bad = file(c.from[0].course);
            for (int k = 0; k < 4; k++)
                seed = seed * 1103515245 + 12345, bad[0xC0 + seed / 65536 % 0x400] = uint8_t(seed >> 8);
            const Gadgets broken(bad);
            GadgetMerge().Make(own, { { &broken, c.from[0].object } }, i % 2);
        }
    }
    const std::vector<uint8_t> cup = File(folder + "/trophy.mdl");
    CupModel four(cup);
    CHECK(!*four.AddAzure() && four.f().size() > cup.size() && four.f()[0x2C] == 4);
    CHECK(*four.AddAzure()); // only once
    CHECK(*CupModel({}).AddAzure() && *CupModel({ cup.begin(), cup.begin() + 0x9100 }).AddAzure());
    // the silver one of the prize page: another colour in the same file, but for its wooden foot
    const std::vector<uint8_t> silver = File(folder + "/silver.mdl");
    PrizeCupModel azure(silver);
    CHECK(!*azure.MakeAzure() && azure.f().size() == silver.size());
    const size_t colours = 0x2B100 + 0x180 + 64 * 64 * 4; // rows of 64: the rims' sixteen at 0, 0, the wood's at 0, 2, the bowl's from 8, 0
    int blue = 0, wood = 0;
    for (size_t i = 0; i < 16; i++)
    {
        const size_t metal = colours + (i / 8 * 64 + i % 8) * 4, foot = metal + 2 * 64 * 4;
        blue += azure.f()[metal + 2] > azure.f()[metal] + 20;
        wood += !memcmp(&azure.f()[foot], &silver[foot], 4);
    }
    CHECK(blue == 16 && wood == 16);
    CHECK(*PrizeCupModel({}).MakeAzure() && *PrizeCupModel({ silver.begin(), silver.begin() + 0x2B200 }).MakeAzure() && *PrizeCupModel(cup).MakeAzure());
}

// A mod's mod.ini with switches and options, and what the player chose of them
static void ModFiles()
{
    const std::string text = "# a mod\nname = Longer Sundays ; a note\nformat = 2\n"
                             "[feature:laps]\nname = Longer races\nabout = Twice\npatches = laps.ini\n"
                             "[option:Bonus]\nname = Prize money\nfeature = Laps\nchoices = 100%, 150%, 200%\ndefault = 150%\n"
                             "[feature:cups]\ndefault = off\nevents = my\\events/\n"
                             "[conflicts]\nmods = Shorter Sundays, Other\n";
    const ModDescription m = ModRead(text);
    CHECK(m.name == "Longer Sundays" && m.format == 2 && m.odd.empty());
    SAME(m.features.size(), 2u), SAME(m.options.size(), 1u), SAME(m.conflicts.size(), 2u);
    CHECK(m.features[0].key == "laps" && m.features[0].on && m.features[0].patches == "laps.ini" && m.features[0].events.empty());
    CHECK(m.features[1].name == "cups" && !m.features[1].on && m.features[1].events == "my/events");
    CHECK(m.options[0].key == "bonus" && m.options[0].feature == "laps" && m.options[0].normal == 1);
    const std::string file = "prizes = {bonus}\nbonus = {bonus}\nlaps = {other}\n";
    CHECK(ModFill(file, m, m.features[0], {}) == "prizes = 150%\nbonus = 150%\nlaps = {other}\n");
    CHECK(ModFill(file, m, m.features[1], {}) == file); // another feature's option

    // the player's
    const std::string all = "# what\n[longer sundays]\non = cups\noff = laps, gone\noption.bonus = 200%\n[a_b]\noff = cups\noption.bonus = 175%\n";
    const ModChoices mine = ModChosen(all, "Longer Sundays"), other = ModChosen(all, "A]B"), none = ModChosen(all, "Longer");
    CHECK(!ModFeatureOn(m.features[0], mine) && ModFeatureOn(m.features[1], mine) && ModOptionWord(m.options[0], mine) == "200%");
    CHECK(ModFeatureOn(m.features[0], other) && !ModFeatureOn(m.features[1], other) && ModOptionWord(m.options[0], other) == "150%"); // (a choice it no longer has)
    CHECK(ModFeatureOn(m.features[0], none) && ModOptionWord(m.options[0], none) == "150%");

    // without format = 2 nothing of it counts, nor with a newer one
    CHECK(ModRead(text.substr(0, 20) + text.substr(text.find("[feature"))).features.empty());
    const ModDescription newer = ModRead("format = 3\n[feature:a]\npatches = a.ini\n");
    CHECK(newer.features.empty() && newer.odd.size() == 1);
    CHECK(ModRead("").features.empty() && ModRead("[feature:").features.empty() && ModRead("format = 2\n[feature:]\n[option:]\n[]\n=\n").odd.size() == 2);

    // what can't be used is said, and the rest stays
    const ModDescription odd = ModRead("format = 2\n[feature:a]\npatches = ../../secret.ini\n[feature:b]\npatches = /abs.ini\n[feature:c]\nevents = c:/x\n"
                                       "[feature:d]\npatches = d.ini\n[feature:d]\npatches = e.ini\n[feature:b d]\npatches = d.ini\n"
                                       "[option:x]\nfeature = z\nchoices = 1\n[option:y]\nfeature = d\n[option:w]\nfeature = d\nchoices = 1, 2\ndefault = 3\n");
    SAME(odd.features.size(), 1u), SAME(odd.options.size(), 1u), SAME(odd.odd.size(), 11u);
    CHECK(odd.features[0].patches == "d.ini" && odd.options[0].key == "w" && odd.options[0].normal == 0);
    for (const char* bad : { "", "..", "a/..", "a//b", "./a", "a/ /b", "C:\\a", "a\\..\\b", "a?b" })
        CHECK(ModPath(bad).empty());
    CHECK(ModPath("a\\b.ini") == "a/b.ini" && ModPath("..a/b") == "..a/b");

    // conflicts: the later mod is used, but a mod without switches has nothing to leave out
    std::vector<ModName> mods = { { "a", "A mod", {} }, { "b", "", { "a MOD" } }, { "c", "C", {} } };
    CHECK((ModConflicts(mods) == std::map<size_t, size_t>{ { 0, 1 } }));
    mods[1].switches = false, mods[2].conflicts = { "B" };
    CHECK((ModConflicts(mods) == std::map<size_t, size_t>{ { 0, 1 }, { 2, 1 } })); // b has none: the other two go
    mods = { { "a", "", { "b" } }, { "b", "", {}, false } };
    CHECK((ModConflicts(mods) == std::map<size_t, size_t>{ { 0, 1 } }));
    mods = { { "a", "", {}, false }, { "b", "", { "a" } } };
    CHECK((ModConflicts(mods) == std::map<size_t, size_t>{ { 1, 0 } }));
}

// A course's road, from its file
struct Road
{
    std::vector<float> v;
    hal::rygar::RoadMesh mesh{};
    std::vector<hal::rygar::roofs::Triangle> ground;
    explicit Road(const std::vector<uint8_t>& d)
    {
        const size_t at = std::string_view(reinterpret_cast<const char*>(d.data()), d.size()).find("RNW4");
        CHECK(at != std::string_view::npos);
        const uint8_t* p = d.data() + at;
        const auto u16 = [&](int o) { uint16_t x; memcpy(&x, p + o, 2); return int(x); };
        const auto u32 = [&](int o) { uint32_t x; memcpy(&x, p + o, 4); return x; };
        v.resize(size_t(u16(0x46)) * 4);
        memcpy(v.data(), p + u32(0x74), v.size() * 4);
        mesh = { p + u32(0x60), u16(0x3C), v.data(), u16(0x46), p + u32(0x78), u16(0x48), nullptr };
        for (int i = 0; i < mesh.triangleCount; i++)
        {
            uint16_t k[3];
            memcpy(k, mesh.triangles + i * 12, 6);
            const auto corner = [&](int c) { const float* q = &v[size_t(k[c]) * 4]; return hal::rygar::roofs::Point{ q[0], q[1], q[2] }; };
            ground.push_back({ { corner(0), corner(1), corner(2) } });
        }
    }
    Road(const Road&) = delete;
};

// What a course has overhead, from its file: High Speed Ring's tunnel from wall to wall, and nothing over the rest of its road
static void Roofs(const std::string& folder)
{
    using namespace hal::rygar;
    CHECK(!RoofMap().Any() && !RoofMap().Under(0, 0, 0));
    RoofMap one; // a tile with one cell covered, 5 m up
    one.nx = one.nz = 1, one.tiles = { 1 }, one.tops.assign(256, 0), one.tops[16 * 3 + 2] = 100;
    CHECK(one.Under(2.5f, 0, 3.5f) && !one.Under(2.5f, 3.5f, 3.5f) && !one.Under(3.5f, 0, 3.5f) && !one.Under(-1, 0, 3) && !one.Under(2.5f, 0, 1e6f));
    CHECK(!MakeRoofMap({}, {}).Any());
    for (const std::string name : { "highspeedring", "tsukuba" })
    {
        const std::vector<uint8_t> d = File(folder + "/whole_" + name);
        const Road road(d);
        const RoadMesh& m = road.mesh;
        const std::vector<hal::rygar::roofs::Triangle>& ground = road.ground;
        const RoofMap map = MakeRoofMap(d, ground);
        const RoadPlaces places = MakeRoadPlaces(m);
        int inside = 0, covered = 0, outside = 0;
        for (const RoadPlace& t : places.places)
            if (t.road)
            {
                const float metres = t.along * places.lap;
                const bool tunnel = name == "highspeedring" && metres > 2580 && metres < 2780, under = map.Under(t.x, t.y, t.z);
                inside += tunnel, covered += tunnel && under, outside += !(name == "highspeedring" && metres > 2540 && metres < 2820) && under;
            }
        CHECK(name == "tsukuba" || (inside > 20 && covered == inside) || printf("%s: %d of %d\n", name.c_str(), covered, inside) < 0);
        CHECK(outside < int(places.places.size()) / 50 || printf("%s: %d outside\n", name.c_str(), outside) < 0);
        for (size_t cut = 0; cut < d.size(); cut += d.size() / 40 + 1) // a file that ends early is no crash
            MakeRoofMap(std::span(d).first(cut), ground);
    }
}

// A course painted as a night gets the light of a day in its own colours, and its glows go out; one painted as a day has neither
static void NightByDay(const std::string& folder)
{
    using namespace hal::rygar;
    {
        CHECK(rygar_weather_street_lamps(720, 370, 1100) == 0 && rygar_weather_street_lamps(1380, 370, 1100) == 1 && rygar_weather_street_lamps(120, 370, 1100) == 1 && rygar_weather_street_lamps(120 + 1440, 370, 1100) == 1);
        for (int m = 720; m < 1380; m++)
            CHECK(rygar_weather_street_lamps(float(m), 370, 1100) <= rygar_weather_street_lamps(float(m + 1), 370, 1100));
        const auto wall = daypaint::HouseByDay({ 6, 6, 8, 128 }), window = daypaint::HouseByDay({ 220, 190, 120, 77 });
        CHECK(wall[0] > 40 && std::abs(wall[0] - wall[2]) < 12 && wall[3] == 128); // (concrete)
        CHECK(window[0] < 90 && window[2] > window[0] && window[3] == 77);          // (a pane of glass)
        RoofMap none;
        Casters casters;
        CHECK(MakeDayPaint({}, {}, none, casters).corners.empty());
    }
    struct Has
    {
        const char* name;
        float night;
        size_t corners, glows; // at least
        bool tunnel;
    };
    for (const Has& h : { Has{ "route5_club", 1, 100000, 2000, true }, Has{ "paris_rally", 1, 100000, 500, false }, Has{ "hongkong", .6f, 150000, 800, false }, Has{ "seattle", 0, 0, 0, true /* below its viaduct */ }, Has{ "highspeedring", 0, 0, 0, true } })
    {
        const std::vector<uint8_t> d = File(folder + "/whole_" + h.name);
        const Road road(d);
        const RoofMap roofs = MakeRoofMap(d, road.ground);
        const RoadPlaces places = MakeRoadPlaces(road.mesh);
        Casters casters = MakeCasters(d);
        const DayPaint day = MakeDayPaint(d, places, roofs, casters);
        CHECK(day.night == h.night && (h.night > 0 ? day.corners.size() > h.corners && day.glows.size() > h.glows : day.corners.empty() && day.glows.empty()));
        // each is what the file has, once, and no other list has it too; it goes from there to the day's and back
        std::set<uint32_t> been;
        size_t wrong = 0, twice = 0, lit = 0;
        for (const auto* list : { &day.corners, &day.glows })
            for (const DayPaint::Corner& c : *list)
            {
                wrong += size_t(c.at) + 4 > d.size() || memcmp(&d[c.at], c.was.data(), 4) || c.At(-1) != c.was || c.At(0) != c.night || c.At(DayPaint::kSteps) != c.day;
                twice += !been.insert(c.at).second;
            }
        for (const Casters::Paint& p : casters.paint)
            twice += been.count(p.at);
        for (const DayPaint::Corner& c : day.corners)
            lit += c.day[0] + c.day[1] + c.day[2] > c.night[0] + c.night[1] + c.night[2];
        CHECK(wrong == 0 && twice == 0);
        CHECK(lit * 10 >= day.corners.size() * 7);
        int in = 0, out = 0;
        for (const RoadPlace& t : places.places)
            if (t.road)
                (day.tunnels.In(t.x, t.y, t.z) > .9f ? in : out)++;
        CHECK(out > in && (in > 20) == h.tunnel || printf("%s: %d of the road in a tunnel, %d not\n", h.name, in, out) < 0);
        for (size_t cut = 0; cut < d.size(); cut += d.size() / 12 + 1) // a file that ends early is no crash
        {
            Casters part = MakeCasters(std::span(d).first(cut));
            MakeDayPaint(std::span(d).first(cut), places, roofs, part);
        }
        printf("%s: %zu corners of a night (%zu brighter), %zu of glows, %d of the road in a tunnel\n", h.name, day.corners.size(), lit, day.glows.size(), in);
    }
}

// The sun's way across the sky: through the place GT4 has painted the course for, under the horizon at night
static void Suns()
{
    using hal::rygar::SunAt;
    RygarWeatherRow now{};
    now.minute = 720;
    for (const auto& to : { std::array{ .6f, .64f, .48f }, std::array{ -.7f, .3f, -.65f }, std::array{ 0.f, .99f, .1f } })
    {
        const float l = std::hypot(to[0], to[1], to[2]), own[3] = { to[0] / l, to[1] / l, to[2] / l };
        float nearest = -1, high = 0;
        for (int m = 0; m < 1440; m++)
        {
            now.minute = float(m);
            const auto s = SunAt(own, now);
            CHECK(std::fabs(std::hypot(s.to[0], s.to[1], s.to[2]) - 1) < 1e-3f);
            CHECK(s.strength >= 0 && s.strength <= 1);
            if (m < 360 || m > 1110)
                CHECK(s.strength == 0 && s.to[1] < 0);
            if (m > 480 && m < 960)
                CHECK(s.strength > .5f);
            nearest = std::max(nearest, s.to[0] * own[0] + s.to[1] * own[1] + s.to[2] * own[2]), high = std::max(high, s.to[1]);
        }
        CHECK(nearest > .9999f); // (within a degree)
        CHECK(high >= own[1] - 1e-3f);
    }
    const float none[3] = {}; // a course without one: some day all the same
    now.minute = 720;
    CHECK(SunAt(none, now).strength > .5f && SunAt(none, now).to[1] > .5f);
    now.minute = 1380;
    CHECK(SunAt(none, now).strength == 0);
}

// What throws shadows on a course and which of its painted ones go, from its file
static void Shadows(const std::string& folder)
{
    using namespace hal::rygar;
    CHECK(MakeCasters({}).solid.empty());
    for (const std::string name : { "highspeedring", "tsukuba", "seattle", "r_autumn", "newyork", "yosemite" })
    {
        const std::vector<uint8_t> d = File(folder + "/whole_" + name);
        const Casters c = MakeCasters(d);
        CHECK(std::fabs(std::hypot(c.sun[0], c.sun[1], c.sun[2]) - 1) < 1e-3f && c.sun[1] > .05f);
        CHECK(c.solid.size() > 3000 && c.solid.size() % 3 == 0 && c.leaves.size() % 3 == 0);
        CHECK(c.pictures.size() == size_t(c.pictureCount) * Casters::kSide * Casters::kSide);
        for (const auto& [pieces, all] : { std::pair(&c.solidPieces, c.solid.size()), std::pair(&c.leafPieces, c.leaves.size()) })
        {
            size_t at = 0;
            for (const Casters::Piece& p : *pieces)
                CHECK(p.first == at && p.count % 3 == 0), at += p.count;
            CHECK(at == all);
        }
        for (const Casters::Leaf& l : c.leaves)
            if (l.picture >= c.pictureCount)
            {
                CHECK(!"a leaf without a picture");
                break;
            }
        // each painted corner's colour is what the file has, and another one takes its place
        size_t wrong = 0;
        for (const Casters::Paint& p : c.paint)
            wrong += p.at + 4 > d.size() || memcmp(&d[p.at], p.was.data(), 4) || p.was == p.now;
        CHECK(wrong == 0);
        // those in the road's own colours: it gets as bright as the road beside them (Autumn Ring's two bridges), and no tunnel's does
        size_t road = 0, odd = 0;
        for (const Casters::Paint& p : c.paint)
            if (p.now[3] == p.was[3] && p.now[3] && p.was[1] < 46 && p.now[1] > p.was[1] * 2)
                road++, odd += name == "r_autumn" && p.now[1] < 60;
        CHECK(road * 10 >= c.paintedRoad * 9 && odd == 0);
        CHECK(name == "r_autumn" ? c.paintedRoad > 800 : c.paintedRoad < 400 || printf("%s: %zu corners of its road\n", name.c_str(), c.paintedRoad) < 0);
        CHECK(c.shine[0] >= 0 && c.shine[0] < .5f && (c.shine[0] == 0 || c.shineMap.size() == size_t(c.shineW) * c.shineH));
        CHECK(name != "seattle" || c.paintedTextures > 0 || printf("seattle: %zu painted\n", c.paintedTextures) < 0);
        // black pictures drawn with bright corners: New York's buildings and fire stairs, and El Capitan's trees, whose pictures count from 1
        CHECK(name != "newyork" || (c.paint.size() > 5000 && c.paint.size() < 7000) || printf("newyork: %zu painted corners\n", c.paint.size()) < 0);
        CHECK(name != "yosemite" || c.paint.size() > 8500 || printf("yosemite: %zu painted corners\n", c.paint.size()) < 0);
        for (size_t cut = 0; cut < d.size(); cut += d.size() / 12 + 1) // a file that ends early is no crash
            MakeCasters(std::span(d).first(cut));
        printf("%s: %zu solid, %zu leaves, %u pictures, %zu painted corners in %zu pictures, shine %.2f\n", name.c_str(), c.solid.size() / 3, c.leaves.size() / 3, c.pictureCount, c.paint.size(), c.paintedTextures, c.shine[0]);
    }
}

// What the sun is behind: the hills painted on Mid-Field's sky, El Capitan's mountains, which stand beyond the course; and how much of the
// sky is seen from under a roof, which tells a tunnel from a bridge
static void BehindTheSun(const std::string& folder)
{
    using namespace hal::rygar;
    SunBlocks none;
    none.Make({});
    const float up[3] = { 0, 1, 0 }, down[3] = { 0, -1, 0 }, middle[3] = {};
    CHECK(!none.Any() && !none.Blocked(middle, up, true) && SunSeen(none, middle, up, true, 8, .01f) == 1 && OverHills({}, up) == 1);
    {
        Casters one; // a plate 10 m up, and a leaf 20 m up with a hole in its half
        one.solid = { { -5, 10, -5 }, { 5, 10, -5 }, { 5, 10, 5 }, { -5, 10, -5 }, { 5, 10, 5 }, { -5, 10, 5 } };
        one.pictureCount = 1, one.pictures.assign(size_t(Casters::kSide) * Casters::kSide, 0);
        for (int k = 0; k < Casters::kSide * Casters::kSide / 2; k++)
            one.pictures[size_t(k)] = 255; // (its upper half is there)
        const auto leaf = [](float x, float z, float u, float v) { Casters::Leaf l{}; l.x = x, l.y = 20, l.z = z, l.u = u, l.v = v; return l; };
        one.leaves = { leaf(20, 0, 0, 0), leaf(30, 0, 1, 0), leaf(30, 10, 1, 1), leaf(20, 0, 0, 0), leaf(30, 10, 1, 1), leaf(20, 10, 0, 1) };
        SunBlocks b;
        b.Make(one);
        const auto at = [&](float x, float y, float z, const float* to, bool leaves) { const float from[3] = { x, y, z }; return b.Blocked(from, to, leaves); };
        CHECK(at(0, 0, 0, up, false) && !at(0, 11, 0, up, false) && at(0, 11, 0, down, false) && !at(6, 0, 0, up, false));
        CHECK(at(25, 0, 2, up, true) && !at(25, 0, 2, up, false) && !at(25, 0, 8, up, true)); // (through the hole)
        CHECK(b.Blocked(middle, up, false, .05f, 11) && !b.Blocked(middle, up, false, .05f, 9));
        const float edge[3] = { 5, 0, 0 };
        const float part = SunSeen(b, edge, up, false, 32, .2f);
        CHECK(part > .2f && part < .8f);
    }
    for (const std::string name : { "midfield", "yosemite", "tsukuba", "highspeedring", "trialmt", "seattle", "grandvalley" })
    {
        const std::vector<uint8_t> d = File(folder + "/whole_" + name);
        const uint8_t* p = d.data() + std::string_view(reinterpret_cast<const char*>(d.data()), d.size()).find("RNW4");
        const auto u16 = [&](int o) { uint16_t v; memcpy(&v, p + o, 2); return int(v); };
        const auto u32 = [&](int o) { uint32_t v; memcpy(&v, p + o, 4); return v; };
        std::vector<float> v(size_t(u16(0x46)) * 4);
        memcpy(v.data(), p + u32(0x74), v.size() * 4);
        const RoadMesh m{ p + u32(0x60), u16(0x3C), v.data(), u16(0x46), p + u32(0x78), u16(0x48), nullptr };
        std::vector<roofs::Triangle> ground;
        for (int i = 0; i < m.triangleCount; i++)
        {
            uint16_t k[3];
            memcpy(k, m.triangles + i * 12, 6);
            const auto corner = [&](int c) { const float* q = &v[size_t(k[c]) * 4]; return roofs::Point{ q[0], q[1], q[2] }; };
            ground.push_back({ { corner(0), corner(1), corner(2) } });
        }
        const Casters c = MakeCasters(d);
        SunBlocks b;
        b.Make(c);
        RoofMap map = MakeRoofMap(d, ground);
        OpenUnder(map, b, ground);
        const RoadPlaces places = MakeRoadPlaces(m);
        // a tunnel's lamps shine, whether or not the author's list has a light for them, and only what they are near is lit by them
        {
            const CourseLights lights = MakeCourseLights(d, places.course, &map), listed = MakeCourseLights(d, places.course);
            LitUnder(map, lights);
            size_t tunnel = 0;
            for (const CourseLight& l : lights.lights)
                if (l.tunnel)
                {
                    tunnel++;
                    CHECK(l.count == 1 && l.shines && map.Under(l.light.x, l.light.y - 1.5f, l.light.z));
                }
            CHECK(lights.lights.size() == listed.lights.size() + tunnel && lights.heads.size() == listed.heads.size() + tunnel);
            SAME(tunnel, name == "grandvalley" ? 105u : name == "trialmt" ? 61u : 0u);
            struct Part { const char* course; float at; bool lit; };
            for (const Part& s : { Part{ "grandvalley", 2450, true }, Part{ "grandvalley", 2900, true }, Part{ "grandvalley", 3450, true }, Part{ "trialmt", 1716, true }, Part{ "trialmt", 2239, false }, Part{ "trialmt", 2631, false } })
                if (name == s.course)
                    for (const RoadPlace& t : places.places)
                        if (t.road && std::fabs(t.along * places.lap - s.at) < 3 && map.Under(t.x, t.y, t.z))
                        {
                            const int cx = int(std::floor(t.x - map.x0)), cz = int(std::floor(t.z - map.z0)), side = RoofMap::kSide;
                            const int is = map.lit[(size_t(map.tiles[size_t(cz / side) * map.nx + cx / side] - 1) * side + cz % side) * side + cx % side];
                            CHECK((s.lit ? is > 180 : is < 20) || printf("%s at %.0f m: lit %d\n", s.course, s.at, is) < 0);
                        }
        }
        // the part of the road that the sun reaches, in the open
        const auto lit = [&](float minute) {
            RygarWeatherRow now{};
            now.minute = minute;
            const SunPlace sun = SunAt(c.sun, now);
            int all = 0, in = 0;
            for (size_t i = 0; i < places.places.size(); i += 3)
                if (const RoadPlace& t = places.places[i]; t.road)
                {
                    const float from[3] = { t.x, t.y + .5f, t.z };
                    all++, in += !b.Blocked(from, sun.to, true);
                }
            return float(in) / float(std::max(all, 1));
        };
        const auto over = [&](float minute) { RygarWeatherRow now{}; now.minute = minute; return OverHills(c, SunAt(c.sun, now).to); };
        CHECK((name == "midfield" || name == "seattle" || name == "highspeedring") == !c.hills.empty() || printf("%s: hills %zu\n", name.c_str(), c.hills.size()) < 0);
        CHECK(over(720) == 1);
        if (name == "midfield") // (from 3.6 to 5.1 degrees up)
            CHECK(over(382) == 0 && over(386) == 0 && over(1088) == 0 && over(420) == 1 && over(1050) == 1);
        if (name == "yosemite")
            CHECK((lit(445) < .3f && lit(1060) < .15f && lit(720) > .6f) || printf("yosemite: %.2f %.2f %.2f of the road in the sun\n", lit(445), lit(1060), lit(720)) < 0);
        if (name == "tsukuba")
            CHECK(lit(720) > .9f || printf("tsukuba: %.2f\n", lit(720)) < 0);
        // (where, and how open it is there at the least and at the most)
        struct Stretch { const char* course; float from, to, least, most; };
        for (const Stretch& s : { Stretch{ "highspeedring", 2600, 2760, 0, .015f }, Stretch{ "trialmt", 1600, 1840, 0, .03f }, Stretch{ "trialmt", 580, 610, .1f, 1 }, Stretch{ "seattle", 520, 740, .06f, .5f }, Stretch{ "seattle", 3380, 3660, .06f, .6f } })
            if (name == s.course)
            {
                float sum = 0;
                int n = 0;
                for (const RoadPlace& t : places.places)
                    if (const float metres = t.along * places.lap; t.road && metres > s.from && metres < s.to && map.Under(t.x, t.y, t.z))
                        sum += map.Open(t.x, t.y, t.z), n++;
                CHECK((n > 3 && sum / n >= s.least && sum / n <= s.most) || printf("%s from %.0f m: %.3f open, %d places\n", s.course, s.from, sum / std::max(n, 1), n) < 0);
            }
        CHECK(map.Open(1e6f, 0, 1e6f) == 1); // (in the open)
    }
}

// What shines beside a track are the lamps the course is drawn with, not the places its author's list has
static void Lamps(const std::string& folder)
{
    using namespace hal::rygar;
    CHECK(MakeCourseLights({}, 0x9DABF0C7u).lights.size() == 44 && MakeCourseLights({}, 0x9DABF0C7u).heads.empty());
    struct Has
    {
        const char* name;
        uint32_t course;
        size_t lights, heads;
        int dark, alone; // lights that others' lamps stand for; lights whose lamp isn't known: they shine where they are
    };
    // (kashiwa's list has lights on loudspeakers and at the feet of masts, suzuka's on loudspeakers)
    for (const Has& h : { Has{ "tsukuba", 0x9DABF0C7u, 44, 107, 0, 0 }, Has{ "kashiwa", 0x879E99CAu, 67, 42, 42, 0 }, Has{ "fisco", 0x1EDF87BBu, 14, 14, 0, 0 }, Has{ "grandvalley", 0xC4C04908u, 65, 487, 0, 0 }, Has{ "highspeedring", 0x114F534Eu, 10, 135, 0, 0 },
             Has{ "seattle", 0x37A93EE9u, 277, 430, 0, 1 }, Has{ "suzuka", 0x37FE2BD7u, 272, 255, 17, 0 }, Has{ "capri", 0xFB8A9ADCu, 40, 40, 0, 0 } })
    {
        const std::vector<uint8_t> d = File(folder + "/whole_" + h.name);
        const CourseLights c = MakeCourseLights(d, h.course);
        SAME(c.lights.size(), h.lights), SAME(c.heads.size(), h.heads);
        int dark = 0, alone = 0, street = 0;
        size_t heads = 0;
        for (const CourseLight& l : c.lights)
        {
            CHECK(l.first == int(heads) && (l.shines || !l.count));
            heads += size_t(l.count), dark += !l.shines, alone += l.shines && !l.count;
            // the two-headed street lamps: one lamp each, at the end of its arm and not on the way there (1.8 m)
            if (l.light.strength == 1 && l.light.pitch == -90 && l.light.colour == 0xFFD9A0 && h.name != std::string("grandvalley") && h.name != std::string("kashiwa"))
            {
                float mast = 1e9f;
                for (const StreetLamp& s : kStreetLamps)
                    mast = std::min(mast, std::hypot(l.light.x - s.x, l.light.z - s.z));
                street++;
                CHECK(l.count == 1 && mast > 2.1f && mast < 2.5f);
            }
        }
        SAME(heads, c.heads.size()), SAME(dark, h.dark), SAME(alone, h.alone);
        SAME(street, h.name == std::string("tsukuba") ? 10 : h.name == std::string("fisco") ? 14 : 0);
        // each lamp is on something the course draws
        std::vector<roofs::Triangle> all;
        for (const roofs::Drawn& s : roofs::DrawnShapes(roofs::CourseModels(d)))
        {
            const size_t first = all.size();
            roofs::ShapeTriangles(roofs::CourseModels(d), s.shape, all);
            for (size_t i = first; s.placed && i < all.size(); i++)
                for (roofs::Point& p : all[i].p)
                    p = s.at.At(p);
        }
        const uint32_t shapes = roofs::Read<uint16_t>(roofs::CourseModels(d), 0x18), models = roofs::Read<uint16_t>(roofs::CourseModels(d), 0x16);
        for (const LampHead& head : c.heads)
        {
            // each has its glass, on a shape of the course's, around where it is
            CHECK(head.panes && size_t(head.glass) + head.panes <= c.glass.size());
            float middle = 1e9f;
            for (uint32_t k = head.glass; k < head.glass + head.panes; k++)
            {
                const LampPane& t = c.glass[k];
                CHECK(t.shape < shapes && t.model < models);
                for (const auto& q : t.c)
                    middle = std::min(middle, std::hypot(q.p.x - head.at.x, q.p.y - head.at.y, q.p.z - head.at.z));
            }
            CHECK(middle < 4);
            float nearest = 1e9f;
            for (const roofs::Triangle& t : all)
                for (const roofs::Point& p : t.p)
                    nearest = std::min(nearest, std::hypot(p.x - head.at.x, p.y - head.at.y, p.z - head.at.z));
            CHECK(nearest < .5f || printf("%s: a lamp at %.1f %.1f %.1f: %.1f m from the course\n", h.name, head.at.x, head.at.y, head.at.z, nearest) < 0);
        }
        for (size_t cut = 0; cut < d.size(); cut += d.size() / 25 + 1) // a file that ends early is no crash
            MakeCourseLights(std::span(d).first(cut), h.course);
        printf("%s: %zu lights, %zu lamps\n", h.name, c.lights.size(), c.heads.size());
    }
}

// Lamps that are flat pictures get a shape: packets that GT4 can draw in the place of its own
static void LampBodies(const std::string& folder)
{
    using namespace hal::rygar;
    CHECK(MakeLampModels({}).shapes.empty());
    struct Has
    {
        const char* name;
        int lamps;
        uint32_t course;
    };
    for (const Has& h : { Has{ "suzuka", 36, 0x37FE2BD7u }, Has{ "capri", 40, 0xFB8A9ADCu }, Has{ "r_autumn", 60, 0xF9FA1388u }, Has{ "tsukuba", 0, 0 }, Has{ "grandvalley", 0, 0 } })
    {
        const std::vector<uint8_t> d = File(folder + "/whole_" + h.name);
        const std::span<const uint8_t> own = roofs::CourseModels(d);
        const LampModels m = MakeLampModels(d);
        SAME(m.lamps, h.lamps), SAME(m.glass.size(), size_t(h.lamps)), SAME(m.shapes.empty(), !h.lamps), SAME(m.packets.size() % 16, 0);
        CHECK(!memcmp(&d[m.scene], "Env0", 4));
        for (const LampModels::Shape& s : m.shapes)
        {
            const uint32_t was = roofs::Read<uint32_t>(own, roofs::Read<uint32_t>(own, 0x3C) + s.number * 4);
            CHECK(!memcmp(&own[was], s.was.data(), 16));
            // the course's own packets are there once, or a lamp is in their place
            int before = -1, ours = 0;
            float low[3] = { 1e9f, 1e9f, 1e9f }, high[3] = { -1e9f, -1e9f, -1e9f };
            roofs::ShapePackets(own, was, [&](const roofs::Packet& p) {
                for (const auto& v : p.v)
                    low[0] = std::min(low[0], v.x), low[1] = std::min(low[1], v.y), low[2] = std::min(low[2], v.z), high[0] = std::max(high[0], v.x), high[1] = std::max(high[1], v.y), high[2] = std::max(high[2], v.z);
            });
            // read as GT4 would: a shape whose packets are ours
            std::vector<uint8_t> file(16);
            memcpy(file.data(), s.was.data(), 16);
            for (const LampModels::Part& p : s.parts)
            {
                if (p.old >= 0)
                    CHECK(p.old > before && p.old < roofs::Read<uint16_t>(own, was + 10)), before = p.old;
                else
                    ours++;
            }
            const uint16_t count = uint16_t(ours);
            memcpy(&file[10], &count, 2);
            const size_t packets = 16 + size_t(ours) * 8;
            for (const LampModels::Part& p : s.parts)
                if (p.old < 0)
                {
                    const uint32_t at = uint32_t(packets + p.from);
                    file.insert(file.end(), reinterpret_cast<const uint8_t*>(&at), reinterpret_cast<const uint8_t*>(&at) + 4);
                    file.insert(file.end(), reinterpret_cast<const uint8_t*>(&p.qwords), reinterpret_cast<const uint8_t*>(&p.qwords) + 2);
                    file.insert(file.end(), reinterpret_cast<const uint8_t*>(&p.texture), reinterpret_cast<const uint8_t*>(&p.texture) + 2);
                }
            file.insert(file.end(), m.packets.begin(), m.packets.end());
            size_t corners = 0, triangles = 0;
            int read = 0;
            roofs::ShapePackets(file, 0, [&](const roofs::Packet& p) {
                read++;
                size_t all = 0;
                for (const size_t n : p.strips)
                    all += n, triangles += n - 2;
                CHECK(!p.v.empty() && p.v.size() <= 64 && all == p.v.size() && p.texture && p.colours && p.colourSize == 4 && p.uv && p.uvWhole);
                corners += p.v.size();
                for (size_t i = 0; i < p.v.size(); i++)
                {
                    const int16_t u = roofs::Read<int16_t>(file, p.uv + i * 4), v = roofs::Read<int16_t>(file, p.uv + i * 4 + 2);
                    CHECK(u >= 0 && u <= 4096 && v >= 0 && v <= 4096 && file[p.colours + i * 4 + 3] == 0x80);
                    // where the picture was
                    CHECK(p.v[i].x > low[0] - .6f && p.v[i].x < high[0] + .6f && p.v[i].y > low[1] - .6f && p.v[i].y < high[1] + .6f && p.v[i].z > low[2] - .6f && p.v[i].z < high[2] + .6f);
                }
            });
            SAME(read, ours);
            CHECK(s.corners == corners && s.triangles == triangles && ours > 0);
        }
        if (h.lamps)
        {
            CourseLights c = MakeCourseLights(d, h.course);
            const size_t glass = c.glass.size();
            GlassOf(m, c);
            size_t those = 0;
            for (const LampHead& head : c.heads)
                those += head.glass >= glass;
            SAME(those, size_t(h.lamps)); // each of them shines from its new glass
            CHECK(LampPicturesGone().size() == 8);
        }
        for (size_t cut = 0; cut < d.size(); cut += d.size() / 25 + 1)
            MakeLampModels(std::span(d).first(cut));
        printf("%s: %d lamps with a body, %zu bytes\n", h.name, m.lamps, m.packets.size());
    }
}

// What of a car shines when it is lit: its lamps, ahead and behind, and nothing of its body
static void CarLamps(const std::string& folder)
{
    using namespace hal::rygar;
    const std::vector<uint8_t> car = File(folder + "/car");
    const std::span<const uint8_t> d = std::span(car).subspan(roofs::Read<uint32_t>(car, 0x18));
    const uint32_t shapes = roofs::Read<uint32_t>(d, 0x3C), count = roofs::Read<uint16_t>(d, 0x18), program = roofs::Read<uint32_t>(d, roofs::Read<uint32_t>(d, 0x38) + 0x18);
    const auto at = [&](uint32_t k) { return k < count ? roofs::Read<uint32_t>(d, shapes + k * 4) : 0u; };
    const LitShapeMap lit = LitShapes(d, program, at);
    int ahead = 0, behind = 0;
    for (const auto& [shape, pictures] : lit)
        roofs::ShapePackets(d, at(shape), [&](const roofs::Packet& p) {
            if (!pictures.count(p.texture & 0x1FF) || p.v.empty())
                return;
            const bool front = p.v[0].z < 0;
            front ? ahead++ : behind++;
            for (const auto& v : p.v)
                CHECK(front ? v.z < -1.7f : v.z > 1.6f);
        });
    CHECK(ahead > 0 && behind > 0 && lit.size() < count / 4);
    for (size_t cut = 0; cut < d.size(); cut += d.size() / 25 + 1)
        LitShapes(d.first(cut), program, [&](uint32_t k) { return k < count ? roofs::Read<uint32_t>(d.first(cut), shapes + k * 4) : 0u; });
    printf("a car: %zu of %u shapes shine, %d packets ahead, %d behind\n", lit.size(), count, ahead, behind);
}

// Where a car's beams come from: lamps as the cars' files have them (half of each, the other side is the same)
static void Heads()
{
    const auto at = [](std::initializer_list<hal::rygar::FrontLamp> right, float x, float y) {
        std::vector<hal::rygar::FrontLamp> all;
        for (hal::rygar::FrontLamp l : right)
            all.push_back(l), l.x = -l.x, all.push_back(l);
        const auto two = hal::rygar::HeadLamps(all);
        CHECK(two.size() == 2 && two[0].x == -two[1].x && two[0].y == two[1].y);
        CHECK(two.size() == 2 && std::fabs(two[1].x - x) < .006f && std::fabs(two[1].y - y) < .006f || printf("%.3f %.3f, not %.3f %.3f\n", two[1].x, two[1].y, x, y) < 0);
    };
    const auto lamp = [](float x, float y, float z, float size = 1) { return hal::rygar::FrontLamp{ x, y, z, size * size, 1, .9f, .7f }; };
    at({ lamp(.508f, .495f, -1.9f), lamp(.656f, .304f, -2.036f, .653f), lamp(.61f, .49f, -1.884f) }, .559f, .492f); // the NSX's pop-up ones, not its side lamps
    at({ lamp(.529f, .565f, -1.823f), lamp(.638f, .379f, -1.959f, .653f), lamp(.473f, .2f, -1.989f) }, .529f, .565f); // the MR2: nor its fog lamps
    at({ lamp(.542f, .55f, -1.89f), lamp(.58f, .18f, -1.82f) }, .542f, .55f); // the RX-7
    at({ lamp(.551f, .391f, -1.803f), lamp(.654f, .436f, -1.691f, .6f) }, .551f, .391f); // the Garaiya's side lamps are higher
    at({ lamp(.61f, .544f, -2.025f), lamp(.442f, .553f, -2.03f) }, .526f, .549f); // the Esprit's two a side: between them
    at({ lamp(.672f, .452f, -1.983f), lamp(.293f, .443f, -2.111f), lamp(.381f, .278f, -2.103f) }, .672f, .452f); // the Delta S4's extra ones
    at({ lamp(.505f, .47f, -2.002f), lamp(.131f, .437f, -2.077f), lamp(.77f, .85f, -.698f), lamp(.32f, .289f, -2.078f) }, .505f, .47f); // the 240RS has one at each mirror
    CHECK(hal::rygar::HeadLamps({}).empty());
    // the dirt on them: less light bit by bit, and from some point on no less
    CHECK(hal::rygar::ThroughDirt(0) == 1 && hal::rygar::ThroughDirt(-1) == 1 && std::fabs(hal::rygar::ThroughDirt(.3f) - .65f) < 1e-5f);
    CHECK(std::fabs(hal::rygar::ThroughDirt(.6f) - hal::rygar::kBeamLeast) < 1e-6f && hal::rygar::ThroughDirt(.8f) == hal::rygar::ThroughDirt(.6f));
    SAME(hal::rygar::HeadLamps({ lamp(-.5f, .5f, -2) }).size(), 1);
}

// A single cloud before the sun: none in an open sky, always under a closed one, now and then between, and it comes and goes gently
static void CloudsBeforeTheSun()
{
    using hal::rygar::CloudBefore;
    for (const auto& to : { std::array{ .6f, .64f, .48f }, std::array{ -.7f, .3f, -.65f }, std::array{ 0.f, .999f, .04f } })
    {
        const float l = std::hypot(to[0], to[1], to[2]), sun[3] = { to[0] / l, to[1] / l, to[2] / l };
        int open = 0, shut = 0, all = 0;
        float before = -1, most = 0;
        double closed = 0;
        for (float way = 0; way < 40; way += .002f, all++)
        {
            const float drift[2] = { way, way * .4f }, some = CloudBefore(sun, .6f, drift);
            CHECK(CloudBefore(sun, 0, drift) == 0 && some >= 0 && some <= 1);
            closed += CloudBefore(sun, 2, drift), open += some < .15f, shut += some > .85f;
            if (before >= 0)
                most = std::max(most, std::fabs(some - before));
            before = some;
        }
        CHECK(closed / all > .97);
        CHECK((open > all / 4 && shut > all / 10) || printf("%d open, %d shut of %d\n", open, shut, all) < 0);
        CHECK(most < .08f || printf("%.3f at once\n", most) < 0); // (.058)
    }
}

static void SixCylinderTone()
{
    // Measure both sources at the firing note and twice that frequency. A new car starts with empty filters.
    const auto response = [](const char* code, int stage, float rpm, int hz) {
        EngineBody body;
        body.SetSixTone(code, stage);
        double input = 0, exhaust = 0, engine = 0;
        for (int block = 0; block < 60; block++)
        {
            float pair[480], front[240];
            for (int i = 0; i < 240; i++)
            {
                const float x = float(std::sin(6.283185307179586 * hz * (240 * block + i) / 48000));
                pair[2 * i] = pair[2 * i + 1] = front[i] = x;
                if (block >= 40)
                    input += x * x;
            }
            body.Balance(pair, front, 240, rpm);
            for (int i = 0; block >= 40 && i < 240; i++)
            {
                CHECK(pair[i * 2] == pair[i * 2 + 1]);
                exhaust += pair[i * 2] * pair[i * 2], engine += front[i] * front[i];
            }
        }
        return std::array{ 10 * std::log10(exhaust / input), 10 * std::log10(engine / input) };
    };
    for (auto code : { "2JZ-GTE", "RB26DETT" })
    {
        const int rpm = code[0] == '2' ? 6300 : 7400;
        const auto note = response(code, 0, rpm, rpm / 20), ring = response(code, 0, rpm, rpm / 10);
        for (int i : { 0, 1 })
        {
            CHECK(note[i] > 1 && note[i] < 6);
            CHECK(ring[i] - note[i] < -7);
        }
        CHECK(response(code, 0, 2000, 700)[0] == 0);
        // The stock silencer rolls off the exhaust only. Opening it restores the top end.
        const auto stock = response(code, 0, rpm, 5000), open = response(code, 3, rpm, 5000);
        CHECK(stock[0] < -8 && stock[1] > -1);
        CHECK(open[0] > -1);
    }
    CHECK(response("RB26DETT", 3, 7400, 740)[1] == 0);
    CHECK(response("2JZ-GTE", 3, 6300, 630)[0] < -7 && response("2JZ-GTE", 3, 6300, 630)[1] < -12);
    CHECK(response("2JZ-GTE", 3, 6300, 150)[0] > 3);
    CHECK(response("1JZ-GTE", 0, 6300, 630)[0] == 0);
}

// The other engines' tone: a family's own, the exhaust and the engine alike, and none for those that there was nothing to go by
static void FamilyTone()
{
    const auto response = [](int engine, bool turbo, const char* code, int stage, float rpm, int hz) {
        EngineBody body;
        body.SetFamilyTone(engine, turbo, code, stage, 7000);
        double input = 0, output = 0;
        for (int block = 0; block < 100; block++)
        {
            float pair[480], front[240];
            for (int i = 0; i < 240; i++)
                pair[2 * i] = pair[2 * i + 1] = front[i] = float(std::sin(6.283185307179586 * hz * (240 * block + i) / 48000));
            for (int i = 0; block >= 60 && i < 240; i++)
                input += front[i] * front[i];
            body.Balance(pair, front, 240, rpm);
            for (int i = 0; i < 240; i++)
            {
                CHECK(pair[i * 2] == pair[i * 2 + 1] && pair[i * 2] == front[i]);
                output += block >= 60 ? front[i] * front[i] : 0;
            }
        }
        return 10 * std::log10(output / input);
    };
    struct { int engine; bool turbo; } const all[] = { { 1, false }, { 4, false }, { 5, false }, { 7, false }, { 8, false }, { 8, true }, { 9, true }, { 10, false },
        { 22, true }, { 11, true }, { 12, false }, { 12, true }, { 26, false }, { 26, true }, { 106, false } };
    for (const auto& [engine, turbo] : all)
    {
        const double deep = response(engine, turbo, "", 0, 6500, 160), ring = response(engine, turbo, "", 0, 6500, 580);
        CHECK((ring < -2.5 && ring > -11 && deep - ring > 1.5 && deep < 8) || printf("engine %d, turbo %d: %.1f dB at 160 Hz, %.1f at 580\n", engine, turbo, deep, ring) < 0);
        CHECK(response(engine, turbo, "", 0, 2000, 580) == 0); // (at low revs)
        const double open = response(engine, turbo, "", 3, 6500, 580), part = response(engine, turbo, "", 1, 6500, 580);
        CHECK(std::abs(part - ring - (open - ring) / 3) < 1); // (from one to the other in steps)
    }
    CHECK(response(1, false, "", 3, 6500, 580) == 0 && response(10, false, "", 3, 6500, 580) == 0);
    for (int engine : { 3, 6, 18, 20, 23, 24, 25, 101, 102, 103, 104, 105, 107 })
        CHECK(response(engine, false, "", 0, 6500, 580) == 0 && response(engine, true, "", 0, 6500, 580) == 0);
    CHECK(response(1, true, "", 0, 6500, 580) == 0);
    for (const char* code : { "2JZ-GTE", "RB26DETT" }) // (their own tone)
        CHECK(response(8, true, code, 0, 6500, 580) == 0);
    for (const char* code : { "L24", "S20", "Blue Flame 6", "M198" })
        CHECK(response(8, false, code, 0, 6500, 435) == 0);
    CHECK(response(8, false, "S54B32", 0, 6500, 435) < -8);
    CHECK(response(8, false, "S54B32", 0, 6500, 835) < response(8, false, "", 0, 6500, 835) - 8); // (its own)
    CHECK(std::abs(response(8, false, "S54B32", 3, 6500, 835) - response(8, false, "", 3, 6500, 835)) < 0.1);
}

static void MotorBalance()
{
    // Two engines, one far more under its exhaust than the other, end up equally far over it
    const auto over = [](float db, int stage, bool open, float back = -1.35f) {
        const float engine = 1e6f, exhaust = engine * std::pow(10.0f, -db / 10), muffled = stage || open ? exhaust : exhaust / 2;
        MotorGain g;
        g.Start(MotorGoal(stage, open));
        for (int i = 0; i < 6000; i++)
            g.Learn(engine, exhaust, muffled, MotorGoal(stage, open), false, back, 0.01f);
        const Where w = FromBehind(back);
        return 10 * std::log10(engine / muffled) + 20 * std::log10(AimOf(w, kFromEngine).loud / AimOf(w, kFromExhaust).loud) + EngineLift(w, engine / exhaust, false) + g.Db();
    };
    for (float db : { -8.0f, -14.0f, -20.0f })
    {
        CHECK(std::abs(over(db, 0, false) - 6) < 0.3f);
        CHECK(std::abs(over(db, 3, false) + 3) < 0.3f);
        CHECK(std::abs(over(db, 0, true) + 3) < 0.3f);
        for (float back : { 0.7f, 1.7f }) // (amidships, and behind)
            CHECK(std::abs(over(db, 3, false, back) + 3) < 0.3f);
    }
    CHECK(std::abs(over(3, 0, true, 1.7f) + 3) < 0.3f); // (one that is over an open exhaust as made comes down to it)
    // A racing exhaust starts where a race car does, not where the silenced car did
    const auto start = [](int stage, bool open) { MotorGain g; g.Start(MotorGoal(stage, open)); return g.Db(); };
    CHECK(start(0, false) == 10 && start(3, false) == start(0, true) && start(0, true) == 5 && start(1, false) < 10 && start(1, false) > 5);
    // The more open the pipe, the more of it; and nothing heard yet leaves the gain where it starts
    // Paused: the race is silent while the game goes on looking at the controller. Not a slow frame, nor the game as a whole standing still
    CHECK(Paused(67, 4) && Paused(400, 24) && !Paused(16, 1) && !Paused(50, 3) && !Paused(120, 2) && !Paused(2000, 0) && !Paused(30, 8));
    CHECK(MotorGoal(0, false) > MotorGoal(1, false) && MotorGoal(1, false) > MotorGoal(2, false) && MotorGoal(2, false) > MotorGoal(3, false));
    MotorGain g;
    g.Start(MotorGoal(0, false));
    g.Learn(0, 0, 0, 6, false, -1.35f, 1);
    CHECK(g.Db() == start(0, false));
    // An engine nearer the eye is heard louder: one amidships by 2 dB, wherever the camera points
    const auto place = [](float back) { const Where w = FromBehind(back); return 20 * std::log10(AimOf(w, kFromEngine).loud / AimOf(w, kFromExhaust).loud); };
    CHECK(place(0.7f) - place(-1.35f) > 1.8f && place(1.7f) - place(0.7f) > 1);
    Where turned{ { -4, -1, -6 }, { -6 + 0.7f, -1, -6 }, { -6, -1, -6 }, { -6, -1, -6 }, { -1, 0, 0 } };
    CHECK(std::abs(EngineBack(turned) - 0.7f) < 0.01f);
    MoveEngine(turned, 1.7f);
    CHECK(std::abs(EngineBack(turned) - 1.7f) < 0.01f && std::abs(turned.engine.z + 6) < 0.01f);
}

static void Throttle()
{
    // A tap of the throttle is no bark at full power, and a throttle held is a full one soon
    float gas = 0;
    for (int i = 0; i < 12; i++) // (60 ms)
        gas = Filled(gas, 1, 0.005f);
    CHECK(gas > 0.3f && gas < 0.6f);
    CHECK(Filled(gas, 0, 0.005f) > 0.8f * gas); // (shut at once, the Supra's intake thumped 11 dB over what it was)
    {
        float shuts = 1;
        for (int i = 0; i < 13; i++)
            shuts = Filled(shuts, 0, 0.005f);
        CHECK(shuts == 0);
    }
    for (int i = 0; i < 18; i++)
        gas = Filled(gas, 1, 0.005f);
    CHECK(gas == 1);
    // Under power nothing changes; off it what the engine's lift was goes on, but for 10 dB at most; as it opens, no more than 3 dB over
    Coasting c;
    CHECK(c.Run(-6, 1, 0, 0.01f) == 1); // (nothing heard yet)
    float is = 0;
    for (int i = 0; i < 300; i++)
        is = c.Run(8, 1, 1, 0.01f);
    CHECK(std::abs(is - 1) < 0.001f && std::abs(c.Run(8, 2, 1, 0.01f) - 1) < 0.001f);
    for (int i = 0; i < 100; i++)
        is = c.Run(5, 1, 0, 0.01f);
    CHECK(std::abs(20 * std::log10(is) - 3) < 0.1f);
    for (int i = 0; i < 100; i++)
        is = c.Run(-4, 1, 0, 0.01f);
    CHECK(std::abs(20 * std::log10(is) - 10) < 0.1f); // (5 dB left cars as sold 13 dB down, and every tap of the throttle stood out)
    CHECK(std::abs(4 * c.Run(8, 4, 1, 0.001f) - 1.4f) < 0.1f);
}

int main(int argc, char** argv)
{
    MotorBalance();
    Throttle();
    SixCylinderTone();
    FamilyTone();
    Heads(), Payouts(), Wheels(), Objects(), Impacts(), Events(), Roads(), Plans(), OldWays(), Climates(), Weathers(), Places(), Storm(), Forecasts(), Dealer(), Circuits(), Prizes(), CircuitCursor(), Records(), ModFiles(), Suns(), CloudsBeforeTheSun();
    if (argc > 1)
        Disc(argv[1]);
    if (argc > 2)
        Models(argv[2]), Roofs(argv[2]), Shadows(argv[2]), BehindTheSun(argv[2]), NightByDay(argv[2]), Lamps(argv[2]), LampBodies(argv[2]), CarLamps(argv[2]);
    printf("%d checks, %d failed\n", g_done, g_bad);
    return g_bad != 0;
}
