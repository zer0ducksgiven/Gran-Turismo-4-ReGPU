/* The simulated engine (Z-tune's feature engine_sounds; src/hal/engine_synth.cpp): which of GT4's sounds are the player's engine, and
 * what the engine is doing, once a frame. Nothing of the game's is written: GT4 plays its engine as ever, and the mixer
 * swaps the sound of those voices for the simulated one, at their level. */
typedef unsigned char u8;
typedef unsigned short u16;
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define F(p, o) (*(const float *)((const u8 *)(p) + (o)))

extern int gt4_engine_on(void);
extern int gt4_engine_any_driver(void);
extern int gt4_engine_for(const char *car, const char *layout, const char *size, const char *valves, const char *breath, int race_and_top);
extern void SPEC_DATABASE__DatabaseStorage__getRow(void *database, long long id, void *row);
extern const char *func_00449CD8(int texts, int index); /* one of the database's texts */
extern int func_00448820(long long id, void *info); /* the car's general row: +0x11 is 1 for a race car */
extern void gt4_engine_set(const unsigned *entries, const float *v);
extern void gt4_engine_course(const char *name, const void *runway);
extern char *CourseData__getRunway(void *data);
extern const char *func_004472A0(void *spec); /* the course's name */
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

/* Is the car whose sound is being worked out the one with the simulated engine, and is that heard? Its bangs and turbo are the
 * engine's own then, and GT4's (and Z-tune's bangs) are left out. */
static char *g_simulated;
int gt4_engine_heard(void);  /* src/hal/engine_synth.cpp */
int gt4_engine_simulated(void) { return g_engine_car && g_engine_car == g_simulated && gt4_engine_heard(); }

/* Its engine's row, at +0x38 of the set-up, starts with the numbers of four texts: size, layout, valves, breathing */
static int engine_of(char *setup, int top)
{
    long long row[32], info[8];
    const long long id = *(const long long *)setup, engine = *(const long long *)(setup + 0x38);
    const char *text[4] = { 0, 0, 0, 0 };
    int i, race;
    if (engine != -1) {
        SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, engine, row);
        for (i = 0; i < 4; i++) text[i] = func_00449CD8(*(const int *)(D_006235A8 + 0x1E0), ((const int *)row)[i]);
    }
    race = func_00448820(id, info) && ((const u8 *)info)[0x11] == 1;
    return gt4_engine_for(func_00443E60(D_006235A8, id), text[1], text[0], text[2], text[3], race ? -top : top);
}

/* gain: GT4's, at the engine and (the third) the exhaust: the view, the distance, the sound settings and the fades.
 * The fourth: how far the eye is from the engine, m */
void gt4_engine_voices(char *first, char *second, char *exhaust, const float *gain)
{
    static long long last = -1;
    static int engine;
    char *car = g_engine_car, *source;
    const u8 *data;
    unsigned entries[3];
    long long id;
    float v[15];
    g_engine_car = 0;
    if (!car || !gt4_engine_on() || !(source = *(char **)(car + 0x2894)))
        return;
    if (gt4_engine_any_driver() ? *(const u8 *)(source + 0x544) != 0 : *(const u8 *)(source + 0x56A) != 0)
        return; /* (not the player's) */
    { /* A time trial's or a free run's ghost counts as the player's too: the first car in the race is the one */
        static unsigned step;
        static int car_no, seen;
        extern unsigned gt4_engine_ms(void); /* src/hal/engine_synth.cpp */
        const int no = *(const u8 *)(source + 0x544);
        const unsigned now = gt4_engine_ms();
        if (seen && now - step < 500 && no > car_no) return;
        seen = 1, step = now, car_no = no;
    }
    id = *(const long long *)(car + 0x20); /* (its set-up in use, which starts with its row) */
    if (id != last)
        last = id, engine = engine_of(car + 0x20, *(const u16 *)(*(const u8 **)(source + 0x10) + 0x200));
    if (!engine) {
        if (g_simulated == car) g_simulated = 0;
        return;
    }
    g_simulated = car;
    entries[0] = (unsigned)(long)first, entries[1] = (unsigned)(long)second, entries[2] = (unsigned)(long)exhaust;
    data = *(const u8 **)(source + 0x10);
    v[0] = F(source, 0x738), v[1] = F(source, 0x598), v[2] = (float)*(const u8 *)(source + 0x624), v[3] = (float)engine;
    v[4] = (float)*(const u16 *)(data + 0x202), v[5] = (float)*(const u16 *)(data + 0x200);
    v[6] = (float)engine_parts(car + 0x20);
    v[7] = gain[0] < 0 ? -gain[0] : gain[0], v[8] = gain[2] < 0 ? -gain[2] : gain[2];
    v[9] = F(source, 0x640), v[10] = gain[3];
    v[11] = F(source, 0x888), v[12] = F(source, 0x88C), v[13] = F(source, 0x890), v[14] = F(source, 0x674);
    { /* the course it is heard on */
        const char *conductor = P(source, 4), *course = conductor ? P(conductor, 0xCBD8) : 0;
        const char *runway = course ? CourseData__getRunway(P(course, 4)) : 0, *name = runway ? func_004472A0(P(P(conductor, 0), 0x70)) : 0;
        if (name) gt4_engine_course(name, runway);
    }
    gt4_engine_set(entries, v);
}
