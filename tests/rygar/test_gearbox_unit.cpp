// The real gearboxes (src/game/include/gearbox.h) in a car without the game. tests/rygar/run_gearbox.sh builds and runs it;
// with a file name as its argument it also writes there what the car did in a few drives (CSV).
#include "game/include/gearbox.h"
#include "hal/rygar/gearbox_sound.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

static int g_bad = 0, g_done = 0;
static const char* g_what = "";
#define CHECK(x) (g_done++, (x) ? void() : (void)(g_bad++, printf("%s:%d: %s: %s\n", __FILE__, __LINE__, g_what, #x)))
#define NEAR(a, b, by) (g_done++, std::fabs(double(a) - double(b)) <= double(by) ? void() : (void)(g_bad++, printf("%s:%d: %s: %s is %g, not %g +- %g\n", __FILE__, __LINE__, g_what, #a, double(a), double(b), double(by))))
#define RANGE(a, lo, hi) (g_done++, double(a) >= double(lo) && double(a) <= double(hi) ? void() : (void)(g_bad++, printf("%s:%d: %s: %s is %g, not %g..%g\n", __FILE__, __LINE__, g_what, #a, double(a), double(lo), double(hi))))

static int g_parts = 1; // the clutch the cars below have: gearbox.h's parts
constexpr float kRpm = 0.10471976f; // rad/s

// GT4's own numbers of the S2000 '99, read in a running race
struct Car
{
    gt4_gbx_spec s{};
    gt4_gbx g{};
    gt4_gbx_in in{};
    float mass = 1369, radius = 0.316f, axle = 25.02f, grip = 0.55f * 1369 * 9.81f; // (the rear tyres' share, pulling away)
    float drag = 0.4f, slope = 0, brake = 0;
    float v = 0, out = 0;
    bool held = false, cut = false;
    int hz = 360;
    double t = 0;
    float thr = 0; // what the engine got
    unsigned events = 0;
    double clutchWork = 0, engineWork = 0;

    explicit Car(int type = GBX_H, int parts = g_parts)
    {
        s.type = type, s.gears = 6, s.wear = 1, s.parts = parts;
        const float r[] = {-13.3f, 14.90f, 9.73f, 7.04f, 5.52f, 4.61f, 3.85f};
        std::copy(std::begin(r), std::end(r), s.ratio);
        s.je = 0.195f, s.idle = 600 * kRpm, s.redline = 9500 * kRpm;
        s.box = gt4_gbx_lock(210, s.je, s.redline), s.lock = s.box * gt4_gbx_strength(parts);
        in.pedal = 1;
        gt4_gbx_begin(&g, &s, GBX_N, s.idle, 0, 0);
    }
    float rpm() const { return g.omega / kRpm; }
    static float Pull(float w)
    {
        const float x = w / (9500 * kRpm);
        return x < 0 ? 120 : 120 + 260 * x - 150 * x * x - 30 * x * x * x * x;
    }
    static float Friction(float w) { return 18 + 30 * w / (9500 * kRpm); }
    void Tick()
    {
        const float dt = 1.0f / float(hz);
        in.dt = dt, in.out = out;
        thr = gt4_gbx_controls(&g, &s, &in);
        // GT4's engine: never asked below its idle, with a rev limiter that lets go 500 rpm lower
        const float w = std::max(g.omega, s.idle - 0.1f), E = Pull(w), F = Friction(w);
        if (g.omega >= s.redline) cut = true;
        else if (g.omega < s.redline - 500 * kRpm) cut = false;
        gt4_gbx_load l{};
        l.torque = (cut ? 0 : thr * (E + F)) - F, l.pull = E, l.friction = F, l.inertia = axle, l.held = held;
        // the tyre: the harder it slips the harder it pulls, up to its grip
        const float slip = out * radius - v, tyre = std::clamp(slip * 9000.0f, -grip, grip);
        l.load = -tyre * radius - brake * radius * std::clamp(out, -1.0f, 1.0f);
        gt4_gbx_out o{};
        const float before = g.omega;
        gt4_gbx_solve(&g, &s, &in, &l, &o);
        (void)before;
        const float r = g.gear >= 0 ? s.ratio[g.gear] : 0;
        const float was = out;
        if (!held) out += (o.torque * r + l.load) / (axle + o.inertia) * dt;
        if (brake > 0 && was * out < 0) out = 0;
        if (!held) v += (tyre - drag * v * std::fabs(v) - mass * 9.81f * slope) / mass * dt;
        if (held) v = out = 0;
        gt4_gbx_moved(&g, &s, out);
        events |= g.events, g.events = 0;
        in.shift = 0;
        t += dt;
    }
    void Run(double seconds, const std::function<void(double)>& hands = {})
    {
        const int n = int(seconds * hz + 0.5);
        for (int i = 0; i < n; i++)
        {
            if (hands) hands(double(i) / hz);
            Tick();
        }
    }
    // a clutch, throttle and lever as a practised driver moves them
    void Launch(float revs, double release)
    {
        in.lever = 1, in.clutch = 1;
        Run(0.6, [&](double) { in.throttle = rpm() < revs ? 0.6f : 0.05f; });
        Run(release, [&](double x) { in.clutch = float(0.75 - 0.55 * x / release), in.throttle = 0.9f; });
        in.clutch = 0;
    }
    bool To(float speed, double most = 30)
    {
        const double from = t;
        while (v < speed && t - from < most) Tick();
        return v >= speed;
    }
    // at `speed` in `gear`, everything turning together
    void Rolling(int gear, float speed, float throttle = 0.3f)
    {
        v = speed, out = v / radius;
        gt4_gbx_begin(&g, &s, gear, s.ratio[gear] * out, out, gear);
        in.lever = gear, in.clutch = 0, in.throttle = throttle;
        Run(0.05);
        events = 0;
    }
    // pedal down, lever, pedal up
    void Shift(int to, double lever = 0.12, float blip = 0)
    {
        const float foot = in.throttle;
        Run(0.08, [&](double x) { in.clutch = float(std::min(1.0, x / 0.06)), in.throttle = 0; });
        in.clutch = 1, in.lever = GBX_LEVER_N, in.throttle = blip;
        Run(lever);
        in.lever = to;
        Run(0.15);
        Run(0.12, [&](double x) { in.clutch = float(1 - x / 0.12), in.throttle = foot * float(x / 0.12); });
        in.clutch = 0, in.throttle = foot;
    }
};

static void Clutch()
{
    g_what = "clutch";
    const gt4_gbx_spec own = Car().s;
    const auto bite = [&](float pedal) { return gt4_gbx_bite(&own, 0, pedal); };
    CHECK(bite(0) == 1 && bite(0.2f) == 1 && bite(0.75f) == 0 && bite(1) == 0);
    float last = 2;
    for (float p = 0; p <= 1; p += 0.01f) CHECK(bite(p) <= last), last = bite(p);
    Car c;
    NEAR(c.s.lock, 404, 1); // enough to stop the S2000's engine from its red line within a second against its full pull
    NEAR(gt4_gbx_capacity(&c.g, &c.s), c.s.lock, 0.01);
    c.g.face = 400;
    RANGE(gt4_gbx_capacity(&c.g, &c.s), 0.6 * c.s.lock, 0.8 * c.s.lock);
    c.g.face = 80, c.g.clutchWear = 1;
    NEAR(gt4_gbx_capacity(&c.g, &c.s), 0.3 * c.s.lock, 1);
}

static void Idle()
{
    g_what = "idle";
    for (int hz : {60, 120, 240, 360, 480})
    {
        Car c;
        c.hz = hz;
        c.Run(3);
        NEAR(c.rpm(), 600, 30); // out of gear, clutch up: it idles
        c.in.clutch = 1;
        c.Run(3);
        NEAR(c.rpm(), 600, 30);
        CHECK(!c.g.stalled && c.v == 0);
        NEAR(c.g.shaft, 0, 2); // and the free shaft comes to rest
        c.in.throttle = 1;
        c.Run(2);
        RANGE(c.rpm(), 8900, 9700); // on its limiter
        c.in.throttle = 0;
        c.Run(6);
        NEAR(c.rpm(), 600, 30);
        CHECK(!(c.events & GBX_EV_STALL));
    }
}

static void Launches()
{
    g_what = "launch";
    Car c;
    c.Launch(4500, 0.8);
    CHECK(!c.g.stalled && c.g.gear == 1);
    CHECK(c.To(15, 10));
    CHECK(c.g.locked);
    RANGE(c.t, 1.5, 5);
    NEAR(c.g.omega, c.s.ratio[1] * c.out, 0.01);
    RANGE(c.g.face, 85, 200); // a launch warms it, no more
    // no throttle and a slow foot: the idle control pulls the car away
    Car d;
    d.in.lever = 1, d.in.clutch = 1;
    d.Run(0.5);
    d.Run(5, [&](double x) { d.in.clutch = float(0.75 - 0.4 * x / 5); });
    d.in.clutch = 0;
    d.Run(3);
    CHECK(!d.g.stalled);
    NEAR(d.v, 600 * kRpm / 14.9 * 0.316, 0.3); // walking pace, at idle
    // the clutch dropped at high revs: the tyres spin, the engine lives
    Car e;
    e.in.lever = 1, e.in.clutch = 1;
    e.Run(0.8, [&](double) { e.in.throttle = e.rpm() < 7000 ? 1.0f : 0.1f; });
    e.in.clutch = 0, e.in.throttle = 1;
    e.Run(0.3);
    CHECK(!e.g.stalled);
    CHECK(e.out * e.radius > e.v + 3);
    // the same at idle without throttle: it stalls and the car hops
    Car f;
    f.in.lever = 1, f.in.clutch = 1;
    f.Run(0.5);
    f.in.clutch = 0;
    f.brake = 4000;
    f.Run(1);
    CHECK(f.g.stalled && (f.events & GBX_EV_STALL));
    NEAR(f.g.omega, 0, 1);
    NEAR(f.v, 0, 0.3);
}

static void Stall()
{
    g_what = "stall";
    // braking to a stop in gear
    Car c;
    c.Rolling(3, 15, 0);
    c.brake = 7000;
    c.Run(5);
    CHECK(c.g.stalled && c.v < 0.1f);
    // no pedal, no engine: throttle does nothing
    c.in.throttle = 1;
    c.Run(1);
    CHECK(c.g.stalled && c.g.omega < 1);
    // clutch on the floor: the starter, and it runs
    c.events = 0, c.in.throttle = 0, c.in.clutch = 1;
    c.Run(0.5);
    CHECK((c.events & GBX_EV_CRANK) && c.g.stalled);
    RANGE(c.rpm(), 150, 300);
    c.Run(1.5);
    CHECK(!c.g.stalled && (c.events & GBX_EV_START));
    NEAR(c.rpm(), 600, 40);
    // the clutch pressed in time: it doesn't stall
    Car d;
    d.Rolling(3, 15, 0);
    d.brake = 7000, d.in.clutch = 1;
    d.Run(5);
    CHECK(!d.g.stalled);
    // started by rolling: out of gear in neutral, clutch up in second
    Car e;
    e.Rolling(2, 8, 0);
    e.g.stalled = 1, e.g.omega = 0, e.g.locked = 0, e.in.clutch = 1;
    e.Run(0.1);
    CHECK(e.g.stalled);
    e.in.clutch = 0;
    e.Run(0.8);
    CHECK(!e.g.stalled && (e.events & GBX_EV_START));
    RANGE(e.v, 5, 7.9);
    // left in gear with the engine off it stands on a slope that it rolls down out of gear
    Car p;
    p.in.lever = 1;
    p.g.gear = 1, p.g.stalled = 1, p.g.omega = 0;
    p.slope = 0.05f;
    p.Run(5);
    RANGE(p.v, -0.3, 0.05);
    p.in.lever = 0;
    p.Run(5);
    CHECK(p.v < -1);
}

static void LockedIsGt4()
{
    g_what = "closed clutch";
    // with the clutch closed the car is GT4's: the same speed as its own equation, tick for tick but for the springs
    Car c;
    c.Rolling(3, 20, 1);
    float v = c.v, out = c.out;
    bool cut = false;
    for (int i = 0; i < 360 * 3; i++)
    {
        const float dt = 1.0f / 360, w = 7.04f * out, E = Car::Pull(w), F = Car::Friction(w);
        const float tyre = std::clamp((out * c.radius - v) * 9000.0f, -c.grip, c.grip);
        cut = w >= c.s.redline ? true : w < c.s.redline - 500 * kRpm ? false : cut;
        out += (((cut ? 0 : E + F) - F) * 7.04f - tyre * c.radius) / (c.axle + c.s.je * 7.04f) * dt;
        v += (tyre - c.drag * v * v) / c.mass * dt;
        c.Tick();
    }
    CHECK(c.g.locked);
    NEAR(c.v, v, 0.06);
    // the throttle stamped on: the torque arrives through the springs, overshoots and settles
    Car d;
    d.Rolling(4, 25, 0);
    d.Run(1);
    const float before = d.g.passed;
    d.in.throttle = 1;
    d.Tick();
    const float first = d.g.passed;
    float top = 0;
    d.Run(0.3, [&](double) { top = std::max(top, d.g.passed); });
    const float after = d.g.passed;
    CHECK(before < 0 && after > 150);
    CHECK(first < before + 0.5f * (after - before));
    RANGE(top / after, 1.05, 1.8);
}

static void Shifts()
{
    g_what = "shift";
    for (int hz : {60, 120, 360})
        for (int from = 1; from < 6; from++)
        {
            Car c;
            c.hz = hz;
            c.Rolling(from, 0.9f * c.s.redline / c.s.ratio[from] * c.radius, 1);
            c.Shift(from + 1);
            CHECK(c.g.gear == from + 1);
            CHECK(!(c.events & (GBX_EV_GRIND | GBX_EV_STALL)));
            CHECK(c.g.wear[from + 1] == 0);
            c.Run(0.5);
            CHECK(c.g.locked);
            NEAR(c.g.omega, c.s.ratio[from + 1] * c.out, 0.01);
        }
    // down, with and without a blip: without one the clutch drags the engine up and the car is braked harder
    float loss[2];
    for (int blip = 0; blip < 2; blip++)
    {
        Car c;
        c.Rolling(4, 30, 0);
        const float v = c.v;
        c.Shift(3, 0.1, blip ? 0.55f : 0);
        CHECK(c.g.gear == 3 && !(c.events & GBX_EV_GRIND));
        loss[blip] = v - c.v;
    }
    CHECK(loss[1] < loss[0]);
    // over the gates: 5 to 2 touches 3 and 4 on the way
    Car g;
    g.Rolling(5, 20, 0);
    g.in.clutch = 1;
    g.Run(0.1);
    for (int at : {0, 4, 0, 3, 0}) g.in.lever = at, g.Run(0.03);
    g.in.lever = 2;
    g.Run(0.2);
    CHECK(g.g.gear == 2 && !(g.events & GBX_EV_GRIND));
}

static void NoClutch()
{
    g_what = "without the clutch";
    // out of gear needs none; into one it does
    Car c;
    c.Rolling(2, 15, 0.2f);
    c.in.lever = 0;
    c.Run(0.02);
    CHECK(c.g.gear == GBX_N);
    c.in.throttle = 1;
    c.Run(0.4);
    c.in.lever = 3;
    c.Run(0.6);
    CHECK(c.g.gear == GBX_N && (c.events & GBX_EV_GRIND) && c.g.grind > 0.2f);
    RANGE(c.g.wear[3], 0.02, 0.3);
    // engine brought to the gear's speed: it goes in without a sound
    Car d;
    d.Rolling(3, 25, 0.3f);
    d.in.lever = 0, d.in.throttle = 0;
    const float target = d.s.ratio[4] * d.out;
    d.Run(1, [&](double) { if (d.g.omega < target + 5 && !d.in.lever) d.in.lever = 4; });
    CHECK(d.g.gear == 4 && !(d.events & GBX_EV_GRIND) && d.g.wear[4] == 0);
    // throttle off: the synchroniser and the engine's own friction get there in the end, grinding
    Car e;
    e.Rolling(2, 20, 0.5f);
    e.in.lever = 3, e.in.throttle = 0;
    e.Run(2);
    CHECK(e.g.gear == 3 && (e.events & GBX_EV_GRIND));
    CHECK(e.g.wear[3] > 0 && e.g.wear[3] < 0.1f);
}

static void Broken()
{
    g_what = "worn out";
    Car c;
    c.Rolling(2, 15, 1);
    c.in.lever = 0;
    c.Run(0.5);
    c.in.lever = 3;
    c.Run(30);
    CHECK(c.g.wear[3] == 1);
    // the others work
    c.in.clutch = 1, c.in.throttle = 0, c.in.lever = 0;
    c.Run(0.3);
    c.events = 0, c.in.lever = 3;
    c.Run(1);
    CHECK(c.g.gear == GBX_N && (c.events & GBX_EV_BROKEN));
    c.in.lever = 2;
    c.Run(0.4);
    CHECK(c.g.gear == 2);
    // nothing wears without the option, however it is treated
    Car d;
    d.s.wear = 0;
    d.Rolling(2, 15, 1);
    d.in.lever = 0;
    d.Run(0.5);
    d.in.lever = 3;
    d.Run(30);
    for (float w : d.g.wear) CHECK(w == 0);
    CHECK(d.g.clutchWear == 0 && d.g.engineWear == 0);
}

static void Reverse()
{
    g_what = "reverse";
    Car c;
    c.in.clutch = 1;
    c.Run(0.4);
    c.in.lever = GBX_LEVER_R;
    c.Run(0.5);
    CHECK(c.g.gear == GBX_R);
    c.Run(0.5, [&](double) { c.in.throttle = c.rpm() < 3000 ? 0.5f : 0.05f; });
    c.Run(1.2, [&](double x) { c.in.clutch = float(0.7 - 0.6 * x / 1.2), c.in.throttle = 0.6f; });
    c.in.clutch = 0;
    c.Run(1);
    CHECK(c.v < -2 && !c.g.stalled && c.g.locked);
    // on the move it only grinds
    Car d;
    d.Rolling(2, 10, 0);
    d.in.clutch = 1, d.in.lever = GBX_LEVER_R;
    d.Run(1);
    CHECK(d.g.gear == GBX_N && (d.events & GBX_EV_GRIND) && d.g.wear[0] > 0);
    // a gate the car hasn't got is neutral
    Car e;
    e.in.clutch = 1, e.in.lever = 7;
    e.Run(0.5);
    CHECK(e.g.gear == GBX_N && e.g.want == GBX_N);
}

static void Heat()
{
    g_what = "heat";
    // holding the car on the clutch at full throttle: warm, fading, burnt; let go it cools
    Car c;
    c.in.lever = 1, c.in.clutch = 1;
    c.Run(0.4);
    c.in.clutch = 0.55f, c.in.throttle = 1, c.brake = 60000;
    double warn = 0, fade = 0, burn = 0;
    c.Run(25, [&](double x) {
        float closed, open;
        gt4_gbx_zone(&c.s, c.g.clutchWear, &closed, &open); // (the foot follows where it bites, and lets it up as it fades)
        c.in.clutch = open - (open - closed) * (x > 5 ? 0.6f : 0.364f);
        if (!warn && c.g.face > GBX_WARN) warn = x;
        if (!fade && c.g.face > GBX_FADE) fade = x;
        if (!burn && c.g.face > GBX_BURN) burn = x;
    });
    CHECK((c.events & GBX_EV_HOT) && (c.events & GBX_EV_BURNT));
    RANGE(warn, 0.5, 6);
    CHECK(fade > warn && burn > fade);
    CHECK(c.g.clutchWear > 0);
    CHECK(gt4_gbx_capacity(&c.g, &c.s) < 0.6f * c.s.lock);
    const float worn = c.g.clutchWear;
    c.in.throttle = 0, c.in.clutch = 1;
    c.Run(180);
    CHECK(c.g.face < 200 && c.g.clutchWear >= worn && c.g.clutchWear < worn + 0.3f);
    CHECK(gt4_gbx_capacity(&c.g, &c.s) < c.s.lock);
    // driven properly, a lap's worth of shifts leaves it cool
    Car d;
    d.Launch(4500, 0.7);
    for (int lap = 0; lap < 10; lap++)
    {
        for (int gear = 2; gear <= 4; gear++)
        {
            d.in.throttle = 1;
            d.Run(6, [&](double) { if (d.rpm() > 8500) d.in.throttle = 0.3f; });
            d.Shift(gear);
        }
        for (int gear = 3; gear >= 1; gear--)
        {
            d.in.throttle = 0, d.brake = 8000;
            while (d.v > 0.6f * d.s.redline / d.s.ratio[gear] * d.radius) d.Tick();
            d.brake = 0;
            d.Shift(gear, 0.1, 0.4f);
        }
    }
    RANGE(d.g.face, 60, 200);
    RANGE(d.g.clutchWear, 0.001, 0.03); // (used, not worn)
    for (float w : d.g.wear) CHECK(w == 0);
}

// the clutch of a tuning shop, and one that has seen a lot
static void Upgraded()
{
    g_what = "upgraded clutch";
    float room = 1, holds = 0, first = 0;
    for (int parts = 1; parts <= 4; parts++)
    {
        const Car c(GBX_H, parts);
        float closed, open;
        gt4_gbx_zone(&c.s, 0, &closed, &open);
        CHECK(open - closed < room && c.s.lock > holds && closed > first); // each bites shorter, holds more, and comes earlier on the way down
        room = open - closed, holds = c.s.lock, first = closed;
        CHECK(gt4_gbx_bite(&c.s, 0, closed) == 1 && gt4_gbx_bite(&c.s, 0, open) == 0);
        // it still pulls away, takes every gear, and the gearbox doesn't know the difference
        Car d(GBX_H, parts);
        d.in.lever = 1, d.in.clutch = 1;
        d.Run(0.6, [&](double) { d.in.throttle = d.rpm() < 4500 ? 0.6f : 0.05f; });
        d.Run(0.9, [&](double x) { d.in.clutch = float(open - (open - closed) * x / 0.9), d.in.throttle = 0.9f; });
        d.in.clutch = 0;
        CHECK(!d.g.stalled && d.To(12));
        for (int gear = 2; gear <= 6; gear++) d.Shift(gear), CHECK(d.g.gear == gear);
        CHECK(!(d.events & GBX_EV_GRIND));
    }
    // dropped on a change down without a blip, the racing clutch throws more at the wheels than the car's own
    float most[5]{};
    for (int parts = 1; parts <= 4; parts++)
    {
        Car c(GBX_H, parts);
        c.Rolling(5, 40, 0);
        c.in.throttle = 0;
        c.Shift(3);
        c.Rolling(3, 40, 0);
        c.g.omega = 0.5f * c.g.shaft, c.g.locked = 0, c.g.passed = 0;
        c.Run(0.1, [&](double) { most[parts] = std::max(most[parts], -c.g.passed); });
        NEAR(most[parts], c.s.lock, 0.02 * c.s.lock);
    }
    CHECK(most[4] > 1.8f * most[1]);
}

static void Held()
{
    g_what = "held on the grid";
    for (const int kind : { GBX_H, GBX_SEQ })
        for (int parts = 0; parts <= 4; parts++)
        {
            Car c(kind, parts);
            c.in.lever = 1, c.in.clutch = 1;
            c.Run(0.5f);
            if (kind == GBX_SEQ) c.in.shift = 1, c.Tick(), c.in.shift = 0, c.Run(0.5f);
            c.held = true, c.in.held = 1, c.in.throttle = 0.7f, c.in.clutch = 0;
            float passed = 0;
            for (int i = 0; i < 720; i++) c.Tick(), passed = std::max(passed, std::fabs(c.g.passed));
            if (!parts) { CHECK(passed > 0); continue; } // (a replay of the first build: as it was driven)
            CHECK(passed == 0 && c.g.gear == 1 && !c.g.stalled && c.g.omega > c.s.idle * 2);
            c.held = false, c.in.held = 0;
            c.Tick();
            CHECK(c.g.bite == 1); // the foot is off it: closed in the same tick
            c.Tick();
            CHECK(c.g.passed > 50);
        }
}

static void Worn()
{
    g_what = "worn clutch";
    for (int parts = 1; parts <= 4; parts++)
    {
        Car c(GBX_H, parts);
        float closed0, open0, closed1, open1, carries = 1e9f;
        gt4_gbx_zone(&c.s, 0, &closed0, &open0), gt4_gbx_zone(&c.s, 1, &closed1, &open1);
        NEAR(open0 - open1, 0.45, 0.001); // it bites higher up: the pedal comes nearly all the way before it takes
        for (float w = 0; w <= 1; w += 0.05f)
        {
            c.g.clutchWear = w;
            const float now = gt4_gbx_bite(&c.s, w, 0) * gt4_gbx_capacity(&c.g, &c.s);
            CHECK(now < carries), carries = now;
        }
    }
    const auto slips = [](int parts, float worn) { // full throttle in fourth, the foot off the clutch: how far the engine runs away
        Car c(GBX_H, parts);
        c.Rolling(4, 30, 1);
        c.g.clutchWear = worn;
        c.Run(3);
        return c.g.slip / kRpm;
    };
    NEAR(slips(1, 0.3f), 0, 1);
    NEAR(slips(1, 0.5f), 0, 1);
    CHECK(slips(1, 0.9f) > 200);
    CHECK(slips(1, 1) > slips(1, 0.9f));
    NEAR(slips(4, 0.9f), 0, 1); // (it has more to lose)
    // its life: some thousands of changes, some hundreds of launches; mistreated, a fraction of that
    const auto launch = [](float revs, double release) {
        Car c;
        c.Launch(revs, release);
        c.Run(1);
        return c.g.clutchWear;
    };
    const float calm = launch(3000, 0.7), hard = launch(7000, 1.5);
    RANGE(calm, 0.001, 0.01);
    CHECK(hard > 2 * calm && hard < 0.03f);
    Car s;
    s.Rolling(3, 25, 0.8f);
    const float before = s.g.clutchWear;
    s.Shift(4);
    s.Run(0.5);
    RANGE(s.g.clutchWear - before, 0.00003, 0.0005);
    // a foot that rests on the pedal
    Car r;
    r.Rolling(4, 30, 1);
    r.in.clutch = 0.5f;
    r.Run(5);
    CHECK(r.g.clutchWear > 5 * calm);
    // with wear off, and in the first build's, nothing of this
    Car n;
    n.s.wear = 0;
    n.Launch(7000, 1.5);
    CHECK(n.g.clutchWear == 0);
    Car o(GBX_H, 0);
    o.Launch(7000, 1.5);
    CHECK(o.g.clutchWear == 0);
    for (float p = 0; p <= 1; p += 0.05f) CHECK(gt4_gbx_bite(&o.s, 1, p) == gt4_gbx_bite(&o.s, 0, p));
}

static void Side()
{
    g_what = "side grip";
    const auto side = [](float past, float drag) { float much = 0; return gt4_gbx_side(past, drag, &much); };
    for (float drag = 0; drag <= 2; drag += 0.1f) CHECK(side(0.5f, drag) == 1); // the tyre still has some to give
    for (float past = 0; past <= 4; past += 0.1f) CHECK(side(past, 0.2f) == 1); // the engine braking of every bend
    float last = 1;
    for (float past = 0.6f; past < 4; past += 0.1f)
    {
        const float keeps = side(past, 1);
        CHECK(keeps < last && keeps > 0), last = keeps;
        CHECK(side(past, 0.35f) > keeps);
    }
    NEAR(side(1, 1), 0.78, 0.01);
    NEAR(side(2, 1), 0.39, 0.01);
    // the clutch has gripped and the engine lets go of the wheel: it slides until its slip is back, then holds again
    float much = 0;
    const float slides = gt4_gbx_side(1.8f, 1, &much);
    CHECK(gt4_gbx_side(1.8f, 0, &much) == slides && gt4_gbx_side(1, 0, &much) < 0.8f);
    CHECK(gt4_gbx_side(0.4f, 0, &much) == 1 && gt4_gbx_side(1, 0, &much) == 1);
}

static void MoneyShift()
{
    g_what = "too low a gear";
    Car c;
    c.Rolling(5, 0.95f * c.s.redline / c.s.ratio[5] * c.radius, 1);
    c.in.clutch = 1, c.in.throttle = 0;
    c.Run(0.1);
    c.in.lever = 2;
    c.Run(0.6);
    c.in.clutch = 0;
    c.Run(0.6);
    CHECK(c.events & GBX_EV_OVERREV);
    RANGE(c.g.engineWear, 0.05, 1);
    const float worn = c.g.engineWear;
    // and it is weaker afterwards
    Car a, b;
    a.Rolling(3, 20, 1), b.Rolling(3, 20, 1);
    b.g.engineWear = worn;
    a.Run(2), b.Run(2);
    CHECK(b.v < a.v - 0.1f);
    // the limiter alone does it no harm
    Car d;
    d.in.throttle = 1;
    d.Run(10);
    CHECK(d.g.engineWear == 0);
}

static void Kick()
{
    g_what = "clutch kick";
    // in second at middling revs the tyres hold; the clutch kicked with the engine up, they let go
    Car c;
    c.Rolling(2, 12, 0.6f);
    c.Run(0.5);
    CHECK(c.out * c.radius - c.v < 1);
    c.in.throttle = 1, c.in.clutch = 1;
    c.Run(0.25);
    c.in.clutch = 0;
    float spin = 0;
    c.Run(0.2, [&](double) { spin = std::max(spin, c.out * c.radius - c.v); });
    CHECK(spin > 1.0f);
}

static void Sequential()
{
    g_what = "sequential";
    Car c(GBX_SEQ);
    // R N 1 2: from neutral one pull is first
    c.in.clutch = 1;
    c.Run(0.3);
    c.in.shift = 1;
    c.Run(0.2);
    CHECK(c.g.gear == 1);
    c.in.shift = -1;
    c.Run(0.2);
    CHECK(c.g.gear == GBX_N);
    c.in.shift = -1;
    c.Run(0.2);
    CHECK(c.g.gear == GBX_R);
    c.in.shift = -1;
    c.Run(0.2);
    CHECK(c.g.gear == GBX_R);
    c.in.shift = 1;
    c.Run(0.2);
    c.in.shift = 1;
    c.Run(0.2);
    CHECK(c.g.gear == 1);
    // up on full throttle without the clutch, in well under a tenth of a second
    Car d(GBX_SEQ);
    for (int gear = 1; gear < 6; gear++)
    {
        d.Rolling(gear, 0.93f * d.s.redline / d.s.ratio[gear] * d.radius, 1);
        d.in.shift = 1;
        double when = 0;
        d.Run(0.3, [&](double x) { if (!when && d.g.gear == gear + 1) when = x; });
        RANGE(when, 0.03, 0.08);
        CHECK(d.g.locked && d.in.throttle == 1 && d.thr == 1);
        CHECK(!(d.events & (GBX_EV_GRIND | GBX_EV_STALL)));
        CHECK(d.g.wear[gear + 1] == 0);
    }
    // three pulls at once are three gears
    Car e(GBX_SEQ);
    e.Rolling(2, 20, 0.5f);
    e.in.shift = 1;
    e.Tick();
    e.in.shift = 1;
    e.Tick();
    e.in.shift = 1;
    e.Run(0.6);
    CHECK(e.g.gear == 5);
    // reverse isn't to be had on the move
    Car f(GBX_SEQ);
    f.Rolling(1, 10, 0);
    f.in.shift = -1;
    f.Run(0.2);
    CHECK(f.g.gear == GBX_N);
    f.in.shift = -1;
    f.Run(0.2);
    CHECK(f.g.gear == GBX_N && (f.events & GBX_EV_REFUSED));
    // it stalls like any car with a pedal
    Car h(GBX_SEQ);
    h.Rolling(1, 5, 0);
    h.brake = 8000;
    h.Run(3);
    CHECK(h.g.stalled);
    // without a pedal the car works the clutch: away on the throttle alone, a blip on the way down, no stall
    Car k(GBX_SEQ);
    k.in.pedal = 0;
    k.in.shift = 1;
    k.Run(0.3);
    CHECK(k.g.gear == 1 && !k.g.stalled && std::fabs(k.v) < 0.3f);
    k.in.throttle = 1;
    k.Run(3);
    CHECK(k.v > 8 && k.g.locked);
    k.Rolling(4, 30, 0);
    k.in.shift = -1;
    float blip = 0;
    k.Run(0.3, [&](double) { blip = std::max(blip, k.thr); });
    CHECK(blip == 1 && k.g.gear == 3 && k.g.locked);
    k.brake = 8000;
    k.Run(6);
    CHECK(!k.g.stalled && k.v < 0.1f);
}

static void Paddles()
{
    g_what = "paddles";
    Car c(GBX_PADDLE);
    c.in.pedal = 0;
    c.Rolling(1, 0, 0);
    c.Run(1);
    CHECK(!c.g.stalled);
    NEAR(c.v, 0, 0.2); // no creeping
    c.in.throttle = 0.5f;
    c.Run(0.6);
    CHECK(c.v > 0.2f); // it doesn't wait for the engine to be up
    c.brake = 9000, c.in.throttle = 0;
    c.Run(1.5);
    c.brake = 0, c.in.throttle = 1;
    RANGE((c.To(20, 10), c.t), 2, 8);
    CHECK(c.g.gear == 1 && c.g.locked);
    // up: a quarter of a second at most, the engine down to the next gear's speed
    c.Rolling(2, 0.9f * c.s.redline / c.s.ratio[2] * c.radius, 1);
    c.in.shift = 1;
    double when = 0;
    c.Run(0.4, [&](double x) { if (!when && c.g.gear == 3 && !c.g.phase) when = x; });
    RANGE(when, 0.15, 0.35);
    CHECK(c.g.face < 100); // the engine down before the clutch bites hard: it costs it little
    CHECK(c.g.locked && !(c.events & (GBX_EV_GRIND | GBX_EV_STALL)));
    // down with a blip; not into a gear that would over-rev it
    c.Rolling(4, 0.5f * c.s.redline / c.s.ratio[4] * c.radius, 0);
    c.in.shift = -1;
    c.Run(0.5);
    CHECK(c.g.gear == 3 && c.g.locked && !(c.events & GBX_EV_REFUSED));
    c.Rolling(4, 0.95f * c.s.redline / c.s.ratio[4] * c.radius, 0);
    c.in.shift = -1;
    c.Run(0.5);
    CHECK(c.g.gear == 4 && (c.events & GBX_EV_REFUSED));
    // braked to a stop it is in first, running
    c.brake = 9000;
    c.Run(12);
    CHECK(c.g.gear == 1 && !c.g.stalled && c.v < 0.1f);
    // however hard it is braked, to locked wheels, and wherever in its automatic changes it stops, the clutch opens in time
    for (float force = 2000; force <= 30000; force += 1000)
        for (float idle : {600.0f, 800.0f, 1000.0f})
            for (int gear = 2; gear <= 5; gear++)
            {
                Car b(GBX_PADDLE);
                b.in.pedal = 0, b.s.idle = idle * kRpm;
                b.Rolling(gear, 15, 0);
                b.brake = force;
                b.Run(3 + 15 * 1369 / force);
                CHECK(b.g.gear == 1 && !(b.events & GBX_EV_STALL) && b.rpm() > 0.9f * idle);
            }
    // no neutral or reverse below first
    c.brake = 0;
    c.in.shift = -1;
    c.Run(0.3);
    CHECK(c.g.gear == 1);
    // reverse with its button, at a standstill; up is first again
    c.in.reverse = 1;
    c.Run(0.4);
    CHECK(c.g.gear == GBX_R);
    c.in.throttle = 0.5f;
    c.Run(2);
    CHECK(c.v < -1);
    c.in.reverse = 0, c.in.throttle = 0, c.brake = 8000;
    c.Run(2);
    c.in.shift = 1;
    c.Run(0.4);
    CHECK(c.g.gear == 1);
    c.brake = 0;
    c.Rolling(3, 20, 0);
    c.in.reverse = 1;
    c.Run(0.3);
    CHECK(c.g.gear == 3);
}

static void Handover()
{
    g_what = "rolling start";
    // GT4 drove the car to the line in third; the lever is elsewhere: it stays in third until the driver takes it
    Car c;
    c.v = 25, c.out = c.v / c.radius;
    gt4_gbx_begin(&c.g, &c.s, 3, 7.04f * c.out, c.out, 0);
    c.in.lever = 0, c.in.throttle = 1;
    c.Run(1);
    CHECK(c.g.gear == 3 && c.g.locked);
    c.in.clutch = 1;
    c.Run(0.1);
    CHECK(c.g.gear == GBX_N);
    c.in.lever = 4;
    c.Run(0.3);
    CHECK(c.g.gear == 4);
    Car d;
    d.v = 25, d.out = d.v / d.radius;
    gt4_gbx_begin(&d.g, &d.s, 3, 7.04f * d.out, d.out, 1);
    d.in.lever = 1;
    d.Run(0.5);
    CHECK(d.g.gear == 3);
    d.in.lever = 3;
    d.Run(0.1);
    CHECK(d.g.gear == 3 && !d.g.kept);
    d.in.lever = 0;
    d.Run(0.1);
    CHECK(d.g.gear == GBX_N);
}

static void Grid()
{
    g_what = "held on the grid";
    Car c;
    c.held = true;
    c.in.clutch = 1, c.in.lever = 1;
    c.Run(2, [&](double) { c.in.throttle = c.rpm() < 5000 ? 0.7f : 0.05f; });
    CHECK(c.g.gear == 1 && c.v == 0 && !c.g.stalled);
    RANGE(c.rpm(), 4000, 6000);
    c.held = false;
    c.Run(1, [&](double x) { c.in.clutch = float(std::max(0.0, 0.7 - x)), c.in.throttle = 1; });
    CHECK(c.v > 3);
    // let up in gear against the brakes: it stalls, as it would
    Car d;
    d.held = true;
    d.in.clutch = 1, d.in.lever = 1;
    d.Run(0.5);
    d.in.clutch = 0;
    d.Run(1);
    CHECK(d.g.stalled && d.v == 0);
}

// the same feet and hand at any tick rate give nearly the same drive; at the same rate, the very same
static void Rates()
{
    g_what = "tick rates";
    float v[4];
    int i = 0;
    for (int hz : {60, 120, 360, 720})
    {
        Car c;
        c.hz = hz;
        c.Launch(4500, 0.8);
        c.Run(1.5);
        c.Shift(2);
        c.Run(2);
        c.Shift(3);
        c.Run(1);
        v[i++] = c.v;
    }
    for (int k = 0; k < 3; k++) NEAR(v[k], v[3], 0.02 * v[3] + 0.2);
    auto drive = [] {
        Car c;
        c.Launch(5000, 0.5);
        c.Run(2);
        c.Shift(2, 0.03);
        c.Run(1);
        c.in.lever = 3;
        c.Run(1);
        return c;
    };
    const Car a = drive(), b = drive();
    CHECK(!std::memcmp(&a.g, &b.g, sizeof a.g) && a.v == b.v && a.out == b.out);
}

// whatever feet and hand do, no number runs away and the friction only ever takes energy
static void Wild()
{
    g_what = "anything goes";
    unsigned seed = 1;
    auto rnd = [&] { return seed = seed * 1664525u + 1013904223u, (seed >> 8) % 1000; };
    for (int run = 0; run < 60; run++)
    {
        Car c(run % 3 + 1);
        c.hz = run % 2 ? 360 : 60;
        c.in.pedal = run % 3 != 2 && run % 4 != 0;
        if (run % 5 == 0) c.s.je = 0.05f, c.axle = 3;       // a light one
        if (run % 5 == 1) c.s.je = 1.2f, c.s.lock = 1500; // a heavy one
        bool sane = true, spec = true;
        for (int step = 0; step < 400; step++)
        {
            if (rnd() < 300) c.in.clutch = float(rnd()) / 999;
            if (rnd() < 300) c.in.throttle = float(rnd()) / 999;
            if (rnd() < 200) c.in.lever = rnd() % 9 == 8 ? GBX_LEVER_R : int(rnd() % 8);
            if (rnd() < 200) c.in.shift = rnd() % 2 ? 1 : -1;
            c.in.reverse = rnd() < 50;
            c.brake = rnd() < 200 ? 9000.0f : 0.0f;
            c.Run(0.1);
            const gt4_gbx& g = c.g;
            sane &= std::isfinite(c.v) && std::isfinite(g.omega) && std::isfinite(g.shaft) && std::isfinite(g.passed) && std::isfinite(g.face);
            sane &= g.omega >= 0 && g.omega < 4 * c.s.redline && std::fabs(c.v) < 150 && std::fabs(g.passed) <= c.s.lock * 1.001f && g.face >= 0;
            spec &= g.gear >= -1 && g.gear <= c.s.gears && g.want >= -1 && g.want <= c.s.gears;
        }
        CHECK(sane);
        CHECK(spec);
    }
}

static void Drives(const char* path)
{
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "drive,t,rpm,shaft,kmh,gear,clutch,throttle,torque,face\n");
    auto row = [&](const char* name, const Car& c) {
        fprintf(f, "%s,%.4f,%.0f,%.0f,%.2f,%d,%.2f,%.2f,%.1f,%.1f\n", name, c.t, c.rpm(), c.g.shaft / kRpm, c.v * 3.6, c.g.gear, c.in.clutch, c.thr, c.g.passed, c.g.face);
    };
    for (int type : {GBX_H, GBX_SEQ, GBX_PADDLE})
    {
        Car c(type);
        const char* name = type == GBX_H ? "H" : type == GBX_SEQ ? "sequential" : "paddles";
        c.in.pedal = type != GBX_PADDLE;
        if (type == GBX_PADDLE) c.Rolling(1, 0, 0);
        double shifted = -1;
        for (int i = 0; i < 360 * 14; i++)
        {
            const double x = c.t;
            if (type != GBX_PADDLE && x < 2.2)
            {
                c.in.lever = 1, c.in.shift = type == GBX_SEQ && i == 100 ? 1 : 0;
                c.in.clutch = float(std::clamp(1.0 - (x - 1.0) / 1.0, 0.0, 1.0));
                c.in.throttle = x < 1.0 ? (c.rpm() < 4500 ? 0.6f : 0.05f) : 1.0f;
            }
            else if (c.rpm() > 8800 && c.g.gear >= 1 && c.g.gear < 5 && x - shifted > 1)
            {
                shifted = x;
                if (type == GBX_H) { const int to = c.g.gear + 1; for (int k = 0; k < 170; k++) { const double y = k / 360.0; c.in.clutch = y < 0.3 ? float(std::min(1.0, y / 0.06)) : float(std::max(0.0, 1 - (y - 0.3) / 0.15)); c.in.throttle = y < 0.3 ? 0 : float(std::min(1.0, (y - 0.3) / 0.15)); c.in.lever = y < 0.1 ? to - 1 : y < 0.18 ? 0 : to; c.Tick(); row(name, c); } c.in.clutch = 0; c.in.throttle = 1; }
                else c.in.shift = 1;
            }
            else if (x >= 2.2 || type == GBX_PADDLE) c.in.throttle = 1;
            c.Tick();
            row(name, c);
        }
    }
    fclose(f);
}

// How much of a sound is at one pitch: its share of the whole's power, 0..1
static double Share(const std::vector<float>& x, double hz)
{
    double re = 0, im = 0, all = 0;
    for (size_t i = 0; i < x.size(); i += 2)
        re += x[i] * std::cos(2 * 3.14159265358979 * hz * double(i / 2) / 48000), im += x[i] * std::sin(2 * 3.14159265358979 * hz * double(i / 2) / 48000), all += x[i] * x[i];
    return all > 0 ? 2 * (re * re + im * im) / (double(x.size() / 2) * all) : 0;
}
static double Loud(const std::vector<float>& x, int side)
{
    double all = 0;
    for (size_t i = size_t(side); i < x.size(); i += 2)
        all += x[i] * x[i];
    return std::sqrt(all / double(x.size() / 2));
}
static void Sound()
{
    g_what = "sound";
    using hal::rygar::GearboxSound;
    const auto play = [](GearboxSound& s, const GearboxSound::Wanted& w, int ms) {
        std::vector<float> all;
        for (int i = 0; i < ms / 10; i++)
        {
            std::vector<float> part(960);
            s.Render(part.data(), 480, w);
            all.insert(all.end(), part.begin(), part.end());
        }
        for (const float v : all)
            if (!(std::fabs(v) <= 1.2f)) { CHECK(!"within bounds"); break; }
        return all;
    };
    GearboxSound s;
    CHECK(s.Silent());
    RANGE(Loud(play(s, {}, 100), 0), 0, 0);
    GearboxSound::Wanted w;
    w.grind = 1, w.teeth = 1500, w.left = 1, w.right = .5f;
    play(s, w, 200); // (it has come in)
    const auto grind = play(s, w, 1000);
    CHECK(!s.Silent());
    RANGE(Loud(grind, 0), .15, .5);
    NEAR(Loud(grind, 1) / Loud(grind, 0), .5, .01);
    w.grind = .2f;
    play(s, w, 200);
    RANGE(Loud(play(s, w, 1000), 0) / Loud(grind, 0), .3, .6);
    CHECK(Share(grind, 440) < .02); // (a scrape, no note)
    w.grind = 0;
    const auto end = play(s, w, 200);
    CHECK(s.Silent());
    NEAR(end[end.size() - 2], 0, .001);
    // the starter: 244 rpm, its teeth sing at 130 times that, and a cylinder that compresses is heard in its level
    w = {};
    w.starter = 1, w.crank = 244 / 60.0f, w.left = w.right = 1;
    play(s, w, 400);
    const auto start = play(s, w, 1000);
    RANGE(Loud(start, 0), .1, .4);
    double most = 0, at = 0;
    for (double hz = 100; hz < 3000; hz += 1)
        if (const double v = Share(start, hz); v > most) most = v, at = hz;
    NEAR(at, 244 / 60.0 * 130 * .95, 30);
    float jump = 0;
    GearboxSound fresh;
    const auto in = play(fresh, w, 30); // it comes in without a click
    for (size_t i = 2; i < in.size() && i < 200; i += 2)
        jump = std::max(jump, std::fabs(in[i] - in[i - 2]));
    CHECK(jump < .02f);
}

int main(int argc, char** argv)
{
    Clutch(), Idle(), Launches(), Stall(), LockedIsGt4(), Shifts(), NoClutch(), Broken(), Reverse(), Heat(), Upgraded(), Held(), Worn(), Side(), MoneyShift(), Kick();
    Sequential(), Paddles(), Handover(), Grid(), Rates(), Wild(), Sound();
    if (argc > 2) g_parts = atoi(argv[2]); // (0: the first build's clutch)
    if (argc > 1) Drives(argv[1]);
    printf("gearbox: %d checks, %d failed\n", g_done, g_bad);
    return g_bad != 0;
}
