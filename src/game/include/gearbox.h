/* Rygar Edition's real gearboxes: a friction clutch, an engine that turns by itself and stalls, and the three gearboxes
   a driver works by hand: H-pattern with synchronisers, sequential with dogs, paddles with a clutch the car works itself.
   docs/GEARBOX.md says what it does and why, and what the numbers below come from.

   No game in here: numbers in, numbers out, so tests/rygar/test_gearbox_unit.cpp drives it without one. Runtime:
   src/game/runtime/gearbox.c. A replay runs it again from the recorded pedals and lever, so it reads nothing else (no clock,
   no random numbers, no libm) and everything it remembers is in gt4_gbx.

   A physics tick is two calls. gt4_gbx_controls: the pedals and the lever, and what the car does by itself with them; it
   returns the throttle the engine gets. Then, with GT4's own engine torque for that throttle and the load on the axle,
   gt4_gbx_solve: engine, clutch, shaft and axle in steps of half a millisecond; it returns the torque GT4's own axle takes.

   Speeds are rad/s, torques Nm, inertias kg m^2, temperatures degrees C. ratio[] is GT4's: the engine's turns for one of the
   axle, the final drive in it, reverse at 0 and below zero. */
#ifndef GT4_GEARBOX_H
#define GT4_GEARBOX_H

#define GT4_GBX_RATIOS 12
enum { GBX_OFF, GBX_H, GBX_SEQ, GBX_PADDLE };
enum { GBX_LEVER_N = 0, GBX_LEVER_R = 15 }; /* 1..11: that gear's gate */
enum { GBX_N = -1, GBX_R = 0 };             /* gt4_gbx.gear; 1.. the gears */
enum {                                      /* gt4_gbx.events: what the driver hears or is told, never read by the physics */
    GBX_EV_STALL = 1, GBX_EV_START = 2, GBX_EV_CRANK = 4, GBX_EV_GEAR = 8, GBX_EV_GRIND = 16, GBX_EV_BROKEN = 32,
    GBX_EV_HOT = 64, GBX_EV_BURNT = 128, GBX_EV_OVERREV = 256, GBX_EV_REFUSED = 512
};

typedef struct {
    int type;  /* GBX_H .. */
    int gears; /* forward ones */
    int wear;  /* 1: what is mistreated wears out */
    int parts; /* the clutch fitted: 1 the car's own, 2 single-plate, 3 twin, 4 triple. 0: the first build's, whose clutch
                  bites in one place and doesn't wear by use: its replays play as they were driven */
    float ratio[GT4_GBX_RATIOS];
    float je;            /* the engine with its flywheel */
    float idle, redline;
    float lock;          /* the most the clutch carries, cold and new */
    float box;           /* and the one the gearbox was made for: its synchronisers go by that */
} gt4_gbx_spec;

typedef struct {
    float clutch;   /* the pedal: 0 up .. 1 on the floor */
    float throttle; /* 0..1 */
    float out;      /* the driven axle's speed */
    float dt;
    int lever;      /* H: GBX_LEVER_N, 1.., GBX_LEVER_R */
    int shift;      /* sequential, paddles: +1 / -1, on the first tick of the pull */
    int reverse;    /* the reverse button is held */
    int held;       /* the car is held on the grid */
    int pedal;      /* the driver has a clutch pedal (sequential: without one the car works the clutch, and blips) */
} gt4_gbx_in;

typedef struct {
    float torque;   /* GT4's net engine torque for the throttle returned by gt4_gbx_controls */
    float pull;     /* of which at full throttle, friction not taken off (GT4's sub +0x4E8) */
    float friction; /* the engine's own (+0x4EC) */
    float load;     /* on the driven axle: tyres, brakes */
    float inertia;  /* of the driven axle, without the engine */
    int held;       /* the car is held on the grid: the axle doesn't turn */
} gt4_gbx_load;

typedef struct {
    float torque;  /* at the gearbox's input: times ratio, onto the axle */
    float inertia; /* the engine's, as GT4 adds it to the axle: only while the clutch doesn't slip */
} gt4_gbx_out;

typedef struct {
    float omega;    /* the engine */
    float shaft;    /* the gearbox's input shaft */
    float passed;   /* torque through the clutch now, and how fast it changes: the springs of its disc */
    float passedv;
    float bite;     /* how far the clutch is closed: 0 open .. 1 */
    float face, body; /* the clutch's temperature: its faces, the rest */
    float slip;     /* engine less shaft, the last tick's */
    float clutchWear, engineWear; /* 0 new .. 1 */
    float wear[GT4_GBX_RATIOS];
    float tShift;   /* since the shift began */
    float tClash;   /* since the gear asked for doesn't go in */
    float tCrank;   /* since the stalled engine may be started */
    float tFired;   /* since it fired: a cold second in which it doesn't stall again at once */
    float grind;    /* 0..1 this tick */
    int gear, want; /* engaged; being engaged (GBX_N: none) */
    int locked;     /* the clutch doesn't slip */
    int stalled;
    int phase;      /* a sequential's or paddles' shift: 0 none, 1 the cut, 2 between gears, 3 the clutch closing */
    int way;        /* that shift's: +1 up, -1 down */
    int queue;      /* pulls that came during a shift */
    int lever;      /* the lever at the last tick */
    int kept;       /* the gear GT4 handed the car over in stays until the driver moves the lever or presses the clutch */
    unsigned events;
} gt4_gbx;

#define GBX_STEP 0.0005f      /* the inner step */
#define GBX_BITE_TOP 0.2f     /* pedal travel: closed down to here, */
#define GBX_BITE_FLOOR 0.75f  /* and open from here; the car's own clutch, new */
#define GBX_BITE_RISE 0.45f   /* how far a clutch bites higher up once it has nothing left */
#define GBX_LIFE 8e6f         /* J: the work a clutch of 400 Nm does in its life, kept cool: a career's, not a road car's */
#define GBX_ANGLE 0.35f       /* rad the disc's springs give at the clutch's greatest torque */
#define GBX_DAMP 0.3f         /* their damping, of critical */
#define GBX_SHAFT 0.05f       /* the input shaft and the disc, of the engine's inertia */
#define GBX_SYNC 0.09f        /* a synchroniser's torque, of the clutch's */
#define GBX_DRAG 0.004f       /* the gearbox's oil on the free shaft, the same way */
#define GBX_MATCH 12.0f       /* rad/s (115 rpm): a gear goes in without the clutch this near */
#define GBX_CLASH 0.06f       /* s: the lever passes a gate this long without a sound */
#define GBX_WARN 200.0f
#define GBX_FADE 300.0f
#define GBX_BURN 500.0f
#define GBX_SMOKE 430.0f /* the driver is told: a lining that goes with use seldom gets hotter, it slips ever more weakly */
#define GBX_AIR 60.0f
#define GBX_STALL 0.5f        /* of idle */

static inline float gbx_abs(float x) { return x < 0 ? -x : x; }
static inline float gbx_clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float gbx_sqrt(float x)
{
    float r;
    int i;
    if (!(x > 0)) return 0;
    r = x > 1 ? x : 1;
    for (i = 0; i < 24; i++) r = 0.5f * (r + x / r);
    return r;
}

/* where the clutch bites: pedal travel at which it is all closed, and open. The car's own has a soft disc that gives long; the
   more a clutch is for racing, the less its plates give, so it takes within a shorter stretch of the pedal, and the twin and
   the triple let go well before the floor. Its lining worn, the plate sits further in and the pedal comes up further before it
   takes; in the end it is still pressing on the clutch with the foot off it */
static inline void gt4_gbx_zone(const gt4_gbx_spec *s, float worn, float *closed, float *open)
{
    static const float top[5] = { GBX_BITE_TOP, GBX_BITE_TOP, 0.28f, 0.36f, 0.44f }, floor[5] = { GBX_BITE_FLOOR, GBX_BITE_FLOOR, 0.73f, 0.69f, 0.65f };
    const float up = s->parts ? GBX_BITE_RISE * worn : 0;
    const int i = s->parts < 0 || s->parts > 4 ? 0 : s->parts;
    *closed = top[i] - up, *open = floor[i] - up;
}
/* the clutch pedal's travel to how far the clutch is closed */
static inline float gt4_gbx_bite(const gt4_gbx_spec *s, float worn, float pedal)
{
    float closed, open, x;
    gt4_gbx_zone(s, worn, &closed, &open);
    x = gbx_clamp((open - pedal) / (open - closed), 0, 1);
    return x * x * (3 - 2 * x);
}

/* BeamNG's rule for a clutch that isn't said: it stops the engine from the red line within a second against its full pull */
static inline float gt4_gbx_lock(float pull, float je, float redline) { return pull + je * redline; }
/* and an upgraded one, of that: what clutches sold as stage 1, twin-plate and triple-plate claim over the car's own */
static inline float gt4_gbx_strength(int parts) { return parts == 2 ? 1.25f : parts == 3 ? 1.55f : parts == 4 ? 2.0f : 1; }

/* what the clutch carries when closed: less when hot, less for good when worn */
static inline float gt4_gbx_capacity(const gt4_gbx *g, const gt4_gbx_spec *s)
{
    const float hot = gbx_clamp((g->face - GBX_FADE) / (GBX_BURN - GBX_FADE), 0, 1), w = g->clutchWear;
    /* (thinner by use it loses little, until the rivets are through) */
    const float left = s->parts ? 1 - 0.3f * w - 0.4f * gbx_clamp((w - 0.6f) / 0.4f, 0, 1) : 1 - 0.7f * w;
    return s->lock * (1 - 0.55f * hot) * left;
}

/* A tyre the engine drags along lengthwise has little left for the side: how much of its side force it keeps. GT4's tyre has
   one number for the most it holds and loses next to nothing in a bend, where it holds less than that most. past: its slip, 1
   being where it holds best lengthwise. drag: what the engine holds it back with, of the grip it has. Nothing is taken for the
   engine braking a car does all the time, all of it from half the tyre's grip on: a change down without a blip. *much: how much
   of it is taken; what broke the tyre loose may be over (the clutch has gripped), it slides until its slip is back.
   (A tyre's side force goes with its share of the whole slip; so says every tyre model of combined slip, Pacejka's first.) */
static inline float gt4_gbx_side(float past, float drag, float *much)
{
    const float now = gbx_clamp((drag - 0.2f) / 0.3f, 0, 1), over = past - 0.5f;
    if (over <= 0) {
        *much = 0;
        return 1;
    }
    if (now > *much) *much = now;
    return *much > 0 ? 1 - *much * (1 - 1 / gbx_sqrt(1 + 2.5f * over * over)) : 1;
}

static inline float gbx_ratio(const gt4_gbx_spec *s, int gear)
{
    return gear < 0 || gear >= GT4_GBX_RATIOS ? 0 : s->ratio[gear];
}

/* the engine speed at which `gear` turns with the axle */
static inline float gbx_target(const gt4_gbx_spec *s, int gear, float out) { return gbx_ratio(s, gear) * out; }

/* a race starts, or GT4 hands the car over on the move: gear GBX_N or the one it is in, omega what the engine does */
static inline void gt4_gbx_begin(gt4_gbx *g, const gt4_gbx_spec *s, int gear, float omega, float out, int lever)
{
    char *p = (char *)g;
    unsigned i;
    for (i = 0; i < sizeof *g; i++) p[i] = 0;
    g->gear = gear, g->want = GBX_N;
    g->omega = omega > s->idle ? omega : s->idle;
    g->shaft = gear >= 0 ? gbx_target(s, gear, out) : g->omega;
    g->face = g->body = 80;
    g->bite = 1;
    g->lever = lever;
    g->kept = gear >= 0 && s->type == GBX_H;
    g->tFired = 10;
    g->locked = gear >= 0 && gbx_abs(g->shaft - g->omega) < 5;
}

static inline int gbx_of_lever(const gt4_gbx_spec *s, int lever)
{
    if (lever == GBX_LEVER_R) return GBX_R;
    return lever >= 1 && lever <= s->gears ? lever : GBX_N; /* (a gate this gearbox hasn't got: nothing goes in) */
}

static inline void gbx_out_of_gear(gt4_gbx *g, const gt4_gbx_spec *s, float out)
{
    if (g->gear < 0) return;
    g->shaft = gbx_target(s, g->gear, out);
    g->gear = GBX_N, g->locked = 0;
    g->passed = g->passedv = 0;
}

static inline void gbx_into_gear(gt4_gbx *g, const gt4_gbx_spec *s, int gear, float out)
{
    g->gear = gear, g->want = GBX_N;
    g->shaft = gbx_target(s, gear, out);
    g->locked = 0;
    g->tClash = 0, g->grind = 0;
    g->events |= GBX_EV_GEAR;
}

static inline void gbx_wear(float *w, float by)
{
    *w += by;
    if (*w > 1) *w = 1;
}

/* the clutch the car works by itself: at a standstill open, pulling away it holds the engine at a speed the throttle asks for
   until the car has caught up, then closed */
static inline float gbx_auto_bite(const gt4_gbx *g, const gt4_gbx_spec *s, const gt4_gbx_in *in)
{
    const float shaft = g->gear >= 0 ? gbx_target(s, g->gear, in->out) : 0;
    const float hold = s->idle * 1.05f + in->throttle * gbx_clamp(0.42f * s->redline - s->idle, 0, 1e6f);
    if (g->gear < 0 || shaft > hold * 0.95f || (g->locked && shaft > s->idle * 1.1f)) return 1;
    if (in->throttle < 0.02f) return 0;
    { /* on the way to that speed it already lets some through: the car moves off as the engine picks up */
        const float early = 0.2f * in->throttle * gbx_clamp((g->omega - s->idle * 1.05f) / (hold - s->idle * 1.05f + 1), 0, 1);
        return gbx_clamp(early + (g->omega - hold) / (0.12f * s->redline), g->omega > hold ? 0 : early, 1);
    }
}
static inline void gbx_auto_clutch(gt4_gbx *g, const gt4_gbx_spec *s, const gt4_gbx_in *in)
{
    /* its actuator: full travel in an eighth of a second; it opens as fast as it must */
    const float bite = gbx_auto_bite(g, s, in), up = in->dt * 8;
    g->bite = bite > g->bite + up ? g->bite + up : bite;
}

/* where the sequential lever or the paddles go from here: R N 1 2 .. (paddles: R and N aren't on them) */
static inline int gbx_step(const gt4_gbx_spec *s, int gear, int by)
{
    int at = gear == GBX_R ? -1 : gear == GBX_N ? 0 : gear;
    at += by;
    if (s->type == GBX_PADDLE && at < 1) at = 1;
    at = at > s->gears ? s->gears : at < -1 ? -1 : at;
    return at == -1 ? GBX_R : at == 0 ? GBX_N : at;
}

/* a pull begins, if the gearbox takes it */
static inline void gbx_pull(gt4_gbx *g, const gt4_gbx_spec *s, const gt4_gbx_in *in, int by)
{
    const int to = gbx_step(s, g->gear, by);
    if (to == g->gear) return;
    if (to == GBX_R && gbx_abs(gbx_target(s, 1, in->out)) > 25) { /* (6 km/h) */
        g->events |= GBX_EV_REFUSED;
        return;
    }
    if (s->type == GBX_PADDLE && by < 0 && gbx_target(s, to, in->out) > s->redline) {
        g->events |= GBX_EV_REFUSED;
        return;
    }
    if (to >= 0 && g->wear[to] >= 1) g->events |= GBX_EV_BROKEN;
    g->want = to, g->phase = 1, g->tShift = 0, g->way = by;
}

/* sequential and paddles: the shift under way. The times are the cars': a race sequential with an ignition cut about 60 ms
   between two pulls, an automated manual of 2003 (SMG II at its quickest) a fifth of a second with the clutch */
static inline float gbx_shifting(gt4_gbx *g, const gt4_gbx_spec *s, const gt4_gbx_in *in, float throttle)
{
    const int paddles = s->type == GBX_PADDLE, down = g->way < 0;
    const float cut = paddles ? 0.05f : 0.025f, swap = paddles ? 0.12f : 0.055f, done = paddles ? 0.2f : 0.075f;
    const int to = g->want;
    const float target = to >= 0 ? gbx_target(s, to, in->out) : 0;
    const int blip = down && to > 0 && (paddles || !in->pedal);
    g->tShift += in->dt;
    if (!g->phase) return throttle;
    if (paddles) {
        /* (closing, it minds a car that is all but stopped: changing down to a standstill the engine doesn't stall) */
        const float most = g->phase == 3 ? gbx_auto_bite(g, s, in) : g->bite;
        g->bite = g->phase == 2 ? 0 : gbx_clamp(g->phase == 1 ? 1 - g->tShift / cut : (g->tShift - swap) / (done - swap), 0, most);
    }
    if (g->phase == 1) {
        if (g->tShift < cut) return blip && paddles ? throttle : 0;
        gbx_out_of_gear(g, s, in->out);
        g->phase = 2;
    }
    if (g->phase == 2) {
        /* a blip lasts until the engine is there, at most a quarter of a second */
        const int waits = blip && g->omega < target - 10 && g->tShift < 0.3f;
        if (g->tShift < swap || waits) return blip && g->omega < target ? 1 : 0;
        if (to >= 0) {
            const float off = gbx_abs(g->shaft - target);
            if (g->wear[to] >= 1) {
                g->want = GBX_N, g->phase = 0;
                return throttle;
            }
            /* dogs go in at any speed; changing down without a blip or the clutch they round off a little each time */
            if (s->wear && !paddles && down && g->bite > 0.1f && off > 150) gbx_wear(&g->wear[to], (off - 150) * 0.00002f);
            gbx_into_gear(g, s, to, in->out);
        }
        g->phase = 3;
        g->tShift = swap;
    }
    if (g->tShift >= done && (down || gbx_abs(g->slip) < 15 || g->tShift > done + (paddles ? 0.2f : 0.05f))) {
        g->phase = 0, g->want = GBX_N;
        return throttle;
    }
    if (!down) return 0; /* cut until the engine is down at the gear's speed */
    return paddles ? throttle * gbx_clamp((g->tShift - swap) / (done - swap), 0, 1) : throttle;
}

/* GT4 has moved the axle: what turns with it now */
static inline void gt4_gbx_moved(gt4_gbx *g, const gt4_gbx_spec *s, float out)
{
    if (g->gear < 0) return;
    g->shaft = gbx_target(s, g->gear, out);
    if (g->locked) g->omega = g->shaft > 0 ? g->shaft : 0;
}

static inline float gbx_controls(gt4_gbx *g, const gt4_gbx_spec *s, const gt4_gbx_in *in)
{
    float throttle = in->throttle;
    g->grind = 0;
    gt4_gbx_moved(g, s, in->out);
    if (s->type == GBX_H) {
        const int to = gbx_of_lever(s, in->lever);
        g->bite = gt4_gbx_bite(s, g->clutchWear, in->clutch);
        if (g->kept && (in->lever != g->lever || in->clutch > 0.3f || to == g->gear)) g->kept = 0;
        if (!g->kept) {
            if (g->gear >= 0 && to != g->gear) gbx_out_of_gear(g, s, in->out);
            if (g->gear < 0 && to != g->want) {
                g->want = to, g->tClash = 0;
                if (to >= 0 && g->wear[to] >= 1) g->events |= GBX_EV_BROKEN;
            }
        }
        g->lever = in->lever;
        return g->stalled ? 0 : throttle;
    }
    /* sequential, paddles */
    if (s->type == GBX_SEQ && in->pedal)
        g->bite = gt4_gbx_bite(s, g->clutchWear, in->clutch);
    else if (!g->phase)
        gbx_auto_clutch(g, s, in);
    if (in->shift) {
        const int q = g->queue + in->shift;
        if (!g->phase && !g->queue)
            gbx_pull(g, s, in, in->shift);
        else
            g->queue = q > 2 ? 2 : q < -2 ? -2 : q;
    } else if (!g->phase && g->queue) {
        const int by = g->queue > 0 ? 1 : -1;
        g->queue -= by;
        gbx_pull(g, s, in, by);
    } else if (!g->phase) {
        const float first = gbx_abs(gbx_target(s, 1, in->out));
        if (in->reverse && g->gear != GBX_R && first < 25) {
            g->want = GBX_R, g->phase = 1, g->tShift = 0, g->way = 1;
        } else if (s->type == GBX_PADDLE && g->gear > 1 && gbx_target(s, g->gear, in->out) < s->idle * 0.95f) {
            gbx_pull(g, s, in, -1); /* it changes down by itself as the car stops */
        }
    }
    throttle = gbx_shifting(g, s, in, throttle);
    return g->stalled ? 0 : throttle;
}

/* the tick's first half: returns the engine's throttle. On the grid the clutch is open for the driver, wherever the pedal is: the
   car is held, and its wheels would spin under it. When it is let go the clutch is where the foot is, at once; the engine
   doesn't stall in the first moment of that */
static inline float gt4_gbx_controls(gt4_gbx *g, const gt4_gbx_spec *s, const gt4_gbx_in *in)
{
    const float throttle = gbx_controls(g, s, in);
    if (in->held && s->parts) {
        g->bite = 0, g->locked = 0;
        g->passed = g->passedv = 0;
        g->tFired = 0;
    }
    return throttle;
}

/* the engine's torque at `omega`, `t` being GT4's for this tick: its idle control, its misfire near a standstill, its starter */
static inline float gbx_engine(const gt4_gbx *g, const gt4_gbx_spec *s, const gt4_gbx_load *l, float omega, float t)
{
    if (g->stalled) {
        const float still = gbx_clamp(omega * 0.5f, -1, 1);
        float r = -(l->friction * 1.4f + 5) * still;
        if (g->tCrank > 0.25f) r += gbx_clamp((0.42f * s->idle - omega) * 12, 0, 60 + l->friction * 1.4f);
        return r;
    }
    if (omega < 0.7f * s->idle && g->tFired > 0.6f) { /* fewer and fewer of its strokes burn */
        const float f = gbx_clamp((omega / s->idle - 0.3f) * 2.5f, 0, 1);
        t = (t + l->friction) * f - l->friction;
    }
    { /* idle control: up to 15 % of what it has at that speed, over its friction */
        const float up = l->friction + 0.15f * l->pull;
        const float open = gbx_clamp(l->friction / (up > 1 ? up : 1) + (s->idle - omega) / (0.12f * s->idle), 0, 1);
        const float idle = -l->friction + open * up;
        if (t < idle) t = idle;
    }
    if (g->engineWear > 0 && t > 0) t *= 1 - 0.6f * g->engineWear;
    return t;
}

/* the clutch's faces take the work, the rest takes it from them, the air from that */
static inline void gbx_warm(gt4_gbx *g, const gt4_gbx_spec *s, float joules, float dt)
{
    const float size = gbx_clamp(s->lock / 400, 0.4f, 4); /* a bigger clutch has more metal */
    const float before = g->face, across = (g->face - g->body) * 300 * size * dt;
    if (s->wear && s->parts) /* the lining goes with the work it does, faster the hotter */
        gbx_wear(&g->clutchWear, joules * (1 + gbx_clamp((before - 150) / 100, 0, 4)) / (GBX_LIFE * size));
    g->face += (joules - across) / (1200 * size);
    g->body += (across - (g->body - GBX_AIR) * 60 * size * dt) / (5000 * size);
    if (before < GBX_WARN && g->face >= GBX_WARN) g->events |= GBX_EV_HOT;
    if (before <= (s->parts ? GBX_SMOKE : GBX_BURN) && g->face > (s->parts ? GBX_SMOKE : GBX_BURN)) g->events |= GBX_EV_BURNT;
    if (g->face > GBX_BURN) {
        if (s->wear) gbx_wear(&g->clutchWear, (g->face - GBX_BURN) * 0.002f * dt);
        if (g->face > 900) g->face = 900;
    }
}

/* H-pattern, out of gear with the lever in a gate: the synchroniser brings the shaft to the gear, or the gear grinds */
static inline float gbx_synchro(gt4_gbx *g, const gt4_gbx_spec *s, float out, float cap, float h)
{
    const int to = g->want;
    const float target = gbx_target(s, to, out), off = g->shaft - target, gap = gbx_abs(off);
    const float sync = GBX_SYNC * s->box;
    const int drags = cap > sync * 0.5f; /* the engine is still on the shaft */
    const int far = to == GBX_R && gbx_abs(target) > 40; /* (3 km/h: reverse is for a car that stands) */
    float t;
    if (g->wear[to] >= 1) { /* gone: only its noise, and only for as long as the lever goes in */
        g->tClash += h;
        if (g->tClash < 0.4f && gap > GBX_MATCH) g->grind = 0.6f;
        return 0;
    }
    if (gap < (drags || to == GBX_R ? GBX_MATCH : 4.0f) && !far) {
        gbx_into_gear(g, s, to, out);
        return 0;
    }
    g->tClash += h;
    /* reverse has no synchroniser, its teeth only touch */
    t = far ? 0 : to == GBX_R ? sync * 0.25f : sync * (1 - 0.6f * g->wear[to]);
    if (g->tClash > (to == GBX_R && !drags ? 0.3f : GBX_CLASH) && (drags || to == GBX_R)) {
        const float how = gbx_clamp(gap / 150, 0.2f, 1);
        if (g->grind < how) g->grind = how;
        g->events |= GBX_EV_GRIND;
        if (s->wear) gbx_wear(&g->wear[to], gap * h * 0.0004f); /* a second at 3000 rpm apart: an eighth of the gear */
    }
    { /* not past the gear's own speed */
        const float most = gap * GBX_SHAFT * s->je / h;
        if (!drags && t > most) t = most;
    }
    return off > 0 ? -t : t;
}

/* the tick's second half */
static inline void gt4_gbx_solve(gt4_gbx *g, const gt4_gbx_spec *s, const gt4_gbx_in *in, const gt4_gbx_load *l, gt4_gbx_out *o)
{
    const float cap = g->bite * gt4_gbx_capacity(g, s), ji = GBX_SHAFT * s->je;
    int n = (int)(in->dt / GBX_STEP + 0.999f), i;
    float h, out = in->out, sum = 0, work = 0, r = gbx_ratio(s, g->gear);
    n = n < 1 ? 1 : n > 64 ? 64 : n;
    h = in->dt / (float)n;
    o->torque = 0, o->inertia = 0;

    { /* the starter: with the clutch on the floor or out of gear, a moment after it stalled */
        if (g->tFired < 100) g->tFired += in->dt;
        if (g->stalled) {
            const int may = g->bite <= 0 || g->gear < 0;
            const float before = g->tCrank;
            g->tCrank = may ? g->tCrank + in->dt : 0;
            if (before <= 0.25f && g->tCrank > 0.25f) g->events |= GBX_EV_CRANK;
            if (g->tCrank > 0.95f || (g->tCrank <= 0 && g->omega > 0.6f * s->idle)) /* (or the wheels turned it) */
                g->stalled = 0, g->tFired = 0, g->tCrank = 0, g->events |= GBX_EV_START;
        } else if (g->omega < GBX_STALL * s->idle && g->tFired > 0.6f) {
            g->stalled = 1, g->tCrank = 0, g->events |= GBX_EV_STALL;
        }
    }

    if (g->locked && g->gear >= 0) {
        /* GT4's own equation (the engine's inertia on the axle once by the ratio, as GT4 has it), but for the torque's way
           through the disc's springs. Would the clutch have to carry more than it can, it slips from here on */
        const float w = r * out;
        const float t = gbx_engine(g, s, l, g->stalled ? w : g->omega, l->torque);
        const float extra = s->je * gbx_abs(r);
        const float a = l->held ? 0 : (g->passed * r + l->load) / (l->inertia + extra);
        const float carried = t - s->je * r * a * gbx_clamp(1 / gbx_abs(r), 0, 1);
        if (gbx_abs(carried) <= cap && !(l->held && w < 1 && !g->stalled)) {
            const float wn2 = s->lock / GBX_ANGLE / s->je, c = 2 * GBX_DAMP * gbx_sqrt(wn2);
            for (i = 0; i < n; i++) {
                g->passedv += ((t - g->passed) * wn2 - g->passedv * c) * h;
                g->passed += g->passedv * h;
                if (g->passed > cap) g->passed = cap, g->passedv = 0;
                else if (g->passed < -cap) g->passed = -cap, g->passedv = 0;
                sum += g->passed;
            }
            o->torque = sum / (float)n, o->inertia = extra;
            g->slip = 0;
            gbx_warm(g, s, 0, in->dt);
            goto rev;
        }
        g->locked = 0;
    }

    for (i = 0; i < n; i++) {
        /* friction that either stops the slip within this step or is all the clutch has: no speed at which it is zero, so
           none at which it chatters */
        const float t = gbx_engine(g, s, l, g->omega, l->torque), ie = 1 / s->je;
        float ii, ai, need, c, sync = 0;
        if (g->gear < 0 && g->want >= 0 && s->type == GBX_H) {
            sync = gbx_synchro(g, s, out, cap, h);
            if (g->gear >= 0) r = gbx_ratio(s, g->gear);
        }
        if (g->gear >= 0) {
            g->shaft = r * out;
            ii = l->held ? 0 : r * r / l->inertia;
            ai = l->held ? 0 : r * l->load / l->inertia;
        } else {
            const float drag = gbx_clamp(g->shaft * 0.1f, -1, 1) * GBX_DRAG * s->box;
            ii = 1 / ji;
            ai = (sync - drag) / ji;
        }
        g->slip = g->omega - g->shaft;
        need = (g->slip / h + t * ie - ai) / (ie + ii);
        c = gbx_clamp(need, -cap, cap);
        work += gbx_abs(c * g->slip) * h;
        g->omega += (t - c) * ie * h;
        if (g->omega < 0) g->omega = 0;
        if (g->gear >= 0) {
            if (!l->held) out += (c * r + l->load) / l->inertia * h;
            sum += c;
            g->passed = c;
        } else {
            g->shaft += (c * ii + ai) * h;
        }
        if (i == n - 1) g->locked = g->gear >= 0 && !l->held && c == need && cap > 0;
    }
    if (g->locked) g->passedv = 0;
    if (g->gear < 0) g->passed = g->passedv = 0;
    o->torque = sum / (float)n;
    gbx_warm(g, s, work, in->dt);

rev:
    { /* turned past what it can take: a shift into too low a gear (by itself it only swings about its limiter) */
        const float over = g->omega / s->redline - 1.06f;
        if (over > 0 && g->passed < 0) {
            g->events |= GBX_EV_OVERREV;
            if (s->wear) gbx_wear(&g->engineWear, over * 3 * in->dt);
        }
    }
}

#endif
