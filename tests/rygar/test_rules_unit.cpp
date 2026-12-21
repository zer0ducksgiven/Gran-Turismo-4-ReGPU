// Rygar Edition's rules without the game: src/game/include/rygar_rules.h, src/hal/event_info.h, src/hal/rygar/scope.h,
// src/hal/rygar/road_map.h. tests/rygar/run_unit.sh builds and runs it; with a file of RACE's names (tools/specdb.py) as its
// argument it also checks what every event of the disc is.
#include "game/include/rygar_rules.h"
#include "hal/rygar/road_map.h"
#include "hal/rygar/scope.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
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
    CHECK(rygar::PayoutFor(of("en_nur24h_0001")) && !rygar::PayoutFor(of("de_audi_tt_0001")) && !rygar::PayoutFor(of("am_zzcb05x_0002")) && !rygar::PayoutFor(of("sample_entry_6")));
    CHECK(rygar::PenaltiesFor(of("de_audi_tt_0001")) && rygar::PenaltiesFor(of("sample_entry_6")) && rygar::PenaltiesFor(of("am_zzsynthx_0001")) && !rygar::PenaltiesFor(of("rh_icerace_e_0001")) && !rygar::PenaltiesFor(of("usl0m0034")));
    CHECK(rygar::QualifyingFor(of("pr_na_0001")) && !rygar::QualifyingFor(of("jp_honda_civic_0001")) && !rygar::QualifyingFor(of("am_zzmy_cupx_0001")));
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

int main(int argc, char** argv)
{
    Payouts(), Wheels(), Impacts(), Events(), Roads();
    if (argc > 1)
        Disc(argv[1]);
    printf("%d checks, %d failed\n", g_done, g_bad);
    return g_bad != 0;
}
