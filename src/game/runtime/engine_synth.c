/* The simulated engine (Z-tune's feature engine_sounds; src/hal/engine_synth.cpp): which of GT4's sounds are the player's engine, and
 * what the engine is doing, once a frame. Nothing of the game's is written: GT4 plays its engine as ever, and the mixer
 * swaps the sound of those voices for the simulated one, at their level. */
typedef unsigned char u8;
typedef unsigned short u16;
#define F(p, o) (*(const float *)((const u8 *)(p) + (o)))

extern int gt4_engine_on(void);
extern int gt4_engine_any_driver(void);
extern int gt4_engine_for(const char *car, const char *layout, const char *size, const char *valves, const char *breath, int race_and_top);
extern void SPEC_DATABASE__DatabaseStorage__getRow(void *database, long long id, void *row);
extern const char *func_00449CD8(int texts, int index); /* one of the database's texts */
extern int func_00448820(long long id, void *info); /* the car's general row: +0x11 is 1 for a race car */
extern void gt4_engine_set(const unsigned *entries, const float *v);
extern const char *func_00443E60(void *database, long long id); /* a car's label */
extern char D_006235A8[];

/* The stages of the parts on a car's set-up, as the tuning shop knows them: -1 none, 0 as sold (a race car's too) */
extern int func_00446820(void *setup); /* exhaust */
extern int func_004466E0(void *setup); /* turbo kit */
extern int func_004466A0(void *setup); /* NA tune */
extern int func_004468A0(void *setup); /* supercharger */
extern int func_00446660(void *setup); /* computer */
extern int func_004465A0(void *setup); /* port polish */
extern int func_004465E0(void *setup); /* balancing */

/* The gearbox: 0 as sold, 1 close, 2 super close, 3 full custom. The set-up's ids have their tables' numbers in their upper halves: gears are 11 */
static int gearbox_stage(const long long *q)
{
    static long long last = -1;
    static int stage;
    long long row[32];
    int i;
    for (i = 1; i < 34; i++)
        if ((int)(q[i] >> 32) == 11 && (unsigned)q[i] != 0xFFFFFFFFu) {
            if (q[i] != last) {
                SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, last = q[i], row);
                stage = ((const u8 *)row)[34];
                if (stage > 3) stage = 0;
            }
            return stage;
        }
    return 0;
}

/* ... as one number, hal::EngineParts' (src/hal/engine_tune.h). Looked up when the parts change: each is a row of a table. */
static int engine_parts(char *setup)
{
    static const u8 at[7] = { 26, 22, 21, 33, 20, 17, 18 }; /* where each part's id is */
    static long long ids[7];
    static int stages = -1;
    const long long *q = (const long long *)setup;
    int i, n, change = stages < 0;
    for (i = 0; i < 7; i++)
        if (ids[i] != q[at[i]]) ids[i] = q[at[i]], change = 1;
    if (!change) return stages;
    stages = (n = func_00446820(setup)) > 0 ? n > 9 ? 9 : n : 0;
    stages += 10 * ((n = func_004466E0(setup)) > 0 ? n > 9 ? 9 : n : 0);
    stages += 100 * ((n = func_004466A0(setup)) > 0 ? n > 9 ? 9 : n : 0);
    stages += 1000 * (ids[3] != -1 && func_004468A0(setup) >= 0);
    stages += 10000 * ((func_00446660(setup) > 0) + (func_004465A0(setup) > 0) + (func_004465E0(setup) > 0));
    return stages;
}

static char *g_engine_car; /* whose sound is being worked out (func_003B6B78, then func_00392640) */
void gt4_engine_car(char *car) { g_engine_car = car; }

/* The car heard, for the picture's camera (gt4_engine_eye) */
static struct { char *source, *car; unsigned at; float pipe[3]; char *pipes_of; long long pipes_id; } g_heard_car;
extern unsigned gt4_engine_ms(void); /* src/hal/engine_synth.cpp */
extern void gt4_engine_place(const float *v);
extern void gt4_engine_course(const char *name, const void *runway); /* src/hal/engine_roofs.cpp */
extern const char *func_004472A0(void *spec); /* the course's name */
extern char *CourseData__getRunway(void *data);
extern float func_00344798(void *source, float t); /* where it is, t: 0 now, 1 the step before */
extern float func_003447F8(void *source, float t);
extern float func_00344828(void *source, float t);
extern float func_003448B8(void *source, float t); /* and the way it points */
extern float func_0057D2B8(float a), func_0057D1F0(float a); /* sine, cosine */
extern int func_003FA910(void *source); /* 1 the engine is in front, 2 amidships, 3 behind, 4 in front, all wheels driven */

/* The ends of its exhaust pipes, as the flames have them (gt4_backfire_draw): x right, y up, z to the back of the car */
void gt4_engine_pipes(char *emitter, const float *pipes, int stride, int n)
{
    char *car = emitter - 0x2890;
    float at[3] = { 0, 0, 0 };
    int i, k;
    if (car != g_heard_car.car || n <= 0 || n > 16) return;
    for (i = 0; i < n; i++)
        for (k = 0; k < 3; k++) at[k] += pipes[i * stride + k] / (float)n;
    for (k = 0; k < 3; k++)
        if (!(at[k] > -4 && at[k] < 4)) return;
    for (k = 0; k < 3; k++) g_heard_car.pipe[k] = at[k];
    g_heard_car.pipes_of = car, g_heard_car.pipes_id = *(const long long *)(car + 0x20);
}

/* The race's picture is drawn with the view m (rows; right, up and behind it), of the time t */
void gt4_engine_eye(const float *m, float t)
{
    static const float engines[3] = { -1.35f, 0.7f, 1.7f };
    char *s = g_heard_car.source;
    float at[3], v[21], yaw, sn, cs, spots[4][3];
    int i, k, where;
    if (!s || gt4_engine_ms() - g_heard_car.at > 250) return;
    at[0] = func_00344798(s, t), at[1] = func_003447F8(s, t), at[2] = func_00344828(s, t), yaw = func_003448B8(s, t);
    sn = func_0057D2B8(yaw), cs = func_0057D1F0(yaw);
    where = func_003FA910(s);
    where = where == 2 ? 1 : where == 3 ? 2 : 0;
    spots[0][0] = 0, spots[0][1] = 0.5f, spots[0][2] = engines[where];
    if (g_heard_car.pipes_of == g_heard_car.car && g_heard_car.pipes_id == *(const long long *)(g_heard_car.car + 0x20))
        for (k = 0; k < 3; k++) spots[1][k] = g_heard_car.pipe[k] * (k ? 1.0f : 0.2f); /* (a pipe at one side: the car would lean to it all race long) */
    else
        spots[1][0] = 0, spots[1][1] = 0.3f, spots[1][2] = 2.1f;
    spots[2][0] = 0, spots[2][1] = 0.4f, spots[2][2] = where ? 1.2f : 0.1f;
    spots[3][0] = 0, spots[3][1] = 0.6f, spots[3][2] = 0;
    for (i = 0; i < 4; i++) {
        const float x = at[0] + spots[i][0] * cs + spots[i][2] * sn, y = at[1] + spots[i][1], z = at[2] - spots[i][0] * sn + spots[i][2] * cs;
        for (k = 0; k < 3; k++) v[i * 3 + k] = x * m[k] + y * m[4 + k] + z * m[8 + k] + m[12 + k];
    }
    for (k = 0; k < 3; k++) v[12 + k] = -sn * m[k] - cs * m[8 + k];
    for (k = 0; k < 3; k++) v[15 + k] = at[k];
    v[18] = -sn, v[19] = 0, v[20] = -cs;
    gt4_engine_place(v);
}

/* Is the car whose sound is being worked out the one with the simulated engine, and is that heard? Its bangs and turbo are the
 * engine's own then, and GT4's (and Z-tune's bangs) are left out. */
static char *g_simulated;
int gt4_engine_heard(void);  /* src/hal/engine_synth.cpp */
int gt4_engine_simulated(void) { return g_engine_car && g_engine_car == g_simulated && gt4_engine_heard(); }

/* Its engine's row, at +0x38 of the set-up, starts with the numbers of four texts: size, layout, valves, breathing */
static int engine_from(long long id, long long engine, int top)
{
    long long row[32], info[8];
    const char *text[4] = { 0, 0, 0, 0 };
    int i, race;
    if (engine != -1) {
        SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, engine, row);
        for (i = 0; i < 4; i++) text[i] = func_00449CD8(*(const int *)(D_006235A8 + 0x1E0), ((const int *)row)[i]);
    }
    race = func_00448820(id, info) && ((const u8 *)info)[0x11] == 1;
    return gt4_engine_for(func_00443E60(D_006235A8, id), text[1], text[0], text[2], text[3], race ? -top : top);
}
static int engine_of(char *setup, int top) { return engine_from(*(const long long *)setup, *(const long long *)(setup + 0x38), top); }

/* The engine a car is sold with, for its settings page (src/hal/engine_flutter.cpp): a car's row starts with the key of its row
 * of DEFAULT_PARTS (table 36), whose twelfth pair is the engine's */
extern long long func_00443E00(void *database, const char *label, int table); /* a label's row, -1 if there is none */
int gt4_engine_of_car(const char *label)
{
    long long row[64], info[8];
    const long long id = label ? func_00443E00(D_006235A8, label, 0) : -1;
    if (id == -1 || !func_00448820(id, info)) return 0;
    row[11] = -1;
    SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, 36LL << 32 | *(const unsigned *)info, row);
    return (int)(row[11] >> 32) == 12 ? engine_from(id, row[11], 7000) : 0;
}

static long long g_engine_id = -1; /* the car's set-up heard last, and its engine's place in the list */
static int g_engine_no;

/* A race is being set up (DynamicsConductor__initialize): the car that will be heard, so that its engine is made by the time it starts */
extern void gt4_engine_soon(int engine, int idle, int top, int parts);
extern void *gt4_grid_slot(void *conductor, unsigned off, unsigned stride, int i); /* grid_ext.c */
void gt4_engine_race(char *conductor, char *(*setup_of)(char *conductor, int i))
{
    const int count = *(const int *)(conductor + 0xF8A0);
    const u8 *data;
    char *setup, *car;
    int i;
    if (!gt4_engine_on()) return;
    for (i = 0; i < count && i < 32; i++) {
        car = (char *)gt4_grid_slot(conductor, 0x6698, 0x10A0, i);
        if (gt4_engine_any_driver() ? *(const u8 *)(car + 0x544) != 0 : *(const u8 *)(car + 0x56A) != 0) continue;
        if (!(setup = setup_of(conductor, i)) || !(data = *(const u8 **)(car + 0x10))) return;
        if (*(const long long *)setup != g_engine_id)
            g_engine_id = *(const long long *)setup, g_engine_no = engine_of(setup, *(const u16 *)(data + 0x200));
        gt4_engine_soon(g_engine_no, *(const u16 *)(data + 0x202), *(const u16 *)(data + 0x200), engine_parts(setup));
        return;
    }
}

/* gain: GT4's, at the engine and (the third) the exhaust: the view, the distance, the sound settings and the fades.
 * The fourth: how far the eye is from the engine, m */
void gt4_engine_voices(char *first, char *second, char *exhaust, const float *gain)
{
    int engine;
    char *car = g_engine_car, *source;
    const u8 *data;
    unsigned entries[3];
    long long id;
    float v[12];
    g_engine_car = 0;
    if (!car || !gt4_engine_on() || !(source = *(char **)(car + 0x2894)))
        return;
    if (gt4_engine_any_driver() ? *(const u8 *)(source + 0x544) != 0 : *(const u8 *)(source + 0x56A) != 0)
        return; /* (not the player's) */
    { /* A time trial's or a free run's ghost counts as the player's too: the first car in the race is the one */
        static unsigned step;
        static int car_no, seen;
        const int no = *(const u8 *)(source + 0x544);
        const unsigned now = gt4_engine_ms();
        if (seen && now - step < 500 && no > car_no) return;
        seen = 1, step = now, car_no = no;
    }
    id = *(const long long *)(car + 0x20); /* (its set-up in use, which starts with its row) */
    if (id != g_engine_id)
        g_engine_id = id, g_engine_no = engine_of(car + 0x20, *(const u16 *)(*(const u8 **)(source + 0x10) + 0x200));
    engine = g_engine_no;
    if (!engine) {
        if (g_simulated == car) g_simulated = 0;
        return;
    }
    g_simulated = car;
    g_heard_car.source = source, g_heard_car.car = car, g_heard_car.at = gt4_engine_ms();
    { /* the course, for its tunnels */
        char *conductor = *(char **)(source + 4), *held = conductor ? *(char **)(conductor + 0xCBD8) : 0;
        if (held) gt4_engine_course(func_004472A0(*(void **)(*(char **)conductor + 0x70)), CourseData__getRunway(*(void **)(held + 4)));
    }
    entries[0] = (unsigned)(long)first, entries[1] = (unsigned)(long)second, entries[2] = (unsigned)(long)exhaust;
    data = *(const u8 **)(source + 0x10);
    v[0] = F(source, 0x738), v[1] = F(source, 0x598), v[2] = (float)*(const u8 *)(source + 0x624), v[3] = (float)engine;
    v[4] = (float)*(const u16 *)(data + 0x202), v[5] = (float)*(const u16 *)(data + 0x200);
    v[6] = (float)engine_parts(car + 0x20);
    v[7] = gain[0] < 0 ? -gain[0] : gain[0], v[8] = gain[2] < 0 ? -gain[2] : gain[2];
    v[9] = F(source, 0x640), v[10] = gain[3], v[11] = (float)gearbox_stage((const long long *)(car + 0x20));
    gt4_engine_set(entries, v);
}
