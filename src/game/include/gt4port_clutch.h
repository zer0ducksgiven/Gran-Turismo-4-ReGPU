/* A driver-operated clutch for the human-driven car (gt4.ini wheel_clutch_sim).
 *
 * What GT4 has: the engine is joined to the wheels by a clutch the game works by itself, a state byte
 * (the sub-block's +0x522, "mode" in the overrides):
 *     0 open (free-running engine, nothing to the wheels)     1 locked (engine speed = wheels' speed x ratio)
 *     2 slipping (a launch, or after a stop)                  3 a gear change
 * func_00350FB8 decides the state from the speed, the brake and the engine speed, func_0036D818 works the torque the
 * state lets through, func_003519B8 the engine's speed and when the clutch locks.
 *
 * What this does: while a pedal is bound, the pedal decides the state instead of func_00350FB8's rules, and the
 * torque a slipping clutch (state 2) passes is what the pedal lets it carry. Open, locked and the gear change (3)
 * are the game's own code paths, unchanged. The design is the pedal clutch of GT3 Revisited / GT4 SpecII Revisited
 * (both MIT licensed, github.com/matt-pulsipher/GT3-revisited, github.com/sxdot/GT4-SpecII-Revisited), whose
 * routines match this game's own function by function; this is written again for the decompiled functions.
 *
 *   pedal request e   0 (pressed home) .. 1 (let out): the host's gt4_wheel_clutch(), after the pedal range
 *                     (wheel_clutch_engaged / wheel_clutch_grip) is applied there
 *   capacity          e x GT4_CLUTCH_CAP x the engine's full-throttle torque at its speed (the sub-block's f4E8)
 *   state             e == 0: open, from any state. Open and e > 0: slipping. Locked: slipping again when the
 *                     capacity is less than the engine's torque, or the engine is under idle. A gear change (3)
 *                     stays until the speeds meet.
 *   slipping torque   the capacity, but no more than eases the engine to the speed it is pulled to over
 *                     GT4_CLUTCH_EASE seconds (down to the wheel side or to idle, whichever comes first, so the
 *                     engine never stalls; up to the wheel side when the wheels pull it): the lock comes without a
 *                     jolt. The engine gets what the clutch does not take: w += (te - tc) / J x dt, and the
 *                     driveline gets tc (the same torque, opposite sign: action and reaction).
 *   lock              the speeds cross or come within GT4_CLUTCH_SYNC, with the wheel side GT4_CLUTCH_FLOOR above
 *                     idle (below idle the clutch slips, and locking there would chatter).
 *
 * Active only for the human-driven car of player 0 in a live (not replay, not network) race, in a gearbox the
 * pedal can work (not the automatic styles, not stepless, one-speed, hybrid or electric ones), with a pedal bound
 * and wheel_clutch_sim on. Anything else: the game's own clutch, untouched.
 *
 * NOT replay-safe: a replay re-runs the physics from the recorded pad packets, which do not hold the pedal.
 */
#ifndef GT4PORT_CLUTCH_H
#define GT4PORT_CLUTCH_H

#ifdef __cplusplus
extern "C" {
#endif

#define GT4_CLUTCH_CAP 1.5f   /* fully let out, the clutch carries this many times the full-throttle torque */
#define GT4_CLUTCH_EASE 0.15f /* s: a slipping clutch eases the engine to the speed it is pulled to over this */
#define GT4_CLUTCH_SYNC 3.0f  /* rad/s: speeds this near (about 29 rpm) lock */
#define GT4_CLUTCH_FLOOR 5.0f /* rad/s: the wheel side must be this far over idle for a lock (about 48 rpm) */

typedef struct GT4Clutch {
    int live;          /* a live race step: not playback, not a network race (func_0034DB30 sets it) */
    unsigned serial;   /* the physics tick the decision below is for (gt4port_phys_serial) */
    const void *car;   /* the car it is for; 0: nothing this tick */
    int active;        /* the pedal works this car's clutch this tick */
    float engage;      /* the pedal, 0 (home) .. 1 (let out) */
} GT4Clutch;

extern GT4Clutch gt4port_clutch;     /* func_0034DB30.cpp */
extern unsigned gt4port_phys_serial; /* func_0034DB30.cpp: counts physics ticks */

/* src/host/wheel.cpp. The pedal as an engagement, 0 (pressed home) .. 1 (let out), after the pedal range; below 0:
   no clutch simulation (off in gt4.ini, no wheel, or no clutch axis). */
float gt4_wheel_clutch(void);
/* src/host/wheel.cpp. The trace (gt4.ini wheel_clutch_log): nonzero when on; gt4_clutch_trace appends a line
   to gt4_clutch_trace.csv, one per physics tick of the player's car. */
int gt4_clutch_log_on(void);
void gt4_clutch_trace(int serial, int mode, int gear, int style, int active, float engage, float rpm, float wheelSide,
                      float engineTorque, float clutchTorque, float capacity, float speed);

static inline float gt4_clutch_abs(float x) { return x < 0.0f ? -x : x; }

/* The torque the clutch can carry: the pedal times the full-throttle torque (wot) at the engine's speed. */
static inline float gt4_clutch_capacity(float e, float wot)
{
    const float f = e < 0.0f ? 0.0f : (e > 1.0f ? 1.0f : e);
    return f * GT4_CLUTCH_CAP * (wot > 0.0f ? wot : 0.0f);
}

/* The engine's torque at throttle x (func_00355410: x of the full-throttle torque plus the friction, less the
   friction): the torque the clutch is asked to carry. */
static inline float gt4_clutch_engine_torque(float x, float wot, float fric) { return x * (wot + fric) - fric; }

/* The clutch state after the pedal's request: mode 0 open, 1 locked, 2 slipping, 3 a gear change (kept).
   cap: gt4_clutch_capacity; te: gt4_clutch_engine_torque; rpm, idle: the engine's and the idle speed in rpm. */
static inline int gt4_clutch_state(int mode, float e, float cap, float te, int rpm, int idle)
{
    if (e <= 0.0f)
        return 0;
    if (mode == 0)
        return 2;
    if (mode == 1 && (cap < gt4_clutch_abs(te) || rpm < idle))
        return 2;
    return mode;
}

/* The magnitude of the torque a slipping clutch passes this tick. e: the pedal; wot: full-throttle torque; te: the
   engine's torque; invJ: 1 / the engine's inertia (the game's gear->fC8); wEng, wWheel: the engine's and the wheel
   side's speed at the start of the tick; wIdle: the idle speed (rad/s). The caller applies the sign (negative when
   the wheels run faster than the engine). */
static inline float gt4_clutch_slip_torque(float e, float wot, float te, float invJ, float wEng, float wWheel,
                                           float wIdle)
{
    float tc = gt4_clutch_capacity(e, wot);
    if (!(invJ > 0.0f))
        return tc;
    const float ease = invJ * GT4_CLUTCH_EASE; /* 1 / (J / EASE) */
    float limit;
    if (wWheel < wEng) {
        float dw = wEng - wWheel;
        const float over = wEng - wIdle;
        if (over < dw)
            dw = over;
        limit = te + dw / ease;
    } else {
        limit = (wWheel - wEng) / ease - te;
    }
    if (limit < tc)
        tc = limit < 0.0f ? 0.0f : limit;
    return tc;
}

/* The slipping clutch locks: the speeds crossed this tick (the game's own test, passed in), or are within the
   sync speed after it, and the wheel side is over idle. */
static inline int gt4_clutch_lock(int crossed, float wEng, float wWheel, float wIdle)
{
    const float off = gt4_clutch_abs(wEng - wWheel);
    return (crossed || off < GT4_CLUTCH_SYNC) && wIdle + GT4_CLUTCH_FLOOR < wWheel;
}

/* A race (or its replay) starting */
static inline void gt4_clutch_reset(GT4Clutch *c)
{
    c->car = 0;
    c->active = 0;
    c->engage = 1.0f;
    c->serial = 0;
}

/* This tick's decision was made for this car (func_00350FB8 makes it, the first of the tick's clutch routines). */
static inline int gt4_clutch_is_active(const void *car)
{
    return gt4port_clutch.active && gt4port_clutch.car == car && gt4port_clutch.serial == gt4port_phys_serial;
}

#ifdef __cplusplus
}
#endif

#endif
