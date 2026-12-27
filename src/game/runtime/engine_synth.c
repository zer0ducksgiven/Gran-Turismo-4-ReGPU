/* The simulated engine (gt4.ini engine_synth; src/hal/engine_synth.cpp): which hardware voices the player's engine is on, and
 * what the engine is doing, once a frame. Nothing of the game's is written: GT4 plays its engine as ever, and the mixer
 * swaps the sound of those voices for the simulated one, at their level. */
typedef unsigned char u8;
typedef unsigned short u16;
#define F(p, o) (*(const float *)((const u8 *)(p) + (o)))

extern int gt4_engine_on(void);
extern int gt4_engine_any_driver(void);
extern int gt4_engine_for(const char *car);
extern void gt4_engine_set(unsigned voices0, unsigned voices1, const float *v);
extern const char *func_00443E60(void *database, long long id); /* a car's label */
extern char D_006235A8[];

static char *g_engine_car; /* whose sound is being worked out (func_003B6B78, then func_00392640) */
void gt4_engine_car(char *car) { g_engine_car = car; }

/* a pool entry's voices: two, for the change from one loop to the next. A voice is SDDRV's record of a hardware one (+0x18:
 * its number, 0 to 47; +0x10: the entry it plays for) */
static void voices(char *entry, unsigned *mask)
{
    int i;
    for (i = 0; entry && i < 2; i++) {
        char *voice = *(char **)(entry + i * 0x18);
        const int n = voice ? *(const short *)(voice + 0x18) : -1;
        if (n >= 0 && n < 48 && *(char **)(voice + 0x10) == entry)
            mask[n / 24] |= 1u << (n % 24);
    }
}

void gt4_engine_voices(char *first, char *second, char *exhaust)
{
    static long long last = -1;
    static int engine;
    char *car = g_engine_car, *source;
    const u8 *data;
    unsigned mask[2] = { 0, 0 };
    long long id;
    float v[6];
    g_engine_car = 0;
    if (!car || !gt4_engine_on() || !(source = *(char **)(car + 0x2894)))
        return;
    if (gt4_engine_any_driver() ? *(const u8 *)(source + 0x544) != 0 : *(const u8 *)(source + 0x56A) != 0)
        return; /* (not the player's) */
    id = *(const long long *)(car + 0x20); /* (its set-up in use, which starts with its row) */
    if (id != last)
        last = id, engine = gt4_engine_for(func_00443E60(D_006235A8, id));
    if (!engine)
        return;
    voices(first, mask), voices(second, mask), voices(exhaust, mask);
    data = *(const u8 **)(source + 0x10);
    v[0] = F(source, 0x738), v[1] = F(source, 0x598), v[2] = (float)*(const u8 *)(source + 0x624), v[3] = (float)engine;
    v[4] = (float)*(const u16 *)(data + 0x202), v[5] = (float)*(const u16 *)(data + 0x200);
    gt4_engine_set(mask[0], mask[1], v);
}
