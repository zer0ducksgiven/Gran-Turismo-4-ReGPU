// The computer drivers' own thinking (src/game/include/ai_driver.h) without the game: its arithmetic, and fields of cars racing on a made-up
// track, as points that go where they steer with a little delay. tests/ai/run_unit.sh
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "game/include/ai_driver.h"
#include "hal/ai_road.h"

static int g_failed = 0, g_checks = 0;
#define CHECK(c, ...)                                          \
    do                                                         \
    {                                                          \
        g_checks++;                                            \
        if (!(c))                                              \
        {                                                      \
            g_failed++;                                        \
            printf("%s:%d: %s: ", __FILE__, __LINE__, #c);     \
            printf(__VA_ARGS__);                               \
            printf("\n");                                      \
        }                                                      \
    } while (0)

static float Cos(float a) { return std::cos(a); }
static float Sin(float a) { return std::sin(a); }

// Two straights and two bends to the left; the racing line goes from the outside to the inside of each
struct Track
{
    std::vector<AiStation> at;
    std::vector<AiPiece> pieces;
    AiLine line;
    float corner;

    Track(float straight, float radius, float width) : corner(radius)
    {
        const float turn = 3.14159265f * radius, length = 2 * (straight + turn), step = 4;
        const int n = int(length / step);
        line.count = n, line.step = length / n, line.length = length;
        for (int i = 0; i < n; i++)
        {
            AiStation a{};
            float s = i * line.step;
            const int half = s >= straight + turn;
            s -= half * (straight + turn);
            const float back = half ? 3.14159265f : 0;
            float x, y; // the first half: up along x = 0, then round to the left
            if (s < straight)
                x = 0, y = s, a.heading = 0;
            else
                a.heading = (s - straight) / radius, x = -radius + radius * std::cos(a.heading), y = straight + radius * std::sin(a.heading), a.curve = 1 / radius;
            if (half)
                x = -2 * radius - x, y = straight - y;
            a.x = x, a.y = y, a.heading += back;
            const float middle = a.curve ? .25f : .6f; // where on the road the line is, 0 the left edge
            a.minus = width * middle, a.plus = width - a.minus;
            a.node = uint8_t(half * 2 + (a.curve != 0));
            at.push_back(a);
        }
        line.at = at.data();
        for (int half = 0; half < 2; half++)
        {
            pieces.push_back({ half * (straight + turn), 0, 0, 0 });
            pieces.push_back({ half * (straight + turn) + straight, 1 / radius, 0, 0 });
        }
    }
};

struct Car
{
    float s, d, v = 0, side = 0;
    float top = 60, pull = 4, grip = 9; // its top speed, how it accelerates, sideways m/s2
    bool human = false, parked = false, pitting = false;
    float pace = 1, went = 0;
    float speeds[4];
    AiMind mind;
    AiPlan plan;
    float slowest = 1e9f, still = 0;
};
struct Race
{
    const Track& t;
    std::vector<Car> cars;
    float brake = 10;
    int touches = 0, off = 0, frames = 0;
    float over = 0; // the furthest a computer's car hung over the road's edge
    float nearest = 1e9f;
    std::string told;
    int watch = getenv("WATCH") ? atoi(getenv("WATCH")) : -1; // a car's thoughts, and the one before it

    explicit Race(const Track& track) : t(track) {}
    Car& Add(float s, float d, float top, bool human = false)
    {
        Car c{};
        c.s = s, c.d = d, c.top = top, c.human = human;
        c.went = s;
        cars.push_back(c);
        return cars.back();
    }
    void Start(float v)
    {
        for (size_t i = 0; i < cars.size(); i++)
        {
            cars[i].v = cars[i].parked ? 0 : v;
            ai_forget(&cars[i].mind, cars[i].d, .8f + float(i % 5) * .1f);
            for (int k = 0; k < 4; k++)
                cars[i].speeds[k] = k & 1 ? std::sqrt(cars[i].grip * t.corner) : AI_FAST;
        }
    }
    AiSeen See(const Car& c) const
    {
        AiSeen o{};
        o.here = 1, o.human = c.human, o.pitting = c.pitting, o.s = c.s, o.d = c.d, o.vs = c.v, o.vd = c.side;
        o.half = .9f, o.front = 2.1f, o.rear = 2.1f, o.want = c.human ? c.d : c.mind.offset + ai_clamp(c.mind.want - c.mind.offset, -1.5f, 1.5f), o.progress = c.went, o.still = c.still;
        return o;
    }
    void Run(float seconds, float (*human)(const Car&, float) = nullptr)
    {
        const float dt = 1 / 60.0f;
        for (int f = 0; f < int(seconds * 60); f++, frames++)
        {
            std::vector<AiSeen> seen;
            for (const Car& c : cars)
                seen.push_back(See(c));
            for (size_t i = 0; i < cars.size(); i++)
            {
                Car& c = cars[i];
                if (c.parked)
                    continue;
                float throttle, pedal, speed;
                const float need = ai_corners(t.pieces.data(), c.speeds, 4, t.at[size_t(ai_station(&t.line, c.s))].node, c.s, t.line.length, c.v, c.d, brake, &speed);
                speed = std::min(speed, c.top) * (c.human ? c.pace : 1);
                if (c.human) // looks at nobody
                {
                    ai_pedals(c.v, need, speed, AI_FAST, &throttle, &pedal);
                    const float to = human ? human(c, frames * dt) : 0;
                    c.side = ai_clamp((to - c.d) * 1.5f, -2, 2);
                }
                else
                {
                    ai_plan(&t.line, seen.data(), int(seen.size()), int(i), speed, brake, 1, dt, &c.mind, &c.plan);
                    ai_pedals(c.v, need, speed, c.plan.speed, &throttle, &pedal);
                    throttle *= c.plan.easy;
                    c.side += ai_clamp((c.mind.offset + c.mind.rate * .3f - c.d) * 2.5f - c.side, -6 * dt, 6 * dt), c.side = ai_clamp(c.side, -.45f * c.v, .45f * c.v); // the car follows its steering
                }
                c.v = std::max(0.0f, c.v + (throttle * c.pull * (1 - c.v * c.v / (c.top * c.top * 1.1f)) - pedal * brake * 1.1f) * dt);
            }
            if (watch >= 0 && watch < int(cars.size()) && frames % 30 == 0 && getenv("ALL")) // and everybody about it
            {
                const Car& w = cars[watch];
                printf("%.1f car %d s %.0f d %.1f v %.0f want %.1f cap %.0f held %.1f prey %d |", frames * dt, watch, w.s, w.d, w.v, w.mind.want, w.plan.speed, w.mind.held, w.mind.prey);
                for (size_t i = 0; i < cars.size(); i++)
                    if (const float g = ai_gap(w.s, cars[i].s, t.line.length); int(i) != watch && std::abs(g) < 60)
                        printf(" %d: %+.0f d %.1f>%.1f v %.0f", int(i), g, cars[i].d, cars[i].mind.want, cars[i].v);
                puts("");
            }
            else if (watch >= 0 && watch < int(cars.size()) && frames % 15 == 0)
                for (const int i : { watch, std::min(atoi(getenv("WITH") ? getenv("WITH") : "0"), int(cars.size()) - 1) })
                    printf("%s%.1f car %d s %.0f d %.2f v %.1f offset %.2f want %.2f cap %.1f held %.1f rival %d prey %d", i == watch ? "" : "   | ", frames * dt, i, cars[i].s, cars[i].d, cars[i].v, cars[i].mind.offset, cars[i].mind.want,
                        cars[i].plan.speed, cars[i].mind.held, cars[i].mind.rival, cars[i].mind.prey), printf(i == watch ? "" : "\n");
            for (Car& c : cars)
            {
                c.s = ai_wrap(c.s + c.v * dt, t.line.length), c.went += c.v * dt, c.d += c.side * dt;
                const AiStation& a = t.at[size_t(ai_station(&t.line, c.s))];
                if (!c.human && !c.parked)
                    over = std::max({ over, -a.minus - (c.d - .9f), c.d + .9f - a.plus });
                off += !c.human && !c.parked && (c.d - .9f < -a.minus - .3f || c.d + .9f > a.plus + .3f);
                c.slowest = std::min(c.slowest, c.v), c.still = c.v < 4 ? c.still + dt : 0;
            }
            for (size_t i = 0; i < cars.size(); i++)
                for (size_t k = i + 1; k < cars.size(); k++)
                {
                    const float along = std::abs(ai_gap(cars[i].s, cars[k].s, t.line.length)) - 4.2f, across = std::abs(cars[i].d - cars[k].d) - 1.8f;
                    if (along < 0)
                        nearest = std::min(nearest, across);
                    if (along < 0 && across < 0)
                    {
                        if (!touches)
                        {
                            char line[200];
                            snprintf(line, sizeof line, "at %.1f s cars %d (s %.0f d %.1f v %.0f) and %d (s %.0f d %.1f v %.0f)", frames * dt, int(i), cars[i].s, cars[i].d, cars[i].v, int(k), cars[k].s, cars[k].d, cars[k].v);
                            told = line;
                        }
                        touches++;
                    }
                }
        }
    }
};

static void Arithmetic()
{
    CHECK(ai_wrap(-3, 100) == 97 && ai_wrap(203, 100) == 3, "round the course");
    CHECK(ai_gap(95, 5, 100) == 10 && ai_gap(5, 95, 100) == -10, "over the line");
    const Track t(300, 60, 12);
    float s, d;
    for (float along = 1; along < t.line.length; along += 7.3f) // a place beside the line is found again
        for (const float beside : { -4.0f, 0.0f, 3.0f })
        {
            const AiStation& a = t.at[size_t(ai_station(&t.line, along))];
            const float x = a.x + beside * std::cos(a.heading), y = a.y + beside * std::sin(a.heading);
            ai_locate(&t.line, x, y, 0, ai_station(&t.line, along) + 4, 8, Cos, Sin, &s, &d);
            CHECK(std::abs(ai_gap(s, ai_station(&t.line, along) * t.line.step, t.line.length)) < .3f && std::abs(d - beside) < .1f, "%.1f m beside at %.0f: found %.1f at %.1f", beside, along, d, s);
        }
    float lo, hi;
    ai_room(&t.line, 100, .9f, 20, 0, &lo, &hi);
    CHECK(std::abs(lo + 12 * .6f - .9f - AI_EDGE) < .01f && std::abs(hi - (12 * .4f - .9f - AI_EDGE)) < .01f, "on a straight: %.2f to %.2f", lo, hi);
    ai_room(&t.line, 295, .9f, 20, 0, &lo, &hi);
    CHECK(lo > -12 * .25f && hi < 4, "a narrow side counts before it is reached: %.2f to %.2f", lo, hi);
}

// From any speed it is slow enough where the corner begins, having braked hard and not from afar
static void Corners()
{
    const Track t(600, 50, 12);
    for (const float brake : { 3.0f, 8.0f, 13.0f })
        for (const float from : { 30.0f, 45.0f, 70.0f })
        {
            const float corner = std::sqrt(brake * .9f * 50);
            const float speeds[4] = { AI_FAST, corner, AI_FAST, corner };
            float v = from, s = 5, first = -1, speed, throttle, pedal;
            while (s < 600)
            {
                const float need = ai_corners(t.pieces.data(), speeds, 4, 0, s, t.line.length, v, 0, brake, &speed);
                ai_pedals(v, need, std::min(speed, from), AI_FAST, &throttle, &pedal);
                if (pedal > .1f && first < 0)
                    first = s;
                v = std::max(1.0f, v - pedal * brake / 60);
                s += v / 60;
            }
            const float able = (from * from - corner * corner) / (2 * brake);
            if (able > 560)
                continue; // (nobody could)
            CHECK(v < corner + 1, "brake %.0f from %.0f: %.1f into a corner of %.1f", brake, from, v, corner);
            if (from > corner + 3)
                CHECK(600 - first < able * 1.3f + 12, "brake %.0f from %.0f: from %.0f m, %.0f would do", brake, from, 600 - first, able);
        }
}

// The one ahead stands on its brakes: the one behind stops short of it
static void Behind()
{
    for (const float v : { 15.0f, 30.0f, 60.0f })
        for (const float brake : { 2.5f, 10.0f })
        {
            float gap = 1.2f + .012f * v, a = v, b = v; // settled behind it first
            for (int f = 0; f < 60 * 30; f++)
            {
                const float cap = ai_follow(gap - (1 + .012f * b), a, brake, brake / 10, 0);
                float throttle, pedal;
                ai_pedals(b, 0, AI_FAST, cap, &throttle, &pedal);
                b = std::max(0.0f, b + (throttle * 3 - pedal * brake) / 60), gap += (a - b) / 60;
            }
            const float settled = gap;
            for (int f = 0; f < 60 * 40; f++)
            {
                const float cap = ai_follow(gap - (1 + .012f * b), a, brake, brake / 10, 0);
                float throttle, pedal;
                ai_pedals(b, 0, AI_FAST, cap, &throttle, &pedal);
                a = std::max(0.0f, a - brake / 60);
                b = std::max(0.0f, b + (throttle * 3 - pedal * brake) / 60), gap += (a - b) / 60;
                CHECK(gap > 0, "from %.0f m/s, brakes %.1f: it ran into it", v, brake);
                if (gap <= 0)
                    break;
            }
            CHECK(settled < v * (brake < 5 ? 1.5f : .4f) + 6, "from %.0f m/s it followed %.1f m behind", v, settled);
        }
}

static void Fields(int only)
{
    // a field in the wrong order sorts itself without a touch
    if (!only || only == 1)
    {
        int ahead = 0, of = 0;
        for (const float width : { 11.0f, 12.0f, 13.0f, 14.0f, 15.0f })
        {
            const Track t(700, 80, width);
            Race r(t);
            for (int i = 0; i < 8; i++)
                r.Add(200 - i * 12.0f, i & 1 ? 2 : -2, 42 + i * 2.0f);
            r.Start(20);
            r.Run(240);
            CHECK(!r.touches, "8 cars on %.0f m: %d frames touching, %s", width, r.touches, r.told.c_str());
            CHECK(r.off < r.frames * 8 / 400, "8 cars on %.0f m: %d frames beside the road", width, r.off);
            for (size_t i = 0; i < r.cars.size(); i++)
                for (size_t k = i + 1; k < r.cars.size(); k++)
                    ahead += r.cars[k].went > r.cars[i].went, of++;
        }
        if (only)
            printf("%d of %d pairs in order\n", ahead, of);
        CHECK(ahead > of * .7f, "of %d pairs in the wrong order only %d were put right", of, ahead);
    }
    // a big grid
    if (!only || only == 2)
    {
        const Track t(900, 90, 12);
        Race r(t);
        for (int i = 0; i < 24; i++)
            r.Add(400 - i * 9.0f, i & 1 ? 2 : -2, 46 + (i * 7 % 11));
        r.Start(15);
        r.Run(150);
        CHECK(!r.touches, "24 cars: %d frames touching, %s", r.touches, r.told.c_str());
    }
    // the biggest grid, two abreast and close together: the car before it counts, not the first ones of the list
    if (!only || only == 8)
    {
        const Track t(1500, 120, 14);
        Race r(t);
        for (int i = 0; i < 64; i++)
            r.Add(100 + i * 5.0f, i & 1 ? 1.8f : -1.8f, 40 + (i * 5 % 13)); // (the last of the list is first on the road)
        r.Start(12);
        r.Run(60);
        CHECK(r.touches < 60, "64 cars: %d frames touching, %s", r.touches, r.told.c_str());
        if (only)
            printf("64 cars: %d frames touching, nearest %.2f, %d beside the road\n", r.touches, r.nearest, r.off);
    }
    // fields of any size on any road: a touch now and then where they are tightest, no more
    if (!only || only == 3 || only >= 100)
    {
        int races = 0, touched = 0, off = 0, frames = 0;
        uint32_t dice = 0;
        const auto any = [&](float lo, float hi) { return dice = dice * 1664525 + 1013904223, lo + (hi - lo) * float(dice >> 16) / 65535; };
        for (int seed = 1; seed <= 24; seed++)
        {
            dice = uint32_t(seed) * 7919;
            const Track t(any(150, 900), any(18, 140), any(7, 15));
            Race r(t);
            const int count = int(any(4, 20));
            for (int i = 0; i < count; i++)
                r.Add(any(0, 3) + (count - i) * 11.0f, i & 1 ? 1.5f : -1.5f, any(40, 65)).grip = any(8, 10);
            r.cars[size_t(any(0, float(count) - .1f))].top *= .75f;
            if (only >= 100 && only != 100 + seed)
                continue;
            r.Start(10);
            r.Run(90);
            races++, touched += r.touches > 0, off += r.off, frames += r.frames * count;
            if (only)
                printf("%d: straight %.0f radius %.0f width %.1f, %d cars: %d frames touching, %d beside the road %s\n", seed, t.at.size() * t.line.step / 2 - t.corner * 3.14159f, t.corner, t.at[0].minus + t.at[0].plus, count, r.touches, r.off, r.told.c_str());
        }
        CHECK(touched <= races / 6, "%d of %d races with a touch", touched, races);
        CHECK(off <= frames / 200, "beside the road for %.2f%% of the time", 100.0 * off / frames);
    }
    // a slow player on the line, then one that wanders over the road: nobody touches them, and they are passed
    for (int kind = 0; kind < 3 && (!only || (only > 9 && only < 100)); kind++)
    if (!only || only == 10 + kind)
    {
        const Track t(700, 80, 13);
        Race r(t);
        r.Add(260, 0, 55, true).pace = .7f;
        for (int i = 0; i < 5; i++)
            r.Add(200 - i * 14.0f, 0, 55);
        r.Start(25);
        r.Run(150, kind == 0 ? nullptr : kind == 1 ? [](const Car&, float at) { return 2.5f * std::sin(at * .5f); } : [](const Car&, float at) { return int(at / 6) & 1 ? 2.0f : -2.0f; });
        CHECK(r.touches <= (kind ? 30 : 0) /* (those two drive over whoever is beside them) */, "a slow player (%d): %d frames touching, %s", kind, r.touches, r.told.c_str());
        int past = 0;
        for (size_t i = 1; i < r.cars.size(); i++)
            past += r.cars[i].went > r.cars[0].went;
        CHECK(past >= 4, "a slow player (%d): passed by %d of 5", kind, past);
    }
    // a player on the line who is a tenth slower in the corners and as fast on the straights: they get by, and hardly touch them for it
    if (!only || only == 16)
    {
        int past = 0, all = 0, touched = 0;
        for (int track = 0; track < 12; track++)
        {
            const Track t(500 + track * 60.0f, 45 + track * 9.0f, 12.0f + track % 3);
            Race r(t);
            r.Add(260, 0, 55 / .9f, true).pace = .9f;
            for (int i = 0; i < 4; i++)
                r.Add(244 - i * 16.0f, 0, 55);
            r.Start(25);
            r.Run(100);
            for (size_t i = 1; i < r.cars.size(); i++)
                all++, past += r.cars[i].went > r.cars[0].went;
            touched += r.touches > 0;
        }
        CHECK(past >= all * 5 / 6, "only %d of %d got by a player who is a little slower", past, all);
        CHECK(touched <= 4, "%d races with a touch", touched);
    }
    // a wide road whose one side ends within 40 m, as in a town: whoever is there comes over in time, one, two or three abreast (the
    // third is the player, who holds their way)
    if (!only || only == 9)
        for (const bool right : { false, true })
            for (int count = 1; count <= 3; count++)
                for (const float ahead : { -3.0f, -1.0f, 0.0f, 1.0f, 3.0f })
                {
                    if (count == 3 && ahead < -1)
                        continue; // (wedged in behind the player's nose: nobody's to solve)
                    Track t(900, 120, 24);
                    const float side = right ? 1.0f : -1.0f;
                    for (int i = 0; i < t.line.count; i++)
                        if (const float s = i * t.line.step; s < 700)
                            (right ? t.at[size_t(i)].plus : t.at[size_t(i)].minus) = s < 300 ? 12 : std::max(12 - (s - 300) * .28f, 1.8f), (right ? t.at[size_t(i)].minus : t.at[size_t(i)].plus) = 12;
                    Race r(t);
                    r.Add(150 + ahead, side * 5.5f, 40);
                    if (count > 1)
                        r.Add(150, side * 2.8f, 40);
                    if (count > 2)
                        r.Add(150, 0, 34, true);
                    r.Start(30);
                    r.Run(12);
                    if (only)
                        printf("%d abreast, the outer %.0f m ahead on the %s: %d frames beside the road, %d touching %s\n", count, ahead, right ? "right" : "left", r.off, r.touches, r.told.c_str());
                    // (no room for three, and the player holds their way: the one between the edge and them keeps to the road all the same)
                    CHECK(!r.off && r.touches <= (count == 3 ? 60 : 0), "%d abreast, the outer %.0f m ahead, and the %s of the road ends: %d frames beside it, %d touching, %s", count, ahead, right ? "right" : "left", r.off, r.touches, r.told.c_str());
                }
    // a car that stands on the line, half round a bend's exit
    if (!only || only == 4)
    {
        const Track t(500, 60, 12);
        for (const float where : { 300.0f, 505.0f, 520.0f, 600.0f, 700.0f })
            for (const float beside : { -1.0f, 0.0f, 2.0f })
            {
                if (only && getenv("AT") && (where != atof(getenv("AT")) || beside != atof(getenv("OFF"))))
                    continue;
                Race r(t);
                r.Add(where, beside, 50).parked = true;
                for (int i = 0; i < 6; i++)
                    r.Add(where - 300 - i * 15.0f, 0, 50);
                r.cars[0].human = true;
                r.Start(25);
                r.Run(60);
                CHECK(r.touches <= 20 /* (a brush in the queue behind it) */, "a car parked at %.0f, %.0f m beside the line: %d frames touching, %s", where, beside, r.touches, r.told.c_str());
                for (size_t i = 1; i < r.cars.size(); i++)
                    CHECK(r.cars[i].went > where + 500, "a car parked at %.0f, %.0f m beside the line: car %d came only %.0f m", where, beside, int(i), r.cars[i].went);
            }
    }
    // a road for one: they stay behind
    if (!only || only == 5)
    {
        const Track t(500, 60, 3.4f);
        Race r(t);
        r.Add(260, 0, 25, true);
        for (int i = 0; i < 4; i++)
            r.Add(200 - i * 12.0f, 0, 50);
        r.Start(20);
        r.Run(90);
        CHECK(!r.touches, "a narrow road: %d frames touching, %s", r.touches, r.told.c_str());
    }
    // a car about to be lapped lets the leader by without being asked twice
    if (!only || only == 6)
    {
        const Track t(700, 80, 13);
        Race r(t);
        r.Add(300, 0, 40);
        Car& fast = r.Add(200, 0, 60);
        fast.went += t.line.length;
        r.Start(35);
        r.Run(50);
        CHECK(!r.touches, "a lapped car: %s", r.told.c_str());
        CHECK(r.cars[1].went - t.line.length > r.cars[0].went, "a lapped car kept the leader behind it");
    }
    // two equal cars side by side through every bend
    if (!only || only == 7)
    {
        const Track t(400, 60, 12);
        Race r(t);
        r.Add(200, -2, 50), r.Add(200, 2, 50);
        r.Start(30);
        r.Run(90);
        CHECK(!r.touches, "side by side: %d frames touching, %s", r.touches, r.told.c_str());
    }
    // player on the inside of a sweeping turn (side-by-side or diving inside before turn-in): AI holds the outside without bumping
    if (!only || only == 13)
    {
        Track t(350, 55, 12);
        const float turn = 3.14159265f * 55;
        for (int i = 0; i < t.line.count; i++)
        {
            float s = i * t.line.step;
            if (s >= 350 + turn)
                s -= 350 + turn;
            float mid = .78f; // outside on straight, smoothly sweeping to inside apex (.20) in the bend
            if (s > 280 && s < 350)
                mid = .78f - .58f * (s - 280) / 70.0f;
            else if (s >= 350 && s < 350 + turn - 40)
                mid = .20f;
            else if (s >= 350 + turn - 40)
                mid = .20f + .58f * (s - (350 + turn - 40)) / 40.0f;
            t.at[size_t(i)].minus = 12 * mid;
            t.at[size_t(i)].plus = 12 * (1 - mid);
        }
        for (const float behind : { 0.0f, -2.8f })
        {
            Race r(t);
            r.Add(270 + behind, -2.5f, 52, true); // player on the inside, heading into the apex (d = 0)
            r.Add(270, 0.0f, 52);                 // AI on the racing line
            r.Start(28);
            r.cars[0].v = behind < 0 ? 32.0f : 28.0f;
            r.Run(18, [](const Car&, float) { return 0.0f; });
            CHECK(!r.touches, "player inside a turn (ds %.1f): %d frames touching, %s", behind, r.touches, r.told.c_str());
            CHECK(r.off < 25, "player inside a turn (ds %.1f): %d frames beside the road", behind, r.off);
        }
    }
    // the player beside it on a line that uses the whole road, as a course's does, from the outside of the straight to the inside of the bend and
    // out again: it leaves them the room there is, but no wheel of it leaves the road for it, whoever is ahead and on whichever side
    if (!only || only == 15)
    {
        Track t(350, 55, 12);
        const float turn = 3.14159265f * 55;
        for (int i = 0; i < t.line.count; i++)
        {
            const float s = std::fmod(i * t.line.step, 350 + turn);
            const float mid = s > 280 && s < 350 ? .88f - .78f * (s - 280) / 70 : s >= 350 && s < 350 + turn - 60 ? .10f : s >= 350 + turn - 60 ? .10f + .78f * (s - (350 + turn - 60)) / 60 : .88f;
            t.at[size_t(i)].minus = 12 * mid, t.at[size_t(i)].plus = 12 * (1 - mid);
        }
        for (const float side : { -2.8f, 2.8f })
            for (const float ahead : { -4.0f, -2.0f, 0.0f, 2.0f, 4.0f })
            {
                Race r(t);
                r.Add(240 - ahead, side > 0 ? -5.0f : -2.2f, 50, true);
                r.Add(240, side > 0 ? -2.2f : -5.0f, 50);
                r.Start(28);
                r.Run(20, side > 0 ? [](const Car&, float) { return -.6f; } : [](const Car&, float) { return .6f; });
                if (only)
                    printf("%s of the player, %.0f m ahead: %.2f m over the edge, %d touching %s\n", side > 0 ? "right" : "left", ahead, r.over, r.touches, r.told.c_str());
                CHECK(r.over < .2f, "%s of the player, %.0f m ahead of them: %.2f m over the road's edge", side > 0 ? "right" : "left", ahead, r.over);
            }
    }
    // faster player catching a slower AI on a straight: AI yields off the racing line, and never crosses an already-offset player
    if (!only || only == 14)
    {
        const Track t(700, 80, 12);
        // 1) player stays on the racing line (d = 0): AI moves off the line to let them by
        {
            Race r(t);
            r.Add(160, 0, 34);
            r.Add(95, 0, 56, true);
            r.Start(32);
            r.cars[1].v = 44;
            float max_d = 0;
            for (int step = 0; step < 25; step++)
            {
                r.Run(.5f, [](const Car&, float) { return 0.0f; });
                max_d = std::max(max_d, std::abs(r.cars[0].d));
            }
            CHECK(!r.touches, "faster player behind: %d frames touching, %s", r.touches, r.told.c_str());
            CHECK(r.cars[1].went > r.cars[0].went + 10, "faster player behind was held up");
            CHECK(max_d >= 2.2f, "AI stayed on the racing line (max |d| %.2f m)", max_d);
        }
        // 2) player already offset to the left (d = -1.6): AI yields RIGHT, never crossing left into their path
        {
            Race r(t);
            r.Add(160, 0, 34);
            r.Add(105, -1.6f, 56, true);
            r.Start(32);
            r.cars[1].v = 44;
            float max_right = -99, min_left = 99;
            for (int step = 0; step < 20; step++)
            {
                r.Run(.5f, [](const Car&, float) { return -1.6f; });
                max_right = std::max(max_right, r.cars[0].d);
                min_left = std::min(min_left, r.cars[0].d);
            }
            CHECK(!r.touches, "faster player on left: %d frames touching, %s", r.touches, r.told.c_str());
            CHECK(r.cars[1].went > r.cars[0].went + 10, "faster player on left was held up");
            CHECK(max_right >= .9f && min_left > -.5f, "AI crossed or stayed put (d %.2f..%.2f)", min_left, max_right);
        }
        // 3) lapped AI (blue flag) moves off the racing line for a human leader holding d = 0
        {
            Race r(t);
            r.Add(160, 0, 38);
            Car& leader = r.Add(95, 0, 54, true);
            leader.went += t.line.length;
            r.Start(36);
            r.cars[1].v = 44;
            float max_d = 0;
            for (int step = 0; step < 25; step++)
            {
                r.Run(.5f, [](const Car&, float) { return 0.0f; });
                max_d = std::max(max_d, std::abs(r.cars[0].d));
            }
            CHECK(!r.touches, "lapped AI with human leader: %d frames touching, %s", r.touches, r.told.c_str());
            CHECK(r.cars[1].went - t.line.length > r.cars[0].went + 10, "lapped AI kept human leader behind");
            CHECK(max_d >= 2.2f, "lapped AI stayed on the racing line (max |d| %.2f m)", max_d);
        }
    }
}

static void Blame()
{
    // the road goes along +y; to its right is +x
    CHECK(ai_blame(0, 1, 0, 1, 0, 30, 0, 36, 4.2f, 4.2f) < .1f, "hit from behind: not the first car's fault");
    CHECK(ai_blame(0, -1, 0, 1, 0, 36, 0, 30, -4.2f, 4.2f) > .9f, "it ran into the one ahead");
    CHECK(ai_blame(1, 0, 0, 1, 0, 30, 2, 30, .5f, 4.2f) < .1f, "the other came over from the left");
    CHECK(ai_blame(1, 0, 0, 1, -2, 30, 0, 30, .5f, 4.2f) > .9f, "it moved over to the left into the other");
    const float both = ai_blame(1, 0, 0, 1, -1, 30, 1, 30, 0, 4.2f);
    CHECK(std::abs(both - .5f) < .05f, "both moved: %.2f", both);
    CHECK(ai_blame(0, 1, 0, 1, 0, -10, 0, 20, 4.2f, 4.2f) > .9f, "it drove the wrong way round");
}

// The road's width is measured on a mesh: a strip 10 m wide, a kerb of 1 m on the right, grass beyond, and a bridge over it
static void Road()
{
    std::vector<float> v;
    std::vector<uint8_t> tri;
    const auto quad = [&](float x0, float x1, float z0, float z1, float y, uint8_t surface) {
        const uint16_t at = uint16_t(v.size() / 4);
        for (const auto& [x, z] : { std::pair(x0, z0), std::pair(x1, z0), std::pair(x1, z1), std::pair(x0, z1) })
            v.insert(v.end(), { x, y, z, 1 });
        for (const auto& t : { std::array<uint16_t, 3>{ 0, 1, 2 }, std::array<uint16_t, 3>{ 0, 2, 3 } })
        {
            uint8_t raw[12] = {};
            for (int k = 0; k < 3; k++)
            {
                const uint16_t i = uint16_t(at + t[size_t(k)]);
                memcpy(raw + k * 2, &i, 2);
            }
            raw[6] = surface;
            tri.insert(tri.end(), raw, raw + 12);
        }
    };
    for (float z = -100; z < 100; z += 20) // (the world's z is the course plane's -y)
    {
        quad(-4, -2, z, z + 20, 0, 0); // (beyond the track's limits, where they are asked for)
        quad(-2, 6, z, z + 20, 0, 0);
        quad(6, 7, z, z + 20, 0, 1);
        quad(7, 20, z, z + 20, 0, 2);
    }
    quad(-30, 30, -10, 10, 8, 0);
    hal::rygar::RoadMesh m{};
    m.vertices = v.data(), m.vertexCount = int(v.size() / 4), m.triangles = tri.data(), m.triangleCount = int(tri.size() / 12);
    // and a wall along it at 5 m on the right, 40 m long, with a line that isn't solid before it
    const auto wall = [](float x, float z, int16_t link, uint8_t kind) {
        std::array<uint8_t, 16> w{};
        const float p[3] = { x, 0, z };
        memcpy(w.data(), p, 12), memcpy(w.data() + 12, &link, 2), w[14] = kind;
        return w;
    };
    const std::vector<std::array<uint8_t, 16>> walls = { wall(5, -20, 0, 1), wall(5, 20, -2, 1), wall(2, -100, 0, 2), wall(2, 100, -2, 2) };
    const std::vector<int16_t> index = { 0, 2 };
    for (size_t i = 0; i < tri.size(); i += 12)
        tri[i + 11] = 2; // (every triangle has both)
    std::vector<AiStation> at(20);
    for (int i = 0; i < 20; i++)
        at[size_t(i)].y = float(i * 8 - 76);
    m.walls = walls[0].data(), m.wallIndex = index.data();
    // the line's own height is rough: where it is metres off the road (and nearer to the bridge), the road is still the one it was on
    for (const float off : { 0.0f, .6f, -.6f })
    {
        for (int i = 0; i < 20; i++)
            at[size_t(i)].z = off * float(i < 10 ? i : 19 - i);
        hal::MeasureRoad(m, at.data(), 20);
        for (int i = 0; i < 20; i++)
            CHECK(std::abs(at[size_t(i)].minus - 4) < .3f && std::abs(at[size_t(i)].plus - (std::abs(at[size_t(i)].y) < 29 ? 4.6f : 7)) < .3f && at[size_t(i)].surface == 0 && at[size_t(i)].triangle != 0xFFFF, "the line %.1f off, at %.0f: %.2f left, %.2f right, surface %d", at[size_t(i)].z,
                at[size_t(i)].y, at[size_t(i)].minus, at[size_t(i)].plus, at[size_t(i)].surface);
    }
    // paved ground outside the track's limits is no road; a kerb, which the limits leave to its surface, is
    std::vector<uint8_t> legal(tri.size() / 12, 0);
    for (size_t i = 0; i < legal.size(); i++)
        legal[i] = i % 8 == 2 || i % 8 == 3; // (of each 20 m: the cut, the road, the kerb, the grass, two triangles each)
    hal::MeasureRoad(m, at.data(), 20, legal.data());
    for (int i = 0; i < 20; i++)
        CHECK(std::abs(at[size_t(i)].minus - 2) < .3f && at[size_t(i)].plus > 4, "with a cut on the left, at %.0f: %.2f left, %.2f right", at[size_t(i)].y, at[size_t(i)].minus, at[size_t(i)].plus);
    // unless the line itself is on it
    std::fill(legal.begin(), legal.end(), uint8_t(0));
    hal::MeasureRoad(m, at.data(), 20, legal.data());
    for (int i = 0; i < 20; i++)
        CHECK(std::abs(at[size_t(i)].minus - 4) < .3f, "a line outside the limits, at %.0f: %.2f left", at[size_t(i)].y, at[size_t(i)].minus);
}

// Where a car may be now depends on how soon it has to be elsewhere; and a line over the road's edge is driven further in
static void Lane()
{
    Track t(600, 60, 12);
    for (int i = 0; i < t.line.count; i++)
        t.at[size_t(i)].minus = 8, t.at[size_t(i)].plus = i * t.line.step < 300 ? 8 : 3;
    float lo, hi, before = 99;
    for (const float s : { 150.0f, 200.0f, 240.0f, 270.0f, 296.0f })
    {
        ai_lane(&t.line, s, .9f, 30, 1.5f, .5f, &lo, &hi);
        CHECK(hi <= before + 1e-3f && hi <= 8 - .9f - AI_EDGE + 1e-3f, "at %.0f: %.2f, %.2f before", s, hi, before);
        CHECK(3 - .9f - AI_EDGE + 1.5f * std::max((300 + t.line.step - s) / 30 - .5f, 0.0f) >= hi - .01f, "at %.0f: %.2f is too far out to come back in time", s, hi);
        CHECK(std::abs(lo + 8 - .9f - AI_EDGE) < .01f, "the other side: %.2f", lo);
        before = hi;
    }
    CHECK(std::abs(hi - (3 - .9f - AI_EDGE)) < .4f, "where it is narrow: %.2f", hi);
    for (AiStation& a : t.at)
        a.minus = .4f, a.plus = 9;
    ai_lane(&t.line, 100, .9f, 30, 1.5f, .5f, &lo, &hi);
    CHECK(std::abs(lo - (.9f - AI_OVER - .4f)) < .01f && hi > 7, "the line hangs over the edge: %.2f to %.2f", lo, hi);
    for (AiStation& a : t.at)
        a.minus = .4f, a.plus = .5f;
    ai_lane(&t.line, 100, .9f, 30, 1.5f, .5f, &lo, &hi);
    CHECK(lo == 0 && hi == 0, "narrower than the car: %.2f to %.2f", lo, hi);
    CHECK(std::abs(ai_over(&t.line, 100, .9f, 0) + .5f) < .01f && std::abs(ai_over(&t.line, 100, .9f, 1) - 1.4f) < .01f, "over the edge: %.2f", ai_over(&t.line, 100, .9f, 0));
}

// Approaching a pit entry: does not yield or overtake away from the pit side, lifts if trapped outside another car, and pulls back in
static void PitApproach()
{
    Track t(600, 120, 20); // wide oval-like track: straight 0..600, left turn 600..977
    t.line.pit_s = 760, t.line.pit_d = -1.5f, t.line.pit_side = -1; // pit entry on the left (inside)
    // 1. Faster lapping player directly behind on the pit side: pitting car holds pit side instead of yielding right
    {
        Race r(t);
        auto& ai = r.Add(520, 0, 60);
        ai.pitting = true;
        auto& human = r.Add(502, -1.5f, 70, true);
        human.went += t.line.length; // lapping
        r.Start(55);
        r.Run(4.0f, [](const Car&, float) { return -1.5f; });
        CHECK(r.touches == 0, "pit yield: %d touches (%s)", r.touches, r.told.c_str());
        CHECK(r.cars[0].d <= 1.0f, "pitting car pushed away from left pit entry: d=%.2f (want %.2f)", r.cars[0].d, r.cars[0].mind.want);
    }
    // 2. Slower car ahead before pit entry: does not swing to the away side (+right) to pass
    {
        Race r(t);
        auto& ai = r.Add(520, 0, 65);
        ai.pitting = true;
        auto& slow = r.Add(545, -1.0f, 45, true);
        (void)slow;
        r.Start(50);
        r.cars[1].v = 40;
        r.Run(4.0f, [](const Car&, float) { return -1.0f; });
        CHECK(r.touches == 0, "pit behind slow car: %d touches (%s)", r.touches, r.told.c_str());
        CHECK(r.cars[0].d <= 1.0f, "pitting car swung to away side to pass: d=%.2f", r.cars[0].d);
    }
    // 3. Pitting car wide on the away side (+6 m) approaching pit_s: eases speed and moves back toward pit_d
    {
        Race r(t);
        auto& ai = r.Add(480, 6.0f, 65);
        ai.pitting = true;
        r.Start(60);
        r.Run(4.5f);
        CHECK(r.cars[0].d < 0.0f, "wide pitting car did not pull back to pit side: d=%.2f", r.cars[0].d);
    }
    // 4. Right-hand pit entry (pit_side = +1): faster player behind on the right does not push pitting car left
    {
        Track tr(600, 120, 16);
        tr.line.pit_s = 720, tr.line.pit_d = 1.5f, tr.line.pit_side = 1;
        Race r(tr);
        auto& ai = r.Add(480, 0, 58);
        ai.pitting = true;
        auto& human = r.Add(462, 1.5f, 68, true);
        human.went += tr.line.length;
        r.Start(52);
        r.Run(4.0f, [](const Car&, float) { return 1.5f; });
        CHECK(r.touches == 0, "right pit yield: %d touches (%s)", r.touches, r.told.c_str());
        CHECK(r.cars[0].d >= -1.0f, "pitting car pushed away from right pit entry: d=%.2f", r.cars[0].d);
    }
    // 5. Narrow approach where road edge is narrower than pit_d: car holds road edge without braking down
    {
        Track tn(600, 120, 6);
        for (AiStation& a : tn.at)
            a.minus = 3, a.plus = 1.6f; // road_hi = 1.6 - 0.9 - 0.35 = 0.35 < pit_d (1.5)
        tn.line.pit_s = 500, tn.line.pit_d = 1.5f, tn.line.pit_side = 1;
        Race r(tn);
        auto& ai = r.Add(250, 0, 50);
        ai.pitting = true;
        r.Start(45);
        r.Run(4.0f);
        CHECK(r.cars[0].slowest > 40.0f, "narrow pit approach braked needlessly: slowest=%.1f m/s", r.cars[0].slowest);
    }
}

int main(int argc, char** argv)
{
    Arithmetic();
    Corners();
    Behind();
    Blame();
    Road();
    Lane();
    PitApproach();
    Fields(argc > 1 ? atoi(argv[1]) : 0);
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
