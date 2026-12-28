/* The simulated engine (gt4.ini engine_synth; src/hal/engine_synth.cpp): which of GT4's sounds are the player's engine, and
 * what the engine is doing, once a frame. Nothing of the game's is written: GT4 plays its engine as ever, and the mixer
 * swaps the sound of those voices for the simulated one, at their level. */
typedef unsigned char u8;
typedef unsigned short u16;
#define F(p, o) (*(const float *)((const u8 *)(p) + (o)))

extern int gt4_engine_on(void);
extern int gt4_engine_any_driver(void);
extern int gt4_engine_for(const char *car);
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

/* gain: GT4's, at the engine and (the third) the exhaust: the view, the distance, the sound settings and the fades */
void gt4_engine_voices(char *first, char *second, char *exhaust, const float *gain)
{
    static long long last = -1;
    static int engine;
    char *car = g_engine_car, *source;
    const u8 *data;
    unsigned entries[3];
    long long id;
    float v[9];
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
        last = id, engine = gt4_engine_for(func_00443E60(D_006235A8, id));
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
    gt4_engine_set(entries, v);
}
