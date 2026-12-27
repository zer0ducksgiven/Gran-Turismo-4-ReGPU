/* Rygar Edition's real gearboxes in a race (docs/GEARBOX.md): between GT4's car and src/game/include/gearbox.h.

   A frame: func_00349FD0 asks gt4_gearbox_controls for what the player does with the pedal and the lever, and puts it into the
   car's control packet, behind what GT4 keeps there. The packet is what a replay is made of, and a time trial's ghost: from
   there on the race, its replay and the ghost read the same three bytes (gt4_gearbox_packet), and a packet without them (the
   option off, any other car, an older replay) leaves the car to GT4, bit for bit.
   A physics tick: func_003535B0 calls gt4_gearbox_begin_tick and gt4_gearbox_end_tick around GT4's drivetrain,
   func_0036D818 gt4_gearbox_torque once it knows the load on the axle.

   Offsets: car + 0x104 is GT4's block of the car's state ("sub" below, +0x440..), car + 0x10 the car's data, + 0x234 its
   gearbox. */
#include "../include/gearbox.h"
#include "../include/grid_ext.h"

typedef unsigned char u8;
typedef signed char s8;
typedef long long s64;

#define F(p, o) (*(float *)((char *)(p) + (o)))
#define U8(p, o) (*(u8 *)((char *)(p) + (o)))
#define S8(p, o) (*(s8 *)((char *)(p) + (o)))
#define S16(p, o) (*(short *)((char *)(p) + (o)))
#define U16(p, o) (*(unsigned short *)((char *)(p) + (o)))
#define U32(p, o) (*(unsigned *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define RPM 0.10471976f

extern int gt4port_phys_div, gt4port_phys_tick, gt4port_phys_last; /* func_0034DB30 */
extern int gt4_gearbox_option(void);                  /* src/hal/rygar/gearbox.cpp */
extern int gt4_gearbox_of(const char *label);
extern int gt4_wheel_rig(int *clutch, int *lever);    /* src/host/wheel.cpp: 1 a clutch pedal, 2 an H-shifter are set up; the pedal 0..255 */
extern void gt4_gearbox_noise(int grind, int teeth, int starter, int crank, int left, int right); /* gearbox.cpp */
extern const char *gt4_rygar_say(const char *key);
extern int gt4_gearbox_worn(const char *label, int day, int parts);            /* what the save's note says of a clutch, in 1/100000 */
extern void gt4_gearbox_wears(const char *label, int day, int parts, int worn); /* and the new note */
extern void gt4_dbg(const char *, ...);
extern float func_00350DA0(char *car);                /* the driven axle's speed */
extern void func_00350F48(char *car);                 /* +0x4FA from +0x4FC, not below idle */
extern float func_003554A0(char *car, float throttle);
extern float func_00356E58(float x, short rpm);
extern void func_0035A5F8(char *car, int which, s8 dir);
extern int func_003C0E78(void *race);                 /* a network race */
extern float func_0034E9A0(const void *curve, void *tuning, float omega); /* the engine's pull at a speed */
extern char DynamicsConductorBattle2P__vtable[];
extern const char *func_00443E60(void *database, s64 id);
extern void *D_006235A8;
extern int func_00446760(void *setup);                /* which clutch is fitted: 1 to 3 as the tuning shops sell them, 0 the car's own */
extern void *func_00441248(void *car);                /* a garage car's setup */
extern int gt4_garage_day(int idx);                   /* used_lots.c: when a garage car came in; below 0, the one you are in */
extern u8 *func_00359510(void *data);                 /* the wheels: how many at +1, which end of the car each is at +0x14 */
extern u8 *func_00360F80(void *data, int wheel, int surface); /* a wheel's tyre record */
extern char *g_gbx_game __asm__("_D_00622F4C");

typedef struct {
    int kind;     /* GBX_ of the car's label: 0 as GT4 has it, -1 a car nobody knows */
    int on;       /* this frame's packet has our bytes */
    int running;  /* the box below is the car's */
    float pedal, was;
    int lever, shift, count, reverse, wear, type;
    int parts;    /* gt4_gbx_spec's: 0 in a packet of the first build */
    float worn;   /* the clutch now; what it began the race with until it is driven */
    float loose[4]; /* gt4_gbx_side's, a wheel's each */
    float side;   /* how much of their side force the dragged wheels kept, this tick's least */
    int mode;     /* GT4's transmission mode, put back when the car is GT4's again */
    float torque; /* GT4's engine, this tick */
    unsigned heard;
    int seen;     /* the lever's place is known: from here a move is a move */
    gt4_gbx_spec s;
    gt4_gbx g;
    gt4_gbx_in in;
} Box;
static Box g_box[GT4_GRID_MAX];
static struct { const char *text, *under; int frames; int leverWas, live, shown, gear; } g_say;

/* the clutch of the player's own car, which outlasts the race. The packets have what it began the race with in sixteenths, so
   that a replay begins the same; the save's note is exact */
static struct { int mine, day, parts, start, told, noted; float before; char label[32]; } g_own;

static void own_start(void)
{
    const int wears = g_own.mine && gt4_gearbox_option() == 3;
    g_own.noted = wears ? gt4_gearbox_worn(g_own.label, g_own.day, g_own.parts) : 0;
    g_own.before = (float)g_own.noted / 100000;
    g_own.start = (int)(g_own.before * 15 + 0.5f);
    g_own.told = 0;
}
/* the car you are in, for GT Auto: its label, the day it came and which clutch it has; "" without one */
const char *gt4_gearbox_mine(int *day, int *parts)
{
    char *garage = g_gbx_game ? g_gbx_game + 0x348 + 0xB8E8 : 0;
    void *setup;
    const char *label;
    int fitted;
    if (!garage || (*day = gt4_garage_day(-1)) < 0) return "";
    setup = func_00441248(garage + 0x7D08);
    label = func_00443E60(&D_006235A8, *(const s64 *)setup), fitted = func_00446760(setup);
    *parts = 1 + (fitted < 0 ? 0 : fitted > 3 ? 3 : fitted);
    return label ? label : "";
}
/* Z-tune's Full Restoration (gt4_vspec_restore): its clutches with it, whichever it has */
void gt4_gearbox_renew(void)
{
    int day, fitted, parts;
    const char *label = gt4_gearbox_mine(&day, &fitted);
    for (parts = 1; label[0] && parts <= 4; parts++)
        if (gt4_gearbox_worn(label, day, parts)) gt4_gearbox_wears(label, day, parts, 0);
}
/* is the race's first car the one you are in? The same car with the same way behind it: Arcade's cars, a licence's and a
   mission's are lent, and as good as new */
static int own(const char *spec, const char *worn)
{
    char *garage = g_gbx_game ? g_gbx_game + 0x348 + 0xB8E8 : 0;
    char *car = garage + 0x7D08;
    if (!garage || !worn || gt4_garage_day(-1) < 0 || *(const s64 *)spec != *(const s64 *)func_00441248(car)) return 0;
    return U32(worn, 0) == U32(car, 0x4A0);
}

static Box *box_of(const char *car)
{
    const int i = U8(car, 0x544);
    return i < GT4_GRID_MAX ? &g_box[i] : 0;
}

/* a race, or a replay of one, starts (gt4port_phys_reset) */
void gt4_gearbox_reset(void)
{
    int i;
    for (i = 0; i < GT4_GRID_MAX; i++) {
        const int kind = g_box[i].kind; /* (the cars may be made before this or after) */
        __builtin_memset(&g_box[i], 0, sizeof g_box[i]);
        g_box[i].kind = kind;
    }
    __builtin_memset(&g_say, 0, sizeof g_say);
    own_start();
}

/* the race's cars are made (DynamicsConductor__initialize): which gearbox car i has. worn: what the car has behind it
   (its metres first) */
void gt4_gearbox_car(char *conductor, int i, const char *spec, const char *worn)
{
    const int option = gt4_gearbox_option();
    if (i < 0 || i >= GT4_GRID_MAX) return;
    (void)conductor;
    g_box[i].kind = -1;
    if (i == 0) g_own.mine = 0, g_own.parts = 1;
    if ((option & 1) && i == 0) {
        const char *label = func_00443E60(&D_006235A8, *(const s64 *)spec);
        const int fitted = func_00446760((void *)spec);
        int n = 0;
        g_box[i].kind = gt4_gearbox_of(label);
        g_own.parts = 1 + (fitted < 0 ? 0 : fitted > 3 ? 3 : fitted);
        g_own.mine = label && g_box[i].kind > GBX_OFF && own(spec, worn);
        g_own.day = g_own.mine ? gt4_garage_day(-1) : 0;
        for (; label && label[n] && n < (int)sizeof g_own.label - 1; n++) g_own.label[n] = label[n];
        g_own.label[n] = 0;
        own_start();
        if (g_box[i].kind >= 0)
            gt4_dbg("gearbox: the player's car %s, kind %d, clutch %d%s, worn %d/100000", label ? label : "?", g_box[i].kind, g_own.parts - 1,
                    g_own.mine ? " of the garage's" : "", g_own.noted);
    }
}

static void say(const char *text, const char *under, int frames)
{
    g_say.text = text, g_say.under = under, g_say.frames = frames;
}

/* what the race display shows under its own messages: 1, text and under filled in */
int gt4_gearbox_message(const char *car, const char **text, const char **under)
{
    if (U8(car, 0x544) != 0) return 0;
    g_say.shown = g_say.frames > 0 && g_say.text;
    if (!g_say.shown) return 0;
    *text = gt4_rygar_say(g_say.text), *under = g_say.under ? gt4_rygar_say(g_say.under) : "";
    return 1;
}

/* who drives the car now: the player, on the road, alone at this computer */
static int driven(const char *car)
{
    const char *race = P(P(car, 4), 0), *course = P(race, 0x84);
    if (U8(car, 0x544) != 0 || S8(car, 0x56A) != 0 || U8(car, 0x56B) != 0 || U16(car, 0x5BE) != 0) return 0;
    if (course && U32(course, 0xCC8) >= 2) return 0; /* a replay */
    return !func_003C0E78((void *)race) && P(P(car, 4), 0x10140) != DynamicsConductorBattle2P__vtable;
}
/* only GT4's plain gearboxes: no CVT, hybrid or electric car */
static int plain(const char *car)
{
    const char *data = P(car, 0x10);
    return U8(data, 0x246) == 0 && U8(data, 0x234) != 7 && U8(data, 0x32) != 2 && U8(data, 0x32) != 4 && U8(data, 0x32) != 3
        && U8(data, 0x236) >= 1 && U8(data, 0x236) < GT4_GBX_RATIOS && F(data, 0x240) > 0;
}

/* 1: the lever isn't to press GT4's shifts for this car (func_0043CF90) */
int gt4_gearbox_takes_lever(void)
{
    int clutch, lever;
    if (g_box[0].kind < 0 || !(gt4_gearbox_option() & 1) || !g_say.live) return 0;
    return gt4_wheel_rig(&clutch, &lever) == 3;
}

/* the control packet's bytes 0x16..0x18: what the player does with the clutch and the lever; how many bytes there are now */
int gt4_gearbox_controls(char *car, unsigned char *extra, int count)
{
    Box *b = box_of(car);
    int clutch = 0, lever = 0;
    if (!b || U8(car, 0x544) != 0) return count;
    g_say.live = 0;
    if (b->kind < 0 || !driven(car) || gt4_wheel_rig(&clutch, &lever) != 3) return count;
    g_say.live = 1;
    if (g_say.frames > 0) g_say.frames--;
    if (b->kind == GBX_OFF || !plain(car)) { /* driven as GT4 has it, but not with the lever */
        if (lever != g_say.leverWas && lever && b->seen) say("gearbox.auto", "gearbox.auto.under", 150);
        g_say.leverWas = lever, b->seen = 1;
        return count;
    }
    if (lever != g_say.leverWas && lever && b->kind != GBX_H && b->running)
        say(b->kind == GBX_SEQ ? "gearbox.seq" : "gearbox.paddles", b->kind == GBX_SEQ ? "gearbox.seq.under" : "gearbox.paddles.under", 150);
    g_say.leverWas = lever;
    extra[6] = (unsigned char)(0xC0 | b->kind << 4 | (gt4_gearbox_option() & 2 ? 8 : 0) | g_own.parts);
    extra[7] = (unsigned char)((b->kind == GBX_H ? lever & 15 : 0) | g_own.start << 4);
    extra[8] = (unsigned char)(b->kind == GBX_PADDLE ? 0 : clutch < 0 ? 0 : clutch > 255 ? 255 : clutch);
    return 9;
}

/* the frame's packet, of a race, a replay or a ghost */
void gt4_gearbox_packet(char *car, unsigned char *pkt)
{
    Box *b = box_of(car);
    const int ours = pkt[3] >= 9 && (pkt[0x16] & 0xC0) == 0xC0 && (pkt[0x16] >> 4 & 3) != 0;
    const int count = (s8)pkt[2];
    if (!b) return;
    if (!ours || !plain(car)) {
        if (b->on) { /* GT4's again (the finish, the pits): in the gear it is in */
            U8(car, 0x546) = (u8)b->mode;
            U8(car, 0x626) = 2;
            b->on = b->running = 0;
        }
        return;
    }
    if (!b->on) b->mode = U8(car, 0x546), b->on = 1, b->was = pkt[0x18] / 255.0f;
    else b->was = b->pedal;
    b->pedal = pkt[0x18] / 255.0f;
    b->lever = pkt[0x17] & 15;
    b->type = pkt[0x16] >> 4 & 3, b->wear = pkt[0x16] >> 3 & 1, b->parts = pkt[0x16] & 7;
    { /* (the pits and the finish give the car back with the clutch it had) */
        const float start = (float)(pkt[0x17] >> 4) / 15;
        if (b->worn < start) b->worn = start;
    }
    b->shift = count > 0 && b->count <= 0 ? 1 : count < 0 && b->count >= 0 ? -1 : 0;
    b->count = count;
    b->reverse = *(short *)(pkt + 0xC) != 0;
    U8(car, 0x546) = 4; /* a manual, whatever the player chose: the pedals are the pedals */
    if (b->type == GBX_H) {
        if (b->shift && g_say.live && U8(car, 0x544) == 0) say("gearbox.h", "gearbox.h.under", 150);
        b->shift = 0, pkt[2] = 0;
    }
}

static void spec_of(Box *b, const char *car)
{
    const char *data = P(car, 0x10), *box = data + 0x234;
    int i;
    b->s.type = b->type, b->s.wear = b->wear, b->s.parts = b->parts;
    b->s.gears = U8(box, 2);
    for (i = 0; i <= b->s.gears && i < GT4_GBX_RATIOS; i++) b->s.ratio[i] = F(box, 0x40 + i * 4);
    b->s.je = F(box, 0xC);
    b->s.idle = U16(data, 0x202) * RPM, b->s.redline = U16(data, 0x200) * RPM;
    { /* the clutch goes with the engine: one that is tuned has a stronger one */
        float most = 0;
        for (i = 0; i <= 32; i++) {
            const float w = b->s.idle + (b->s.redline - b->s.idle) * (float)i / 32, pull = func_0034E9A0(data + 0x134, (void *)(car + 0x6DC), w);
            if (pull > most) most = pull;
        }
        b->s.box = gt4_gbx_lock(most, b->s.je, b->s.redline);
        b->s.lock = b->s.box * gt4_gbx_strength(b->parts);
    }
}

int gt4_gearbox_running(const char *car)
{
    const Box *b = box_of(car);
    return b && b->on;
}

/* before GT4's drivetrain: the pedals and the lever, and the engine's torque for them */
int gt4_gearbox_begin_tick(char *car)
{
    Box *b = box_of(car);
    const char *data = P(car, 0x10);
    const float out = func_00350DA0(car);
    float throttle;
    if (!b || !b->on) return 0;
    if (!b->running) {
        const int moving = U8(car, 0x5C0) == 0 && out * F(data, 0x278) > 8; /* (already in a gear and past a crawl) */
        const int gear = moving ? U8(car, 0x624) : b->type == GBX_PADDLE ? 1 : GBX_N;
        spec_of(b, car);
        gt4_gbx_begin(&b->g, &b->s, gear, F(car, 0x600), out, b->lever);
        if (b->parts) b->g.clutchWear = b->worn;
        b->running = 1;
        gt4_dbg("gearbox: car %d: type %d, %d gears, idle %d, red line %d, engine %d g m2, clutch %d of %d Nm, worn %d/1000, in %d", U8(car, 0x544), b->type, b->s.gears,
                U16(data, 0x202), U16(data, 0x200), (int)(b->s.je * 1000), b->parts, (int)b->s.lock, (int)(b->g.clutchWear * 1000), gear);
    }
    b->in.clutch = b->was + (b->pedal - b->was) * (float)(gt4port_phys_tick + 1) / (float)(gt4port_phys_div < 1 ? 1 : gt4port_phys_div);
    b->in.throttle = F(car, 0x598);
    b->in.out = out;
    b->in.dt = F(car, 0x54C);
    b->in.lever = b->lever;
    b->in.shift = gt4port_phys_tick == 0 ? b->shift : 0;
    b->in.reverse = b->reverse;
    b->in.pedal = b->type != GBX_PADDLE;
    b->in.held = U8(car, 0x5C0) != 0;
    throttle = gt4_gbx_controls(&b->g, &b->s, &b->in);
    F(car, 0x600) = b->g.omega;
    func_00350F48(car); /* (GT4's engine isn't asked below its idle) */
    b->torque = func_003554A0(car, throttle);
    if (U8(data, 0x247) == 4) b->torque += func_00356E58(throttle, S16(car, 0x5FE));
    if (b->g.gear >= 0) U8(car, 0x624) = (u8)b->g.gear;
    U8(car, 0x626) = b->g.gear >= 0 && (b->g.locked || b->g.bite > 0) ? 1 : 0;
    F(car, 0x618) = U8(car, 0x626) ? 1.0f : 0.0f;
    return 1;
}

/* The engine drags the driven wheels (a change down without a blip): what they still hold to the side (gt4_gbx_side). After
   func_00352408 has the tyres' forces, with the clutch as the tick before left it */
void gt4_gearbox_tyres(char *car)
{
    Box *b = box_of(car);
    char *data = P(car, 0x10);
    const u8 *wheels = func_00359510(data);
    const int drive = U8(data, 0x234), all = drive == 3 || drive == 10 || (drive >= 4 && drive != 7 && U8(car, 0x627)); /* (as func_0036D818) */
    float torque;
    int w;
    if (!b || !b->on || !b->running || !b->parts) return;
    b->side = 1;
    if (b->g.gear < 0 || wheels[1] != 4) return;
    torque = -b->g.passed * b->s.ratio[b->g.gear] / (all ? 4 : 2);
    for (w = 0; w < 4; w++) {
        char *r = car + 0x164 + w * 0xEC;
        const int end = wheels[0x14 + w];
        const float best = F(func_00360F80(data, w, U8(r, 0x89)), 0x168), holds = F(r, 0x4C) * F(r, 0x60) * F(data, 0x2C4 + end * 4); /* (load, the road, the wheel's radius) */
        float keeps;
        if (!all && end != U8(data, 0x237)) continue;
        keeps = best > 0 && holds > 1 ? gt4_gbx_side(F(r, 0x38) / best, torque / holds, &b->loose[w]) : 1;
        F(r, 0x68) *= keeps;
        if (keeps < b->side) b->side = keeps;
    }
}

/* in it, with the load on the driven axle: the torque onto it, and the engine's inertia with it */
float gt4_gearbox_torque(char *car, float load, float inertia, float *with)
{
    Box *b = box_of(car);
    gt4_gbx_load l;
    gt4_gbx_out o;
    l.torque = b->torque, l.pull = F(car, 0x5EC), l.friction = F(car, 0x5F0);
    l.load = load, l.inertia = inertia > 0.01f ? inertia : 0.01f;
    l.held = U8(car, 0x5C0) != 0;
    gt4_gbx_solve(&b->g, &b->s, &b->in, &l, &o);
    *with = o.inertia;
    return b->g.gear >= 0 ? o.torque * b->s.ratio[b->g.gear] : 0;
}

/* after it: what the rest of GT4 reads (the rev counter, the sound, the driver's hands) */
void gt4_gearbox_end_tick(char *car)
{
    Box *b = box_of(car);
    const float out = func_00350DA0(car);
    int rpm;
    gt4_gbx_moved(&b->g, &b->s, out);
    if (b->g.gear >= 0) U8(car, 0x624) = (u8)b->g.gear;
    U8(car, 0x626) = b->g.gear >= 0 && (b->g.locked || b->g.bite > 0) ? 1 : 0;
    F(car, 0x600) = b->g.omega;
    rpm = (int)(b->g.omega / RPM);
    S16(car, 0x5FE) = (short)(rpm > 32000 ? 32000 : rpm);
    F(car, 0x610) = F(car, 0x614) = b->g.omega;
    func_0035A5F8(car, 0, b->g.phase ? (s8)b->g.way : 0);
    b->heard |= b->g.events;
    b->g.events = 0;
    b->worn = b->g.clutchWear;
    if (gt4port_phys_last && U8(car, 0x544) == 0 && g_say.live) {
        const unsigned e = b->heard;
        const int note = (int)((g_own.before + b->worn - (float)g_own.start / 15) * 100000);
        b->heard = 0;
        if (g_own.mine && b->wear && note >= g_own.noted + 50) { /* (a twentieth of a percent) */
            g_own.noted = note > 100000 ? 100000 : note;
            gt4_gearbox_wears(g_own.label, g_own.day, g_own.parts, g_own.noted);
        }
        if (!g_own.told && g_own.mine && b->worn > 0.55f) { /* (as the race begins, or when it comes to that) */
            g_own.told = 1;
            say("gearbox.worn", "gearbox.worn.under", 300);
        }
        if (e & GBX_EV_STALL) say("gearbox.stall", b->type == GBX_PADDLE ? 0 : "gearbox.stall.under", 240);
        else if (e & GBX_EV_START) g_say.frames = 0;
        else if (e & GBX_EV_BROKEN) say("gearbox.broken", "gearbox.broken.under", 180);
        else if (e & GBX_EV_BURNT) say("gearbox.burnt", "gearbox.burnt.under", 180);
        else if (e & GBX_EV_HOT) say("gearbox.hot", "gearbox.hot.under", 180);
    }
}

/* a time trial's ghost starts each lap from what the car was at the line (func_0035AB08) */
unsigned gt4_gearbox_keep(const char *car, void *to)
{
    const Box *b = car ? box_of(car) : 0;
    if (to && b) __builtin_memcpy(to, b, sizeof *b);
    return sizeof(Box);
}
void gt4_gearbox_give(char *car, const void *from)
{
    Box *b = box_of(car);
    const int kind = b ? b->kind : 0;
    if (!b) return;
    if (from) __builtin_memcpy(b, from, sizeof *b);
    else __builtin_memset(b, 0, sizeof *b);
    b->kind = kind;
}

/* the gear the race display writes. It adds the gear to '0' and prints that letter in the font GT4meter, which has the
   digits, C, R and an N, but the N is under the letter K; any other letter draws the font's whole texture */
#define GEAR_N ('N' - '0')
#define GEAR_N_PICTURE ('K' - '0')
static int g_shown;
void gt4_gearbox_displays(const char *car) { g_shown = U8(car, 0x544); }
int gt4_gearbox_shown(int gear)
{
    const Box *b = g_shown < GT4_GRID_MAX ? &g_box[g_shown] : 0;
    const int none = b && b->on && b->running && b->g.gear < 0 && !b->g.phase;
    if (!g_shown) g_say.gear = none ? GEAR_N : gear;
    return none ? GEAR_N_PICTURE : gear;
}

#define CLUTCH_COLOUR 0x8050C8F0 /* amber: neither the brake's red nor the throttle's blue (the other way round: ABGR) */
/* the clutch pedal for the bar beside the throttle's and the brake's: below 0, this car's driver has none */
float gt4_gearbox_pedal(void)
{
    const Box *b = g_shown < GT4_GRID_MAX ? &g_box[g_shown] : 0;
    return b && b->on && b->running && b->type != GBX_PADDLE ? b->pedal : -1;
}

unsigned gt4_gearbox_colour(void) { return CLUTCH_COLOUR; }
/* the chase view's third bar, left of the brake's as the pedal is, in a frame like the two GT4 has (RaceABMonitor) */
extern int func_003AFD78(int at, int size, int align);
extern void func_003AFB78(int x, int y, int w, int h);
extern int func_003AFEC8(unsigned colour, float alpha);
extern void func_004A1638(int);
extern void func_004A2808(int, float);
extern void func_004AA168(int);
void gt4_gearbox_bar(const char *monitor)
{
    const float pedal = gt4_gearbox_pedal(), alpha = F(monitor, 0xC);
    const int x = func_003AFD78(S16(monitor, 4), S16(monitor, 8), U8(monitor, 1)) - 10, y = func_003AFD78(S16(monitor, 6), S16(monitor, 0xA), U8(monitor, 2)) + 4;
    const int high = (int)(gbx_clamp(pedal, 0, 1) * 56 + 0.5f);
    if (pedal < 0) return;
    func_004A1638(6);
    func_004A2808(0x44, 1.0f);
    func_004AA168(func_003AFEC8(0x40000000, alpha));
    func_003AFB78(x, y, 4, 56);
    func_004AA168(func_003AFEC8(CLUTCH_COLOUR, alpha));
    if (high) func_003AFB78(x, y + 56 - high, 4, high);
    func_004AA168(func_003AFEC8(0x38DABBCA, alpha));
    func_003AFB78(x, y - 3, 8, 2), func_003AFB78(x + 5, y + 27, 3, 2), func_003AFB78(x, y + 58, 8, 2);
}

/* the cockpit's: the clutch has the arc's frame that is in the dials' picture, the brake a copy of it this much further in.
   x, y: the speedometer's */
const int gt4_gearbox_arc = 10;
void gt4_gearbox_marks(int x, int y, float alpha)
{
    if (gt4_gearbox_pedal() < 0) return;
    x += gt4_gearbox_arc;
    func_004A1638(6);
    func_004A2808(0x44, 1.0f);
    func_004AA168(func_003AFEC8(0x309C9A96, alpha));
    func_003AFB78(x + 121, y + 19, 9, 2), func_003AFB78(x + 134, y + 49, 4, 2), func_003AFB78(x + 134, y + 79, 8, 2);
}

/* The sound. GT4 lets an engine that stands still drone on at its idle's volume, slowed down: the player's fades as it dies and
   is all but silent while the starter turns it. func_003B6B78 says whose sound func_00392640 sets next */
static const char *g_sounds;
void gt4_gearbox_heard(const char *car) { g_sounds = car; }
float gt4_gearbox_play(float gain, float x, float y)
{
    static float alive = 1;
    static int noisy;
    const char *car = g_sounds;
    const Box *b = car ? box_of(car) : 0;
    float to = 1;
    g_sounds = 0;
    if (!b || U8(car, 0x544) != 0 || !b->on || !b->running) {
        if (car && U8(car, 0x544) == 0) alive = 1;
        return 1;
    }
    if (b->g.stalled) to = gbx_clamp(b->g.omega / (GBX_STALL * b->s.idle), 0, 1), to *= to * 0.4f;
    alive += (to - alive) * 0.4f;
    if (alive < 0.004f && to < 0.004f) alive = 0;
    {
        const int grind = (int)(b->g.grind * 1000), starter = b->g.stalled && b->g.tCrank > 0.25f ? 1000 : 0;
        if (grind || starter || noisy) {
            const float apart = b->g.want >= 0 ? gbx_abs(b->g.shaft - gbx_ratio(&b->s, b->g.want) * b->in.out) : 0;
            const float loud = gbx_abs(gain) * 1000;
            gt4_gearbox_noise(grind, (int)(apart * 0.1592f * 36), starter, (int)(b->g.omega * 159.2f), (int)(loud * gbx_abs(x)), (int)(loud * gbx_abs(y)));
        }
        noisy = grind || starter;
    }
    return alive;
}

/* for the tests, the overlay of the automation and the cockpit: 0 when GT4 has the car */
int gt4_gearbox_state(int car, float out[16])
{
    const Box *b = car >= 0 && car < GT4_GRID_MAX ? &g_box[car] : 0;
    if (!b || !b->on || !b->running) return 0;
    out[0] = (float)b->g.gear, out[1] = b->g.omega / RPM, out[2] = b->g.shaft / RPM, out[3] = b->g.bite;
    out[4] = b->g.passed, out[5] = b->g.face, out[6] = (float)b->g.stalled, out[7] = b->g.grind;
    out[8] = b->g.clutchWear, out[9] = b->g.engineWear, out[10] = (float)b->g.locked, out[11] = b->pedal;
    out[12] = (float)b->parts, out[15] = b->side;
    gt4_gbx_zone(&b->s, b->g.clutchWear, &out[13], &out[14]);
    return b->type;
}
/* and what the race display has of it: the message's name or "", the gear as it writes it */
const char *gt4_gearbox_says(int *gear)
{
    *gear = '0' + g_say.gear;
    return g_say.shown ? g_say.text : "";
}
typedef char gt4_gearbox_kept[sizeof(Box) <= 640 ? 1 : -1]; /* (func_0035AB08.cpp's room for it) */
