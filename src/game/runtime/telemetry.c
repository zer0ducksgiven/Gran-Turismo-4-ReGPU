/* Telemetry out (gt4.ini telemetry; src/hal/telemetry.cpp): the player's car read from its record in the
   dynamics conductor once a simulation step, nothing of it written. The fields are those GT4's own race HUD
   reads (RaceDisplay::update and the Automobile getters) and the physics' (checked on a recorded race: the
   velocities against the position's differences, the rates against the angles'). */
#include "../include/telemetry.h"
#include "../include/grid_ext.h"

typedef unsigned char u8;
typedef unsigned short u16;
#define F(p, o) (*(const float *)((const u8 *)(p) + (o)))
#define I(p, o) (*(const int *)((const u8 *)(p) + (o)))

extern void *gt4_grid_slot(void *base, unsigned off, unsigned stride, int i);
extern u8 *func_00359510(void *);           /* the wheel layout */
extern u8 *func_00360F80(void *, int, int); /* wheel i's tyre record on surface j */

static float root(float x) { return x > 0.0f ? __builtin_sqrtf(x) : 0.0f; }

/* Where the cars are and which is the player's, for its livery (src/host/livery.h): each step of a race, replays too, and
   when the computer drives it (B-spec: none is the player's then; the first is, as gt4_presence_step takes its name) */
extern int gt4_livery_wanted(void);
extern void gt4_livery_places(const float (*places)[3], int count, int player);
void gt4_livery_step(char *conductor)
{
    static float at[GT4_GRID_MAX][3]; /* (livery::kMaxCars) */
    int i, k, count, player = -1;
    if (!conductor || !gt4_livery_wanted() || (count = I(conductor, 0xF8A0)) <= 0)
        return;
    if (count > GT4_GRID_MAX)
        count = GT4_GRID_MAX;
    for (i = 0; i < count; i++) {
        const u8 *c = (const u8 *)gt4_grid_slot(conductor, 0x6698, 0x10A0, i);
        if (c[0x56A] == 0 && player < 0)
            player = i;
        for (k = 0; k < 3; k++)
            at[i][k] = F(c, 0x888 + k * 4);
    }
    gt4_livery_places(at, count, player < 0 ? 0 : player);
}

/* The cockpit view's dashboard (src/host/cockpit_dash.cpp): what its dials show, each step of a race, and how they are
   marked, as the race's own panel has it (func_0039D218 asks func_0036CDF8) */
extern int gt4_cockpit_up(void);
extern void gt4_dash_values(const float *v);
extern void gt4_head_step(const float *v, unsigned serial); /* (src/hal/cockpit_head.cpp) */
extern unsigned gt4port_hfr_serial;
extern void func_0036CDF8(void *data, int *miles, int *speedTop, int *redFrom, int *revsTop);
/* Which kits the player's car has that it did not leave the factory with: 1 a turbo's, 2 a supercharger's. An entry's parts
   (+0x20: SPEC_DATABASE::CarEquipments) are 64-bit ids, their table in the top half, in the order func_00440B50 puts them:
   22 the turbo kit (table 14), 33 the supercharger (28). The car's own by func_00444480, which fills such a list for a car */
extern int func_00444480(void *equipments, long long car);
extern int gt4_dash_kit_forced(void);
extern void gt4_dbg(const char *, ...);
static float last_pressure;
static int boost_kit(char *race, int player)
{
    static long long own[64];
    static long long last[3];
    static int kit;
    const struct { int count, pad; char **items; } *l;
    const long long *q;
    const int forced = gt4_dash_kit_forced(); /* (a test) */
    if (forced >= 0)
        return forced;
    if (!race || !(l = *(void **)(race + 0x60)) || player >= l->count || !l->items[player])
        return 0;
    q = (const long long *)(l->items[player] + 0x20);
    if (q[0] == last[0] && q[22] == last[1] && q[33] == last[2])
        return kit;
    last[0] = q[0], last[1] = q[22], last[2] = q[33];
    kit = 0;
    if (func_00444480(own, q[0])) {
        if ((int)(q[22] >> 32) == 14 && q[22] != own[22])
            kit |= 1;
        if ((int)(q[33] >> 32) == 28 && q[33] != own[33])
            kit |= 2;
    }
    gt4_dbg("boost: turbo part %x:%x (its own %x:%x), supercharger %x:%x (%x:%x): kit %d", (int)(q[22] >> 32), (int)q[22], (int)(own[22] >> 32), (int)own[22],
            (int)(q[33] >> 32), (int)q[33], (int)(own[33] >> 32), (int)own[33], kit);
    last_pressure = -1;
    return kit;
}

int gt4_gearbox_state(int car, float out[16]); /* gearbox.c */
void gt4_dash_step(char *conductor, char *race)
{
    float v[16], real[16];
    int kit;
    const u8 *c;
    int i, count, miles = 0, speedTop = 0, redFrom = 0, revsTop = 0;
    if (!conductor || !gt4_cockpit_up() || (count = I(conductor, 0xF8A0)) <= 0)
        return;
    for (i = 0; i < count && i < 32; i++)
        if (((const u8 *)gt4_grid_slot(conductor, 0x6698, 0x10A0, i))[0x56A] == 0)
            break;
    /* (none the player's: the computer drives it, the first) */
    c = (const u8 *)gt4_grid_slot(conductor, 0x6698, 0x10A0, i < count && i < 32 ? i : 0);
    func_0036CDF8(*(void *const *)(c + 0x10), &miles, &speedTop, &redFrom, &revsTop);
    v[0] = F(c, 0x738), v[1] = F(c, 0x640) * (miles ? 2.2369363f : 3.6f), v[2] = (float)c[0x624], v[3] = -F(c, 0x560);
    v[4] = (float)miles, v[5] = (float)speedTop, v[6] = (float)redFrom, v[7] = (float)revsTop;
    v[8] = F(c, 0x654), v[9] = F(c, 0x658); /* how it speeds up and is pushed sideways (auto_race.c's a_long, a_lat): a cup's water */
    /* What a boost gauge shows, kgf/cm2 over the open air: the engine's own (func_003554A0: 1 is the open air; +0x230 of the
       car's data 0: it has no turbo, and only the throttle's vacuum is made up here) */
    v[10] = F(*(const u8 *const *)(c + 0x10), 0x230) != 0.0f ? F(c, 0x60C) - 1.0f : (F(c, 0x58C) - 1.0f) * 0.65f;
    kit = boost_kit(race, i < count && i < 32 ? i : 0);
    if ((kit & 2) && F(*(const u8 *const *)(c + 0x10), 0x230) == 0.0f) /* (GT4 has no pressure for a supercharger: a blower turned by the engine) */
        v[10] += F(c, 0x58C) * 0.60f * F(c, 0x738) / (float)(*(const u16 *)(*(const u8 *const *)(c + 0x10) + 0x200) + 1);
    if (v[10] > last_pressure + 0.2f)
        last_pressure = v[10], gt4_dbg("boost: %d/100 kgf/cm2, turbo %d", (int)(v[10] * 100), F(*(const u8 *const *)(c + 0x10), 0x230) != 0.0f);
    v[11] = (float)kit;
    /* the driver's feet: the throttle as the engine has it (closed over a shift, blipped for one down), the brake; and whether the
       car is between two gears (+0x626 3; +0x624 is the new one from its first step on) */
    v[12] = F(c, 0x598), v[13] = F(c, 0x590), v[14] = (float)(c[0x626] == 3);
    v[15] = -1;
    if (gt4_gearbox_state(c[0x544], real)) { /* Rygar Edition's real gearboxes: out of gear, and the driver's own clutch */
        if (real[0] < 0)
            v[2] = -1;
        v[15] = real[11];
    }
    gt4_dash_values(v);
    {
        const float head[6] = { F(c, 0x654), F(c, 0x658), F(c, 0xA28 + 4), -F(c, 0x680), F(c, 0x640), v[3] };
        gt4_head_step(head, gt4port_hfr_serial);
    }
}

/* runMode: the race's (RaceBase +0xCC8): 0 and 1 driven, 2 and up replays */
void gt4_telemetry_step(char *conductor, unsigned step, int runMode)
{
    static Gt4Telemetry t;
    int count, i, w, wheels, layout;
    const u8 *car = 0, *data;
    if (!conductor || (unsigned)runMode >= 2u || !gt4_telemetry_on())
        return;
    count = I(conductor, 0xF8A0);
    for (i = 0; i < count && i < 32; i++) {
        car = (const u8 *)gt4_grid_slot(conductor, 0x6698, 0x10A0, i);
        if (car[0x56A] == 0) /* the player's (2: a computer driver's; +0x56B is set while the start drives it) */
            break;
        car = 0;
    }
    if (!car || !(data = *(const u8 *const *)(car + 0x10)))
        return;
    t.step = step;
    t.rpm = F(car, 0x738);
    t.rpmMax = (float)*(const u16 *)(data + 0x200);
    t.rpmIdle = (float)*(const u16 *)(data + 0x202);
    t.engine = 2166136261u; /* (the engine's revs table and limits) */
    for (i = 0x134; i < 0x134 + 0x6C; i++)
        t.engine = (t.engine ^ data[i]) * 16777619u;
    for (i = 0x200; i < 0x204; i++)
        t.engine = (t.engine ^ data[i]) * 16777619u;
    t.gear = car[0x624], t.clutch = 0;
    {
        float real[16];
        if (gt4_gearbox_state(car[0x544], real))
            t.gear = real[0] < 0 ? 11 : t.gear, t.clutch = real[11];
    }
    t.throttle = F(car, 0x58C);
    t.brake = F(car, 0x590);
    t.handbrake = F(car, 0x594);
    t.steer = -F(car, 0x560);
    t.speed = F(car, 0x640);
    for (i = 0; i < 3; i++) {
        t.position[i] = F(car, 0x888 + i * 4);
        t.velocity[i] = F(car, 0xA28 + i * 4);
    }
    t.pitch = F(car, 0x66C), t.roll = F(car, 0x670), t.yaw = F(car, 0x674);
    t.yawRate = F(car, 0x680), t.pitchRate = F(car, 0x684), t.rollRate = F(car, 0x688);
    t.fuelMax = F(car, 0x5D0), t.fuel = F(car, 0x5D4);
    t.boost = F(data, 0x10D8) > 0.0f ? F(car, 0x5E4) : 0.0f;
    layout = data[0x234]; /* (as func_003F9D00 takes it) */
    t.drivetrain = layout == 1 ? 0 : layout == 0 || (layout >= 5 && layout <= 7) ? 1 : 2;
    t.rank = car[0x5B3];
    t.cars = count;
    t.lap = *(const short *)(car + 0x5B0);
    t.clock = (unsigned)I(conductor, 0xF898) / 3u;
    t.lapStart = (unsigned)I(car, 0x718);
    wheels = func_00359510((void *)data)[1];
    for (w = 0; w < 4; w++) {
        const u8 *r = car + 0x164 + w * 0xEC;
        t.wheel[w].speed = F(r, 0x20);
        t.wheel[w].angle = F(r, 0x24);
        t.wheel[w].press = -F(r, 0x94);
        t.wheel[w].ground = F(r, 0x48) > 0.0f;
        t.wheel[w].slipAlong = t.wheel[w].grip = 0.0f;
        if (w < wheels && t.wheel[w].ground) {
            const u8 *tyre = func_00360F80((void *)data, w, r[0x89]);
            const float slip = F(r, 0x38), circle = F(r, 0x58) * F(r, 0x4C);
            const float best = slip > 0.0f ? F(tyre, 0x168) : -F(tyre, 0x164);
            if (best > 0.0f)
                t.wheel[w].slipAlong = slip / best;
            if (circle > 0.0f)
                t.wheel[w].grip = root(F(r, 0x68) * F(r, 0x68) + F(r, 0x6C) * F(r, 0x6C)) / circle;
        }
    }
    gt4_telemetry_out(&t);
}

/* Discord's status (src/host/discord.cpp): about once a second while a race runs, the course, the player's car, the race's
   label (its kind), laps and place. The race (RaceBase +0x6C, func_003B7850's): +0 its laps (0: against the clock), +0x60
   its entries (an entry's +0x20 is its car's 64-bit id), +0x70 its spec (+0xA0 the course's 64-bit id). The names by the
   database's own lookups: the course's code (func_004472A0; discord.cpp has the names: COURSE_NAME has few), CAR_NAME (table 0x27) +0 the car's
   (as func_00445370). */
extern int gt4_presence_on(void);
extern void gt4_presence_race(const char *course, const char *car, const char *label, int runMode, int rank, int cars,
                              int lap, int laps);
extern char *func_004472A0(void *spec);
extern char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
extern long long func_004454C0(void *id);
extern int SPEC_DATABASE__DatabaseStorage__getRow_2(void *db, int key, int table, void *row);
extern const char *func_00449CD8(int pool, int string);
extern char D_006235A8[];

typedef struct { int count, pad; char **items; } Gt4Entries;

void gt4_presence_step(char *conductor, char *race, unsigned step, int runMode)
{
    static unsigned last;
    int count, i, player = -1, rank = 0, lap = 0;
    const char *course = 0, *car = 0, *label = 0;
    void *spec;
    if (!conductor || !race || step - last < 60u || !gt4_presence_on())
        return;
    last = step;
    count = I(conductor, 0xF8A0);
    for (i = 0; i < count && i < 32; i++) {
        const u8 *c = (const u8 *)gt4_grid_slot(conductor, 0x6698, 0x10A0, i);
        if (c[0x56A] == 0) { /* the player's (as gt4_telemetry_step) */
            player = i;
            rank = c[0x5B3];
            lap = *(const short *)(c + 0x5B0);
            break;
        }
    }
    spec = *(void **)(race + 0x70);
    if (spec) {
        course = func_004472A0(spec);
        label = SPEC_DATABASE__RaceSpec__getRaceLabel(spec);
    }
    {
        const Gt4Entries *l = *(const Gt4Entries **)(race + 0x60);
        const int pick = player >= 0 ? player : 0;
        if (l && pick < l->count && l->items[pick]) {
            int row[16];
            const long long id = func_004454C0(l->items[pick] + 0x20);
            if (SPEC_DATABASE__DatabaseStorage__getRow_2(D_006235A8, (int)id, 0x27, row))
                car = func_00449CD8(I(D_006235A8, 0x1E4), row[0]);
        }
    }
    gt4_presence_race(course, car, label, runMode, rank, count, lap, I(race, 0));
}

/* The riding car's name, for the livery (src/host/livery.h: a livery for the player's car goes on it in the menus as in
   races). The game data (D_00622F4C, as the direct race hook has it) holds at +0x348 (func_0043A528) the object with the garage at +0xB8E8 (func_0043ACC0):
   1000 records of 0x20 bytes from +8, the riding one's index at +0x81C8 (-1: none), its full record at +0x7D08
   (MGarage get_riding_car). The car's 64-bit id is looked up in CAR_NAME as gt4_presence_step does. Run as each menu
   page starts (title_quit.c). */
extern char *D_00622F4C;
extern void gt4_dbg(const char *, ...);
extern void gt4_livery_riding_car(const char *name);
extern int gt4_livery_wanted(void);
void gt4_riding_car_note(void)
{
    static int told;
    const char *garage, *rec;
    int idx, row[16];
    long long id;
    if (!gt4_livery_wanted() || !D_00622F4C)
        return;
    garage = D_00622F4C + 0x348 + 0xB8E8;
    idx = I(garage, 0x81C8);
    if (idx < 0 || idx >= 1000)
        return;
    rec = garage + 8 + idx * 0x20;
    id = *(const long long *)rec; /* (the record's first 8 bytes: the car's id) */
    if (id <= 0 || !SPEC_DATABASE__DatabaseStorage__getRow_2(D_006235A8, (int)id, 0x27, row))
        return;
    if (!told) /* (the rest of the record, once: what else tells a car from another of its model) */
        told = 1, gt4_dbg("livery: riding car record %08X %08X %08X %08X %08X %08X %08X %08X", I(rec, 0), I(rec, 4), I(rec, 8), I(rec, 12),
                          I(rec, 16), I(rec, 20), I(rec, 24), I(rec, 28));
    gt4_livery_riding_car(func_00449CD8(I(D_006235A8, 0x1E4), row[0]));
}
