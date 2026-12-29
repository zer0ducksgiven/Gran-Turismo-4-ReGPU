// Checks src/game/include/gt4port_clutch.h (the driver's clutch pedal) against a toy car: a crude engine in front of
// the clutch, the car's inertia behind it, stepped in the order the game's functions use the header:
//   func_00350FB8 (the pedal decides the state) -> func_0036D818 (the torque the state lets through, and the engine
//   speed while slipping) -> func_003519B8 (the engine speed in the other states, and the lock).
// The toy's numbers are those of a small car in first gear (an engine of about 100 N*m, 0.25 kg*m^2; the car about
// 0.8 kg*m^2 as seen from the engine), not the game's: the header's constants are relative to the torque it sees, so
// only the behaviour is checked here, not the feel (that wants the game and the wheel).
//   bash tests/clutch/run_unit.sh
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

#include "../../src/game/include/gt4port_clutch.h"

GT4Clutch gt4port_clutch;
unsigned gt4port_phys_serial;

static int g_fail = 0;
#define CHECK(cond, ...)                                                                                      \
    do {                                                                                                      \
        if (!(cond)) {                                                                                        \
            ++g_fail;                                                                                         \
            std::printf("FAIL line %d: %s -- ", __LINE__, #cond);                                             \
            std::printf(__VA_ARGS__);                                                                         \
            std::printf("\n");                                                                                \
        }                                                                                                     \
    } while (0)

static const float kRpm = 0.10471976f; // rad/s per rpm
static const int kIdleRpm = 900;
static const float kIdle = kIdleRpm * kRpm;

// full-throttle torque and friction torque at engine speed w (the game's f4E8 and f4EC)
static float wot_at(float w)
{
    const float rpm = w / kRpm;
    float curve = 0.55f + 0.45f * std::sin((rpm - 1000.0f) / 6000.0f * 3.14159f);
    if (rpm > 6800.0f)
        curve *= std::fmax(0.0f, (7000.0f - rpm) / 200.0f);
    return 100.0f * curve;
}
static float fric_at(float w) { return 40.0f * (w / kRpm) / 3000.0f; }

struct Rig {
    int mode = 1;          // the game's state byte: 0 open, 1 locked, 2 slipping, 3 a gear change
    float wEng = kIdle;    // engine speed
    float wSide = 0.0f;    // the wheel side's speed (the gear ratio folded in)
    float Je = 0.25f;      // engine inertia
    float Jcar = 0.8f;     // the car's inertia, engine side
    float drag = 0.01f;    // drag torque per rad/s, engine side
    float lastTc = 0.0f;   // the signed torque the driveline got this tick
    float lastEngineLoss = 0.0f;
    float lastDriveGain = 0.0f;
    float minEng = 1e9f;

    void step(float e, float thr, float dt)
    {
        const float invJ = 1.0f / Je;
        const float wot = wot_at(wEng), fric = fric_at(wEng);
        const int rpmInt = std::max((int)(wEng / kRpm), kIdleRpm - 1); // func_00350F48's floor
        // --- func_00350FB8: the pedal decides the state
        const float cap = gt4_clutch_capacity(e, wot);
        const float te = gt4_clutch_engine_torque(thr, wot, fric);
        mode = gt4_clutch_state(mode, e, cap, te, rpmInt, kIdleRpm);
        const float f50C = wEng, f510 = wSide;
        // --- func_0036D818: the torque
        float tc = 0.0f, Jeff = Jcar;
        lastEngineLoss = 0.0f;
        if (mode == 1) {
            tc = te;
            Jeff = Jcar + Je; // the engine's inertia is joined to the driveline ("idle" in the game)
        } else if (mode == 2) {
            float mag = gt4_clutch_slip_torque(e, wot, te, invJ, f50C, f510, kIdle);
            tc = f50C < f510 ? -mag : mag;
            wEng += (te - tc) * invJ * dt;
            if (wEng < kIdle)
                wEng = kIdle; // the idle governor (func_0036D818's port: line)
            lastEngineLoss = tc;
        }
        const float before = wSide;
        wSide += (tc - drag * wSide) / Jeff * dt;
        lastDriveGain = tc;
        (void)before;
        lastTc = tc;
        // --- func_003519B8: the engine speed, the lock
        if (mode == 0) {
            wEng += te * invJ * dt;
            if (wEng < kIdle)
                wEng = kIdle;
        } else if (mode == 1) {
            wEng = wSide;
        } else if (mode == 2) {
            const bool crossed = (f50C <= f510 && wSide <= wEng) || (f510 <= f50C && wEng <= wSide);
            if (gt4_clutch_lock(crossed, wEng, wSide, kIdle)) {
                mode = 1;
                wEng = wSide;
            }
        }
        if (wEng < minEng)
            minEng = wEng;
    }
};

static void test_functions()
{
    // capacity: linear in the pedal, 1.5 x the full-throttle torque
    CHECK(gt4_clutch_capacity(1.0f, 100.0f) == 150.0f, "full");
    CHECK(gt4_clutch_capacity(0.5f, 100.0f) == 75.0f, "half");
    CHECK(gt4_clutch_capacity(0.0f, 100.0f) == 0.0f, "home");
    CHECK(gt4_clutch_capacity(2.0f, 100.0f) == 150.0f && gt4_clutch_capacity(-1.0f, 100.0f) == 0.0f, "clamped");
    CHECK(gt4_clutch_capacity(1.0f, -5.0f) == 0.0f, "no negative capacity");
    // the engine's torque at throttle x
    CHECK(gt4_clutch_engine_torque(1.0f, 100.0f, 20.0f) == 100.0f, "wot");
    CHECK(gt4_clutch_engine_torque(0.0f, 100.0f, 20.0f) == -20.0f, "friction at closed throttle");
    // the state: home opens from any state, open + pedal -> slipping, a locked clutch slips when overloaded or under idle
    for (int m = 0; m < 4; ++m)
        CHECK(gt4_clutch_state(m, 0.0f, 0.0f, 50.0f, 3000, kIdleRpm) == 0, "pedal home opens from %d", m);
    CHECK(gt4_clutch_state(0, 0.4f, 60.0f, 50.0f, 3000, kIdleRpm) == 2, "open -> slipping");
    CHECK(gt4_clutch_state(1, 1.0f, 150.0f, 100.0f, 3000, kIdleRpm) == 1, "locked stays");
    CHECK(gt4_clutch_state(1, 0.3f, 45.0f, 100.0f, 3000, kIdleRpm) == 2, "overloaded slips");
    CHECK(gt4_clutch_state(1, 0.3f, 45.0f, -100.0f, 3000, kIdleRpm) == 2, "overloaded by engine braking slips");
    CHECK(gt4_clutch_state(1, 1.0f, 150.0f, 10.0f, kIdleRpm - 1, kIdleRpm) == 2, "under idle slips");
    CHECK(gt4_clutch_state(3, 0.5f, 75.0f, 10.0f, 3000, kIdleRpm) == 3, "a gear change stays");
    CHECK(gt4_clutch_state(2, 0.5f, 75.0f, 10.0f, 3000, kIdleRpm) == 2, "slipping stays");
    // slip torque: never more than the capacity, never negative, eases off as the speeds meet
    const float invJ = 4.0f;
    for (float e : {0.1f, 0.5f, 1.0f})
        for (float dw : {-300.0f, -20.0f, -1.0f, 0.0f, 1.0f, 20.0f, 300.0f}) {
            const float we = 400.0f, ww = we - dw;
            const float tc = gt4_clutch_slip_torque(e, 100.0f, 60.0f, invJ, we, ww, kIdle);
            CHECK(tc >= 0.0f && tc <= gt4_clutch_capacity(e, 100.0f) + 1e-3f, "bounded: e=%g dw=%g tc=%g", e, dw, tc);
        }
    CHECK(gt4_clutch_slip_torque(1.0f, 100.0f, 60.0f, invJ, 400.0f, 100.0f, kIdle) == 150.0f, "far apart: the capacity");
    const float near = gt4_clutch_slip_torque(1.0f, 100.0f, 60.0f, invJ, 400.0f, 399.0f, kIdle);
    CHECK(near < 150.0f && near > 0.0f, "close: eased, %g", near);
    // the engine never goes under idle by the clutch: at idle, driving the wheels, it carries no more than the engine gives
    const float atIdle = gt4_clutch_slip_torque(1.0f, 100.0f, 12.0f, invJ, kIdle, 0.0f, kIdle);
    CHECK(atIdle <= 12.0f + 1e-3f, "at idle the clutch carries what the engine gives: %g", atIdle);
    // the lock
    CHECK(gt4_clutch_lock(1, 300.0f, 250.0f, kIdle) == 1, "crossed");
    CHECK(gt4_clutch_lock(0, 300.0f, 297.5f, kIdle) == 1, "within sync");
    CHECK(gt4_clutch_lock(0, 300.0f, 290.0f, kIdle) == 0, "apart");
    CHECK(gt4_clutch_lock(1, kIdle, kIdle + 2.0f, kIdle) == 0, "no lock with the wheel side at idle");
}

// a launch: stationary in gear, the engine at idle, the pedal let out over `secs`, the throttle held
static void launch(float dt, float secs, float thr, Rig &r, float *lockedAt)
{
    r = Rig();
    r.mode = 0;
    *lockedAt = -1.0f;
    float prevSide = 0.0f;
    const int n = (int)(8.0f / dt);
    for (int i = 0; i < n; ++i) {
        const float t = i * dt;
        const float e = t < 0.3f ? 0.0f : std::fmin(1.0f, (t - 0.3f) / secs);
        r.step(e, thr, dt);
        // (the clutch driving the wheels never slows the car; engine braking dragging at it is another matter)
        CHECK(r.lastTc <= 0.0f || r.wSide >= prevSide - 1e-3f, "the car never slows while the clutch drives it (t=%g)", t);
        prevSide = r.wSide;
        if (*lockedAt < 0.0f && r.mode == 1)
            *lockedAt = t;
    }
}

static void test_launch(float dt)
{
    Rig r;
    float lockedAt;
    launch(dt, 1.5f, 0.6f, r, &lockedAt);
    CHECK(lockedAt > 0.3f, "locks (t=%g) dt=%g", lockedAt, dt);
    CHECK(r.mode == 1 && std::fabs(r.wEng - r.wSide) < 1e-3f, "ends locked and equal: mode %d", r.mode);
    CHECK(r.minEng >= kIdle - 1e-3f, "the engine never stalls: min %g rpm", r.minEng / kRpm);
    CHECK(r.wSide > 100.0f, "the car got going");
}

static void test_open(float dt)
{
    // driving locked, then the pedal pressed home with the throttle on: the engine free-revs at once, and the wheels get nothing
    Rig r;
    r.mode = 1;
    r.wSide = r.wEng = 2500.0f * kRpm;
    for (int i = 0; i < (int)(1.0f / dt); ++i)
        r.step(1.0f, 0.0f, dt); // coasting locked
    const float coast = r.wSide;
    r.step(0.0f, 1.0f, dt);
    CHECK(r.mode == 0, "open at once");
    CHECK(r.lastTc == 0.0f, "no torque to the wheels with the pedal home");
    const float w0 = r.wEng;
    for (int i = 0; i < (int)(0.3f / dt); ++i) {
        r.step(0.0f, 1.0f, dt);
        CHECK(r.lastTc == 0.0f, "still nothing to the wheels");
    }
    CHECK(r.wEng > w0 + 50.0f * kRpm, "the engine free-revs: %g -> %g rpm", w0 / kRpm, r.wEng / kRpm);
    CHECK(r.wSide < coast && r.wSide > 0.9f * coast, "the car only coasts");
    // pressed home at a standstill, in gear: the engine revs from idle, the car does not move
    Rig s;
    s.mode = 1;
    s.wEng = s.wSide = 0.0f;
    for (int i = 0; i < (int)(1.0f / dt); ++i)
        s.step(0.0f, 0.8f, dt);
    CHECK(s.wSide == 0.0f && s.mode == 0, "standing still with the pedal home");
    CHECK(s.wEng > kIdle + 1000.0f * kRpm, "and the engine revs freely: %g rpm", s.wEng / kRpm);
}

static void test_slip_is_not_binary(float dt)
{
    // a partly let out pedal at full throttle slips for good, carrying about its capacity
    Rig r;
    r.mode = 2;
    r.wEng = 3000.0f * kRpm;
    r.wSide = 200.0f * kRpm;
    float carried = 0.0f;
    for (int i = 0; i < (int)(3.0f / dt); ++i) {
        r.step(0.3f, 1.0f, dt);
        carried = r.lastTc;
    }
    CHECK(r.mode == 2 && r.wEng > r.wSide + 30.0f, "still slipping at 0.3: mode %d engine %g wheel side %g rpm", r.mode,
          r.wEng / kRpm, r.wSide / kRpm);
    const float cap = gt4_clutch_capacity(0.3f, wot_at(r.wEng));
    CHECK(std::fabs(carried - cap) < 0.05f * cap + 1.0f, "carries its capacity: %g of %g", carried, cap);
    // more pedal, more torque to the wheels
    float prev = -1.0f;
    for (float e : {0.1f, 0.2f, 0.3f, 0.4f, 0.5f}) {
        Rig q;
        q.mode = 2;
        q.wEng = 3500.0f * kRpm;
        q.wSide = 500.0f * kRpm;
        q.step(e, 1.0f, dt);
        CHECK(q.lastTc > prev, "torque to the wheels grows with the pedal (e=%g: %g)", e, q.lastTc);
        prev = q.lastTc;
    }
}

static void test_reaction(float dt)
{
    // the engine loses what the driveline gains: one torque, opposite signs
    Rig r;
    r.mode = 2;
    r.wEng = 4000.0f * kRpm;
    r.wSide = 1000.0f * kRpm;
    for (int i = 0; i < 20; ++i) {
        const float w0 = r.wEng;
        const float te = gt4_clutch_engine_torque(0.7f, wot_at(r.wEng), fric_at(r.wEng));
        r.step(0.4f, 0.7f, dt);
        if (r.mode != 2)
            break;
        const float expectedDw = (te - r.lastTc) * (1.0f / r.Je) * dt;
        CHECK(std::fabs((r.wEng - w0) - expectedDw) < 1e-3f, "engine speed change = (te - tc)/J dt");
    }
}

static void test_rolling_into_gear_below_idle(float dt)
{
    // pedal let out in gear at a standstill with the throttle closed: the engine stays at idle, the car creeps, nothing stalls
    Rig r;
    r.mode = 1;
    r.wEng = r.wSide = 0.0f;
    for (int i = 0; i < (int)(4.0f / dt); ++i)
        r.step(1.0f, 0.0f, dt);
    CHECK(r.minEng >= 0.0f && r.wEng >= kIdle - 1e-3f, "engine at or over idle: %g rpm", r.wEng / kRpm);
}

static void test_rates_agree()
{
    // the launch ends in the same place at the game's 60 Hz and the port's 360 Hz
    Rig a, b;
    float la, lb;
    launch(1.0f / 60.0f, 1.5f, 0.6f, a, &la);
    launch(1.0f / 360.0f, 1.5f, 0.6f, b, &lb);
    CHECK(std::fabs(la - lb) < 0.5f, "locks about as soon: %g vs %g s", la, lb);
    CHECK(std::fabs(a.wSide - b.wSide) < 0.05f * b.wSide, "same speed after 8 s: %g vs %g rpm", a.wSide / kRpm, b.wSide / kRpm);
}

int main()
{
    test_functions();
    for (float dt : {1.0f / 60.0f, 1.0f / 360.0f}) {
        test_launch(dt);
        test_open(dt);
        test_slip_is_not_binary(dt);
        test_reaction(dt);
        test_rolling_into_gear_below_idle(dt);
    }
    test_rates_agree();
    if (g_fail == 0)
        std::printf("clutch pedal tests: all passed\n");
    return g_fail == 0 ? 0 : 1;
}
