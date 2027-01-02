/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port: GT4_PHYS_DIV=n runs the car physics n ticks a 60 Hz frame (6: 360 Hz), each car stepping
   spd/(60n) s (func_003658A0). The step's passes are of two kinds (docs/PHYSICS-360HZ.md):
   continuous physics runs every tick; logic counted in 60 Hz frames (timers, countdowns, the lap
   clock's +50, state machines, standings, the rubber band, sound and force feedback) runs once a
   frame at its place in the order: the passes before the physics on the first tick, those after it
   once the last tick is done (with the frame's step, spd/60). The control stage (func_00349FD0)
   runs on the first tick with the frame's step; the throttle it leaves (sub+0x494, which the
   driver aids scale in place) is put back before each later tick's aids. n = 1 is the PS2's step
   exactly. Network races and the solitary step keep n = 1, and playback runs at the rate the
   replay was recorded at (gt4port_replay_div). */
#include "grid_ext.h"
#include "rygar.h"
#include "rygar_tyres.h"
#include "ai_race.h"
typedef signed char s8;
typedef unsigned char u8;
typedef short s16;
typedef float f32;

struct VEntry {
    s16 delta;
    s16 index;
    void *fn;
};

struct Course {
    char pad0[0xCC8];
    int xCC8;
};

struct Race {
    char pad0[0x84];
    Course *course;
};

struct CarState {
    char pad0[0x32];
    u8 type;
};

struct Info {
    char pad0[0x440];
    u8 player;
    u8 enabled;
    char pad442[0x450 - 0x442];
    f32 wait;
    char pad454[0x466 - 0x454];
    s8 state;
    char pad467[0x4A4 - 0x467];
    f32 x4A4;
    char pad4A8[0x4AF - 0x4A8];
    u8 rank; /* GT4 port: was s8: the 128th place of a field of 128 */
    char pad4B0[0x4BC - 0x4B0];
    s8 active;
    char pad4BD[0x630 - 0x4BD];
    u8 flags;
    u8 timer;
};

struct Entrant {
    char pad0[0x10];
    CarState *state;
    char pad14[0x104 - 0x14];
    Info info;
};

struct Conductor {
    Race *race;
    char pad4[0xCBDC - 4];
    u8 mode;
    char padCBDD[0xCBF8 - 0xCBDD];
    f32 dt;
    int countdown[8];
    char padCC1C[0xCD7C - 0xCC1C];
    char grid[0xF8A0 - 0xCD7C];
    int count;
    int order[8];
    char padF8C4[0x10140 - 0xF8C4];
    char *vtbl;
};

extern "C" {
int gt4port_phys_div = 1;   /* ticks this frame (func_003658A0 reads it) */
int gt4port_phys_tick = 0;  /* the tick being run, 0..n-1 */
int gt4port_phys_last = 1;  /* it is the frame's last */
int gt4port_phys_half = 0;  /* func_00344530: 0 all, 1 its physics, 2 its frame part */
unsigned gt4port_phys_serial = 0; /* counts ticks (func_00369DE8 keys its history on it) */
/* Replays hold one control packet a 60 Hz frame and re-run the physics, so
   they only replay true at the tick rate they were recorded at. Live races
   note theirs here; the replay loaders below set it from the replay's tag
   (no tag: a PS2 replay, 60 Hz). */
int gt4port_replay_div = 1;
/* Vspec changes cars' weight, grip, engines (src/hal/vspec_cars.h). A replay needs the cars it was recorded with, so one
   without our tag (GT4's licence and title demos, older saves) has the disc's numbers while its cars are made:
   the replay loaders note the tag, RaceBase__setRunMode starts the race or its replay, the rows are read
   (SPEC_DATABASE__DatabaseStorage__getRow_2), and the first frame here ends it. */
int gt4port_disc_cars = 0;          /* row reads give the disc's numbers */
static int replay_has_disc_cars = 0; /* the replay last loaded has no tag */
static int race_has_disc_cars = 0;   /* this race or replay was started so */
int gt4_vspec_cars(void) throw();
int gt4_coop_disc_cars(void) throw(); /* a shared race of players whose car changes differ (hal/coop_net.cpp) */
extern int gt4port_start_used; /* DynamicsConductor__initialize.cpp: the start type this race ran with */
extern int gt4port_grid_boxes; /* the same: its cars behind the sixth stood in the course's columns */
extern "C" void gt4_run_step(void *conductor); /* runtime/challenge.c */
int gt4port_start_wait = 0; /* the frames a mission still holds the player's car (func_001016E8 runs them at speed) */
int gt4_phys_div_env(void) throw(); /* hal/phys_trace.cpp: GT4_PHYS_DIV */
char *getenv(const char *) throw();
extern int gt4_ee_plain; /* runtime/ee_float.c */
int gt4_phys_car_div_env(void) throw(); /* hal/phys_trace.cpp: GT4_PHYS_AI_FULL=1 keeps every car at the full rate */
void gt4port_replay_rate_load(const char *replay) throw();
void gt4_phys_replay_log(int div) throw(); /* hal/phys_trace.cpp */
void gt4port_replay_rate_save(char *replay) throw();
void gt4_phys_tick_log(const void *car, int tick) throw(); /* hal/phys_trace.cpp: GT4_PHYS_TICKLOG */
void func_003658A0(Entrant *);
void func_00343ED0(Entrant *) throw();
void func_00344420(Entrant *) throw();
void func_00344458(Entrant *) throw();
void func_00344530(Entrant *) throw();
void func_00349FD0(Entrant *) throw();
void gt4_auto_apply_car_control(void *car, int index) throw();
void func_0034C0E0(Conductor *) throw();
Entrant *func_0034C190(Conductor *, int) throw();
int func_0034C210(Conductor *) throw();
void DynamicsConductor__processCollision_Solitaire(Conductor *, int) throw();
void func_00350308(Entrant *);
void func_00351778(Entrant *);
void func_00352EA0(Entrant *);
void func_00353218(Entrant *);
void func_003535B0(Entrant *);
void func_00354A78(Entrant *);
void func_00355868(Entrant *);
void func_00355E10(Entrant *);
void func_00357700(Entrant *);
void func_00359008(Conductor *, int);
void func_0035A678(Entrant *);
void func_0035BE60(Entrant *);
void func_0035CA60(Entrant *);
void func_0035D1D0(Entrant *);
void func_0035DF80(Race *, int, int, int);
void func_0035F658(Conductor *);
int DynamicsConductor__GetStandings(Conductor *, int);
void func_00365E80(Conductor *);
void func_00366588(Conductor *);
void func_00369888(Entrant *);
int func_003C0E78(Race *);
void gt4_coop_cars(char *) throw(); /* port: runtime/coop.c: sends this copy's cars, steers the other's */
int gt4_coop_follows(int) throw();
void func_003F1148(Conductor *);
void func_003F12B0(Conductor *);
void func_003F1368(Conductor *);
void func_003F28B8(Entrant *);
void func_003F3368(Entrant *);
void func_003F38D8(Entrant *);
void func_003F4638(Conductor *);
void func_003F71C8(Entrant *);
void func_003F79A0(Entrant *);
void func_003F7EA8(Entrant *);
extern "C" float gt4_damage_steer_bias(int car);
/* damaged: a pull towards the hit side, around the steering pass only (func_003F7EA8 turns the angle into the wheels' steer) */
static void steer_damaged(Entrant *e, int i)
{
    char *cr = (char *)e;
    const float s0 = *(float *)(cr + 0x56C);
    const float bias = gt4_damage_steer_bias(i);
    if (bias == 0.0f) {
        func_003F7EA8(e);
        return;
    }
    *(float *)(cr + 0x56C) = s0 + bias;
    func_003F7EA8(e);
    *(float *)(cr + 0x56C) = s0;
}
void func_004146E8(char *);
}

/* GT4 port: grid > 6 cars: countdown[] and order[] past the game's six slots live in overflow storage */
#define COUNTDOWN(c, i) (*(int *)gt4_grid_slot((c), 0xCBFC, 4, (i)))
#define ORDER(c, i) (*(int *)gt4_grid_slot((c), 0xF8A4, 4, (i)))

#define F_SUB(e, o) (*(f32 *)((char *)(e) + 0x104 + (o)))

/* every car's step for n ticks a frame (n = 1: the PS2's spd/60) */
static void set_dt(Conductor *self, int first, int n) {
    int keep = gt4port_phys_div;
    gt4port_phys_div = n;
    for (int i = first; i < self->count; i++)
        func_003658A0(func_0034C190(self, i));
    gt4port_phys_div = keep;
}

/* GT4 port: grid > 6 cars: the computer cars run fewer physics ticks than the player's car (car 0):
   two a frame (120 Hz) when the frame has an even count, else one. 16 cars at 360 Hz cost
   over twice the 6-car race's physics, which put the game thread past a 60 Hz frame on the
   heavier courses (Route 5, Motegi). Car k of a frame's div ticks runs on the ticks k % step == 0
   (step = div / its count), so its first tick is the frame's first, as the player's; inside a car's
   pass the globals are that car's: gt4port_phys_div its count, _tick its own tick, _last its own
   last, _step the frame ticks between its own (func_00369DE8's history). Between the car passes
   (the collision, which sums each car's contacts over the frame's ticks) they are the frame's. */
int gt4port_phys_step = 1;
extern "C" { int gt4port_phys_ai_div = 1; } /* the computer cars' ticks this frame (= div: all alike) */
static inline int car_div(int i, int div) { return i == 0 ? div : gt4port_phys_ai_div; }
static inline int car_runs(int i, int k, int div) { return k % (div / car_div(i, div)) == 0; }
static inline void car_ctx(int i, int k, int div) {
    const int d = car_div(i, div), step = div / d;
    gt4port_phys_div = d;
    gt4port_phys_tick = k / step;
    gt4port_phys_last = k / step == d - 1;
    gt4port_phys_step = step;
}
static inline void frame_ctx(int k, int div) {
    gt4port_phys_div = div;
    gt4port_phys_tick = k;
    gt4port_phys_last = k == div - 1;
    gt4port_phys_step = 1;
}
/* each car's step for its share of the frame's ticks */
static void set_dt_cars(Conductor *self, int first, int div) {
    int keep = gt4port_phys_div;
    for (int i = first; i < self->count; i++) {
        gt4port_phys_div = car_div(i, div);
        func_003658A0(func_0034C190(self, i));
    }
    gt4port_phys_div = keep;
}

/* GT4 port: a pass over the cars on several cores (src/hal/car_pool.cpp). Only the passes in which a car reads and writes
   nothing but its own data and what no car writes meanwhile; the others stay as they were, one car after another. The first
   car, the player's, goes first and alone where its ticks differ from the computer cars', whose context (car_ctx) is one and
   the same. GT4_PHYS_PASSES=mask: which passes go so (tests). */
extern "C" void gt4_cars_awake(int on) throw();
extern "C" void gt4_cars_run(int first, int n, void (*body)(void *, int), void *arg) throw();
extern "C" unsigned gt4_cars_passes(void) throw();
extern "C" int gt4_step_times(void) throw(); /* GT4_STEP_TIMES=1: where the step's time goes */
extern "C" void gt4_step_mark(int what) throw();
extern "C" void gt4_glance_take(Conductor *); /* src/game/runtime/driver_glance.c */
#define MARK(what) do { if (s.times) gt4_step_mark(what); } while (0)
extern "C" void func_00350678(void *);
extern "C" void func_003F2070(void);
struct Step {
    Conductor *self;
    int first, n, k, div;
    unsigned passes;
    int times;
    f32 throttle[GT4_GRID_MAX]; /* GT4 port: grid > 6 cars: was [8] */
    f32 wheel[GT4_GRID_MAX][4]; /* each wheel's factor at +0x64 (car+0x164+w*0xEC), which the aids scale in place too */
};
typedef void (*Body)(void *, int);
/* once a frame */
/* Not among them, by what they share: func_00344530's part once a frame (17: the smoke's and the sparks' pools and their random
   numbers), func_0035A678 (19: random numbers), func_00354A78 (20: the pads) and func_003F71C8 (22: the drivers' models, VU0). */
static void each(Step *s, int pass, Body body) {
    if (s->passes >> pass & 1) {
        gt4_cars_run(s->first, s->n, body, s);
    } else {
        for (int i = s->first; i < s->n; i++)
            body(s, i);
    }
    if (s->times) gt4_step_mark(pass);
}
/* on tick s->k, for the cars that run on it */
static void each_tick(Step *s, int pass, Body body) {
    int i = s->first;
    if (s->passes >> pass & 1) {
        if (i < s->n && gt4port_phys_ai_div != s->div) {
            if (car_runs(i, s->k, s->div)) {
                car_ctx(i, s->k, s->div);
                body(s, i);
            }
            i++;
        }
        if (i < s->n && car_runs(i, s->k, s->div)) {
            car_ctx(i, s->k, s->div);
            gt4_cars_run(i, s->n, body, s);
        }
    } else {
        for (; i < s->n; i++) {
            if (!car_runs(i, s->k, s->div)) continue;
            car_ctx(i, s->k, s->div);
            body(s, i);
        }
    }
    frame_ctx(s->k, s->div);
    if (s->times) gt4_step_mark(pass);
}
/* a car changes its tyres in the pits on this frame's first tick: func_00357700 reads the car database for it, through a cache
   the cars share */
static bool in_the_pits(Step *s) {
    for (int i = s->first; i < s->n; i++)
        if (*(unsigned short *)((char *)func_0034C190(s->self, i) + 0x5BE) != 0)
            return true;
    return false;
}
/* func_00349FD0 for a car with a command waiting (func_003F19E0: one tells the race), or two cars whose controls go to one
   recorder (the car's input +0xC, on at its +0x1CC) */
static bool controls_shared(Step *s) {
    char *seen[GT4_GRID_MAX];
    int recorders = 0;
    for (int i = s->first; i < s->n; i++) {
        if (*(int *)gt4_grid_slot(s->self, 0xF8F8, 4, i) != 0)
            return true;
        char *in = *(char **)((char *)func_0034C190(s->self, i) + 0xC);
        if (!in || !*(int *)(in + 0x1CC))
            continue;
        for (int j = 0; j < recorders; j++)
            if (seen[j] == in)
                return true;
        seen[recorders++] = in;
    }
    return false;
}
#define PASS(name, call) static void name(void *a, int i) { Step *s = (Step *)a; Entrant *e = func_0034C190(s->self, i); (void)s; call; }
PASS(do_00343ED0, func_00343ED0(e))
PASS(do_00355E10, func_00355E10(e))
PASS(do_0035CA60, func_0035CA60(e))
PASS(do_00357700, func_00357700(e))
PASS(do_00349FD0, func_00349FD0(e); gt4_auto_apply_car_control(e, i))
PASS(do_0035D1D0, func_0035D1D0(e))
PASS(do_003F7EA8, steer_damaged(e, i))
PASS(do_00351778, func_00351778(e))
PASS(do_003F79A0, func_003F79A0(e))
PASS(do_003535B0, func_003535B0(e))
PASS(do_003F38D8, func_003F38D8(e))
PASS(do_00350308, func_00350308(e))
PASS(do_003F28B8, func_003F28B8(e))
PASS(do_00344420, func_00344420(e))
PASS(do_00344458, func_00344458(e))
PASS(do_00369888, func_00369888(e))
PASS(do_00344530, func_00344530(e))
PASS(do_00352EA0, func_00352EA0(e))
PASS(do_00353218, func_00353218(e))
PASS(do_0035A678, func_0035A678(e))
PASS(do_00354A78, func_00354A78(e))
PASS(do_003F3368, func_003F3368(e))
PASS(do_003F71C8, func_003F71C8(e))
#define F_AT(e, o) (*(f32 *)((char *)(e) + (o)))
/* a field's drivers (crowd): those over 40 m from the player's car, whose hands and heads are a few pixels, every fourth step */
static void drivers(Step *s, unsigned at) {
    char *mine = (char *)func_0034C190(s->self, s->first);
    for (int i = s->first; i < s->n; i++) {
        char *car = (char *)func_0034C190(s->self, i);
        const f32 x = F_AT(car, 0x8A4) - F_AT(mine, 0x8A4), y = F_AT(car, 0x8A8) - F_AT(mine, 0x8A8), z = F_AT(car, 0x8AC) - F_AT(mine, 0x8AC); /* (func_00344798's) */
        if (((at + i) & 3) == 0 || x * x + y * y + z * z < 1600.0f)
            func_003F71C8((Entrant *)car);
    }
    if (s->times) gt4_step_mark(22);
}
/* the aids (func_003F79A0: func_003F9D00, func_003F94C0, func_003F9870) scale the throttle
   and each wheel's +0x64 in place, from values set once a frame: each tick starts them
   from the first tick's */
static void do_throttle(void *a, int i) {
    Step *s = (Step *)a;
    char *car = (char *)func_0034C190(s->self, i);
    if (gt4port_phys_tick == 0) {
        s->throttle[i] = F_SUB(car, 0x494);
        for (int w = 0; w < 4; w++)
            s->wheel[i][w] = *(f32 *)(car + 0x164 + w * 0xEC + 0x64);
    } else {
        F_SUB(car, 0x494) = s->throttle[i];
        for (int w = 0; w < 4; w++)
            *(f32 *)(car + 0x164 + w * 0xEC + 0x64) = s->wheel[i][w];
    }
}

static inline VEntry *ventry(Conductor *self, int off) {
    return (VEntry *)(self->vtbl + off);
}

static inline void vcall(Conductor *self, int off) {
    VEntry *e = ventry(self, off);
    ((void (*)(char *))e->fn)((char *)self + e->delta);
}

static inline f32 pair(Conductor *self, Info *a, Info *b, f32 f) {
    VEntry *e = ventry(self, 0x20);
    return ((f32 (*)(char *, Info *, Info *, f32))e->fn)((char *)self + e->delta, a, b, f);
}

extern "C" void gt4port_wheel_history_rebase(unsigned from, unsigned serial) throw();
/* More cars than were ever released before (64): the player's car runs at 120 Hz at most and the others at 60, as on a PS2 (each of
   the player's ticks moves and collides every car: six of them were most of a 128-car step on a slow PC), and the maths is
   gt4_ee_plain's. GT4_PHYS_BIG=0: as with 64 (A/B). */
static bool crowd(int cars) {
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("GT4_PHYS_BIG");
        on = !(e && *e == '0');
    }
    return on && cars > 64;
}

extern "C" void func_0034DB30(Conductor *self, int solitary) {
    int i;
    int n;
    int tick;
    int steps = 1;
    int k;
    int div = gt4_phys_div_env();
    Step s;

    s.times = !solitary && gt4_step_times();
    MARK(40);
    gt4port_disc_cars = 0; /* the cars are made */
    if (div < 1 || func_003C0E78(self->race))
        div = 1;
    const bool big = !solitary && crowd(self->count);
    if (big && div > 2)
        div = 2;
    /* run mode 2 and up is playback (RaceBase+0xCC8) */
    if (self->race->course && (unsigned)self->race->course->xCC8 >= 2) {
        div = gt4port_replay_div;
        gt4_phys_replay_log(div);
    } else {
        gt4port_replay_div = div;
    }
    /* port: the solitary step (func_003F58B0: a time trial's ghost, one frame on at its line) runs
       at the rate the lap it replays was driven at, on tick serials of its own */
    if (div < 1 || func_003C0E78(self->race))
        div = 1;
    const unsigned solo_serial = gt4port_phys_serial;
    const int solo_ai_div = gt4port_phys_ai_div;
    if (solitary)
        gt4port_phys_serial = solo_serial - 1; /* its first tick is the serial of the tick it is in */

    gt4port_phys_ai_div = div;
    if (self->count > GT4_GRID_GAME && div > 1 && !solitary && gt4_phys_car_div_env())
        gt4port_phys_ai_div = div % 2 == 0 && !big ? 2 : 1;
    if (!solitary)
        gt4_ee_plain = big; /* (and on through the frame's other work, until a step that is not or the next race's start) */
    if (func_003C0E78(self->race))
        func_003F1148(self);
    {
        int mode = self->mode;
        bool all = mode == 2;
        for (i = 0; i < self->count; i++) {
            if (all || func_0034C190(self, i)->info.enabled)
                func_0035BE60(func_0034C190(self, i));
        }
    }

    for (tick = 0; tick < steps; tick++) {
        int changed = 0;
        if (self->mode) {
            for (i = 0; i < self->count; i++) {
                f32 t = func_0034C190(self, i)->info.wait;
                f32 dt = self->dt;
                t -= dt;
                if (t < -dt * 0.5f) {
                    t = 1.0f - dt;
                    changed = 1;
                }
                func_0034C190(self, i)->info.wait = t;
            }
            if (!changed)
                goto next;
        }
        n = self->count;
        {
            int total = n;
            int first = solitary != 0;
            bool counting;

            const int saved_div = gt4port_phys_div, saved_tick = gt4port_phys_tick, saved_last = gt4port_phys_last;

            gt4port_phys_div = div;
            gt4port_phys_tick = 0;
            gt4port_phys_last = div == 1;
            s.self = self, s.first = first, s.n = n, s.k = 0, s.div = div;
            /* (in the files of Rygar Edition's rolling start a car learns from those before it) */
            s.passes = gt4_rygar_roll_busy() ? 0 : gt4_cars_passes();
            /* two tables the first car to need them makes */
            func_00350678((void *)0x00620320);
            func_003F2070();
            gt4_cars_awake(n - first > 1);
            if (div > 1)
                set_dt(self, first, 1);
            /* --- once a frame, before the physics --- */
            MARK(41);
            if (!solitary)
                gt4_run_step(self); /* port */
            each(&s, 0, do_00343ED0);
            each(&s, 1, do_00355E10);
            each(&s, 2, do_0035CA60);
            counting = func_0034C210(self) != 0;
            for (i = first; i < n; i++) {
                Info *info = &func_0034C190(self, i)->info;
                if (counting) {
                    info->active = 1;
                } else if (COUNTDOWN(self, i) != 0) {
                    if (--COUNTDOWN(self, i) == 0)
                        func_0035DF80(self->race, 4, info->player, 0);
                    else
                        info->active = 1;
                } else {
                    info->active = 0;
                }
            }
            if (!solitary && !counting && self->race->course && (unsigned)self->race->course->xCC8 < 2)
                gt4port_start_wait = COUNTDOWN(self, 0); /* port: driven, the race's own count done */
            /* --- the physics ticks --- */
            for (k = 0; k < div; k++) {
            gt4port_phys_tick = k;
            gt4port_phys_last = k == div - 1;
            gt4port_phys_serial++;
            s.k = k;
            each_tick(&s, k == 0 && in_the_pits(&s) ? 31 : 3, do_00357700); /* (its frame-counted part on its first tick only) */
            if (k == 0) {
                if (div > 1)
                    set_dt(self, first, 1);
                if (!solitary)
                    gt4_ai_look(self); /* port */
                each(&s, controls_shared(&s) ? 31 : 4, do_00349FD0);
                each(&s, 5, do_0035D1D0);
                if (div > 1)
                    set_dt_cars(self, first, div);
            }
            each_tick(&s, 6, do_003F7EA8);
            each_tick(&s, 7, do_00351778);
            if (div > 1)
                each_tick(&s, 24, do_throttle);
            each_tick(&s, 8, do_003F79A0);
            each_tick(&s, 9, do_003535B0);
            each_tick(&s, 10, do_003F38D8);
            if (k == 0) {
            each(&s, 23, do_00350308);
            if (func_003C0E78(self->race))
                func_003F12B0(self);
            if (func_003C0E78(self->race))
                func_003F1368(self);
            if (!solitary)
                gt4_coop_cars((char *)self);
            for (i = first; i < n; i++) {
                Info *info = &func_0034C190(self, i)->info;
                if (info->timer != 0) {
                    if (--info->timer == 0)
                        info->flags ^= 2;
                }
            }
            }
            MARK(41);
            if (!solitary)
                vcall(self, 0x68);
            else
                DynamicsConductor__processCollision_Solitaire(self, 1);
            MARK(42);
            if (!solitary && k == div - 1)
                func_003F4638(self);
            MARK(43);
            each_tick(&s, 11, do_003F28B8);
            each_tick(&s, 12, do_00344420);
            each_tick(&s, 13, do_00344458);
            each_tick(&s, 14, do_00369888);
            gt4port_phys_half = div > 1 ? 1 : 0;
            each_tick(&s, div > 1 ? 15 : 17, do_00344530);
            gt4port_phys_half = 0;
            each_tick(&s, 16, do_00352EA0);
            gt4_phys_tick_log(func_0034C190(self, first), k);
            }
            /* --- once a frame, after the physics (with the frame's step) --- */
            if (div > 1) {
                set_dt(self, first, 1);
                gt4port_phys_half = 2;
                each(&s, 17, do_00344530);
                gt4port_phys_half = 0;
            }
            if (!solitary)
                gt4_rygar_tyres_frame(self); /* port */
            each(&s, 18, do_00353218);
            each(&s, 19, do_0035A678);
            if (!solitary) {
                gt4_rygar_frame(self); /* port */
                func_00366588(self);
                vcall(self, 0x70);
            }
            for (i = first; i < n; i++) {
                Entrant *car = func_0034C190(self, i);
                VEntry *e = ventry(self, 0x108);
                f32 r = ((f32 (*)(char *, Entrant *))e->fn)((char *)self + e->delta, car);
                func_0034C190(self, i)->info.x4A4 = r;
            }
            if (!solitary) {
                for (i = first; i < n; i++)
                    func_00359008(self, DynamicsConductor__GetStandings(self, i));
            } else {
                func_00359008(self, first);
            }
            if (!solitary) {
                VEntry *e;
                vcall(self, 0x8);
                vcall(self, 0x78);
                MARK(44);
                func_00365E80(self);
                MARK(45);
                vcall(self, 0x18);
                e = ventry(self, 0xC0);
                ((void (*)(char *, int, int))e->fn)((char *)self + e->delta, first, n);
            }
            {
                int last = -1;
                int leader = -1;
                for (i = 0; i < self->count; i++) {
                    int idx = ORDER(self, i);
                    if (func_0034C190(self, idx)->info.state != 2 && !gt4_coop_follows(func_0034C190(self, idx)->info.state)) {
                        if (leader == -1)
                            leader = idx;
                        last = idx;
                    }
                }
                if (last == -1)
                    leader = last = 0;
                VEntry *e = ventry(self, 0x140);
                switch (((int (*)(char *))e->fn)((char *)self + e->delta)) {
                case 1:
                    for (i = 0; i < self->count; i++) {
                        if (i != leader)
                            pair(self, &func_0034C190(self, leader)->info, &func_0034C190(self, i)->info, 1.0f);
                    }
                    break;
                case 2: {
                    int rank = func_0034C190(self, leader)->info.rank;
                    for (i = 0; i < rank - 1; i++)
                        pair(self, &func_0034C190(self, ORDER(self, i + 1))->info,
                             &func_0034C190(self, ORDER(self, i))->info, 1.0f);
                    for (i = rank; i < self->count; i++)
                        pair(self, &func_0034C190(self, ORDER(self, i - 1))->info,
                             &func_0034C190(self, ORDER(self, i))->info, 1.0f);
                    break;
                }
                case 0: {
                    int base = func_0034C190(self, leader)->info.rank - 1;
                    f32 f = 1.0f;
                    for (i = base; i > 0; i--)
                        f = pair(self, &func_0034C190(self, ORDER(self, i))->info,
                                 &func_0034C190(self, ORDER(self, i - 1))->info, f);
                    f = 1.0f;
                    for (i = base; i < self->count - 1; i++)
                        f = pair(self, &func_0034C190(self, ORDER(self, i))->info,
                                 &func_0034C190(self, ORDER(self, i + 1))->info, f);
                    break;
                }
                }
            }
            MARK(46);
            each(&s, 20, do_00354A78);
            each(&s, 21, do_003F3368);
            if (self->race->course->xCC8 == 0 && steps == 1)
                func_0035F658(self);
            gt4_glance_take(self);
            if (big && !(self->race->course && (unsigned)self->race->course->xCC8 >= 2)) /* (a replay's camera may be on any of them) */
                drivers(&s, gt4port_phys_serial / (div > 0 ? div : 1));
            else
                each(&s, 22, do_003F71C8);
            gt4_glance_take(0);
            for (i = first; i < total; i++) {
                Entrant *car = func_0034C190(self, i);
                if (car->state->type == 3)
                    func_00355868(car);
            }
            if (solitary && div > 1)
                set_dt_cars(self, first, div); /* back to the tick's step: the frame's tick goes on */
            gt4port_phys_div = saved_div;
            gt4port_phys_tick = saved_tick;
            gt4port_phys_last = saved_last;
        }
    next:
        func_0034C0E0(self);
        MARK(41);
        func_004146E8(self->grid);
        gt4_cars_awake(0);
        MARK(47);
    }
    if (solitary) {
        gt4port_wheel_history_rebase(solo_serial, solo_serial);
        gt4port_phys_serial = solo_serial;
        gt4port_phys_ai_div = solo_ai_div;
    }
}

/* The rate tag sits in the replay header's +0xC8..+0x147, which
   RaceBase__createReplayData zeroes and nothing fills. It is written only
   for rates above 60 Hz and races with drivers of ours (in its upper bytes), so a 60 Hz save stays byte-for-byte the PS2's. */
struct ReplayRateTag {
    char magic[8];
    int div;
    int check;
};
struct ReplayStartTag { /* after the rate's: only for a start the player chose, or a grid of more than six */
    char magic[8];
    int start; /* 0 the course's own; + 0x100: gt4port_grid_boxes */
    int check;
};
static const char replay_start_magic[8] = {'G', 'T', '4', 'P', 'C', 'S', 'T', 0};

struct ReplayCarsTag { /* after the start's: only for a race with Vspec's cars */
    char magic[8];
    int version; /* of the numbers in vspec_cars.h */
    int check;
};
struct ReplayDamageTag { /* after the cars': only for a race whose damage acted on driving */
    char magic[8];
    int full;
    int check;
};
static const char replay_damage_magic[8] = {'G', 'T', '4', 'P', 'C', 'D', 'M', 0};
extern "C" int gt4port_damage_full; /* runtime/damage.c */
extern "C" void gt4_dbg(const char *, ...);
static const char replay_cars_magic[8] = {'G', 'T', '4', 'P', 'C', 'V', 'C', 0};
static const char replay_rate_magic[8] = {'G', 'T', '4', 'P', 'C', 'H', 'Z', 0};

extern "C" void gt4port_replay_rate_load(const char *replay) throw() {
    gt4_rygar_replay_load(replay);
    const ReplayRateTag *t = (const ReplayRateTag *)(replay + 0xC8);
    int div = 1;
    int same = 1;
    for (int i = 0; i < 8; i++)
        same &= t->magic[i] == replay_rate_magic[i];
    const int drivers = t->div >> 8; /* (which computer drivers: gt4_ai_replay_load) */
    same = same && t->check == (t->div ^ 0x5A17C0DE) && (t->div & 0xFF) >= 1 && (t->div & 0xFF) <= 16;
    if (same)
        div = t->div & 0xFF;
    gt4_ai_replay_load(same ? drivers : 0);
    gt4port_replay_div = div;

    const ReplayStartTag *s = (const ReplayStartTag *)(replay + 0xD8);
    same = 1;
    for (int i = 0; i < 8; i++)
        same &= s->magic[i] == replay_start_magic[i];
    const ReplayCarsTag *c = (const ReplayCarsTag *)(replay + 0xE8);
    int cars = 1;
    for (int i = 0; i < 8; i++)
        cars &= c->magic[i] == replay_cars_magic[i];
    replay_has_disc_cars = !(cars && c->check == (c->version ^ 0x5A17C0DE));
    same = same && s->check == (s->start ^ 0x5A17C0DE) && (s->start & ~0x100) >= 0 && (s->start & ~0x100) <= 2;
    gt4port_start_used = same ? s->start & 0xFF : 0;
    gt4port_grid_boxes = same && (s->start & 0x100) != 0;
    const ReplayDamageTag *d = (const ReplayDamageTag *)(replay + 0xF8);
    same = d->full == 1 && d->check == (1 ^ 0x5A17C0DE);
    for (int i = 0; i < 8; i++)
        same &= d->magic[i] == replay_damage_magic[i];
    gt4port_damage_full = same;
}

/* a race (mode 0 or 1) or a replay (2 and up) starts: whose numbers its cars are made with.
   A live race clears replay_has_disc_cars so its immediate in-memory post-race replay (which does
   not call gt4port_replay_rate_load) uses the same car tables rather than inheriting an earlier
   demo or pre-Vspec replay's flag. */
extern "C" void gt4port_cars_begin(unsigned mode) throw() {
    gt4_ee_plain = 0;
    if (mode < 2)
        replay_has_disc_cars = gt4_coop_disc_cars();
    race_has_disc_cars = replay_has_disc_cars;
    gt4port_disc_cars = race_has_disc_cars && gt4_vspec_cars();
    if (gt4port_disc_cars)
        gt4_dbg("%s, its cars have the disc's numbers", mode >= 2 ? "replay: from before Vspec's car changes" : "co-op: the players' car changes differ");
}

extern "C" void gt4port_replay_rate_save(char *replay) throw() {
    gt4_rygar_replay_save(replay);
    if (gt4_vspec_cars() && !race_has_disc_cars) {
        ReplayCarsTag *c = (ReplayCarsTag *)(replay + 0xE8);
        for (int i = 0; i < 8; i++)
            c->magic[i] = replay_cars_magic[i];
        c->version = 1;
        c->check = 1 ^ 0x5A17C0DE;
    }
    if (gt4port_start_used != 0 || gt4port_grid_boxes) {
        ReplayStartTag *s = (ReplayStartTag *)(replay + 0xD8);
        for (int i = 0; i < 8; i++)
            s->magic[i] = replay_start_magic[i];
        s->start = gt4port_start_used | (gt4port_grid_boxes ? 0x100 : 0);
        s->check = s->start ^ 0x5A17C0DE;
    }
    if (gt4port_damage_full) {
        ReplayDamageTag *d = (ReplayDamageTag *)(replay + 0xF8);
        for (int i = 0; i < 8; i++)
            d->magic[i] = replay_damage_magic[i];
        d->full = 1;
        d->check = 1 ^ 0x5A17C0DE;
    }
    if (gt4port_replay_div <= 1 && !gt4_ai_replay_save())
        return;
    ReplayRateTag *t = (ReplayRateTag *)(replay + 0xC8);
    for (int i = 0; i < 8; i++)
        t->magic[i] = replay_rate_magic[i];
    t->div = (gt4port_replay_div < 1 ? 1 : gt4port_replay_div) | gt4_ai_replay_save() << 8;
    t->check = t->div ^ 0x5A17C0DE;
}

/* What the ticks carry from frame to frame outside the cars (wheel history, the gear levels'
   truncation carry) starts afresh with each race and each replay of it, so a replay re-runs
   from the state its race started from. RaceBase__setRunMode (RaceBase::initialize) calls it. */
extern "C" void gt4port_wheel_history_reset(void) throw();
extern "C" void gt4port_carry_reset(void) throw();
extern "C" void gt4_damage_reset(void);
extern "C" float gt4_damage_steer_bias(int car);
extern "C" void gt4_damage_set_particles(void *mgr);
extern "C" void gt4_gearbox_reset(void) throw(); /* runtime/gearbox.c */
extern "C" void gt4port_phys_reset(void) throw() {
    gt4_gearbox_reset();
    gt4_damage_reset();
    gt4port_wheel_history_reset();
    gt4port_carry_reset();
}
