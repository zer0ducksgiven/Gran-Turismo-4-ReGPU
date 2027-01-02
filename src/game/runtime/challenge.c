/* The challenge run (src/hal/challenge.cpp): the player's career out of the game's memory and back.
 *
 * A career is the block at game+0x348 (credits, garage, records, licences, calendar, diary) and 0x144 bytes of the block at
 * game+0x3A368. They are packed and unpacked with the game's own code for its save file (func_0043AAF0, func_0043ABA0 call
 * the same for the whole of it). The credits and the garage file's last check word are not in them: the game keeps both in
 * that file's head (func_001CE9D0), so they go along here. The options between them stay as they are, so a run is played with the player's. */
typedef int s32;

extern char *g_run_game __asm__("_D_00622F4C");
extern s32 g_run_valid __asm__("_D_00618A00");          /* MMemoryCardManager's ExistValidGameData */
char *run_pack(void *career, char *to) __asm__("_func_0043B168");
char *run_unpack(void *career, char *from) __asm__("_func_0043B380");
char *run_pack_last(void *block, char *to) __asm__("_func_00430030");
void run_unpack_last(void *block, char *from) __asm__("_func_00430120");
char *run_pack_options(void *options, char *to) __asm__("_func_004374A8");
char *run_unpack_options(void *options, char *from) __asm__("_func_00437608");
void run_apply_options(s32 *options) __asm__("_func_004365B8");
void *memcpy(void *, const void *, unsigned int);
extern void gt4_dbg(const char *, ...);

#define CAREER 0x348
#define GARAGE (CAREER + 0xB8E8)
#define DIARY (CAREER + 0x220 + 8) /* its ring: next, first, count; loading adds to what is there (func_0042F658) */
#define CREDITS 0x81E8   /* 8 bytes, scrambled */
#define CHECK 0x81F0
#define KEY 0x81CC
#define SAVES 0x81E0
#define OPTIONS 0x38CB0
#define LAST 0x3A368
#define ROOM 0x60000

static char g_new[ROOM] __attribute__((aligned(16)));   /* as the game makes one, before any save is loaded */
static char g_own[ROOM] __attribute__((aligned(16)));   /* the player's */
static char g_work[ROOM] __attribute__((aligned(16)));  /* (unpacking may write in what it reads) */
static char g_options[0x4000] __attribute__((aligned(16)));
static s32 g_new_size, g_own_size, g_own_valid;

static s32 pack(char *to)
{
    char *end = run_pack(g_run_game + CAREER, to);
    end = run_pack_last(g_run_game + LAST, end);
    memcpy(end, g_run_game + GARAGE + CREDITS, CHECK + 4 - CREDITS);
    return (s32)(end - to) + CHECK + 4 - CREDITS;
}
static void unpack(const char *from, s32 size)
{
    s32 *diary = (s32 *)(g_run_game + DIARY);
    memcpy(g_work, from, size);
    diary[0] = diary[1] = diary[2] = 0;
    run_unpack_last(g_run_game + LAST, run_unpack(g_run_game + CAREER, g_work));
    memcpy(g_run_game + GARAGE + CREDITS, from + size - (CHECK + 4 - CREDITS), CHECK + 4 - CREDITS);
}

/* A page is about to start: the first one of all comes before the player's save is loaded. */
void gt4_run_first_page(void)
{
    if (g_new_size || !g_run_game) return;
    g_new_size = pack(g_new);
    if (g_new_size <= 0 || g_new_size > ROOM) gt4_dbg("run: a new career takes %d bytes", g_new_size), g_new_size = -1;
}

int gt4_run_career(int in)
{
    if (!g_run_game) return 0;
    if (in == 2) { /* another new one, the player's still aside */
        /* its garage file's key, saves and check word stay, or that would be another card's (func_001CBA80) */
        char *file = g_run_game + GARAGE;
        s32 key = *(s32 *)(file + KEY), saves = *(s32 *)(file + SAVES), check = *(s32 *)(file + CHECK);
        unpack(g_new, g_new_size);
        *(s32 *)(file + KEY) = key, *(s32 *)(file + SAVES) = saves, *(s32 *)(file + CHECK) = check;
        return 1;
    }
    if (in) {
        if (g_new_size <= 0) return 0;
        g_own_size = pack(g_own);
        if (g_own_size <= 0 || g_own_size > ROOM) return 0;
        g_own_valid = g_run_valid;
        run_pack_options(g_run_game + OPTIONS, g_options);
        unpack(g_new, g_new_size);
        g_run_valid = 0;
        gt4_dbg("run: careers of %d and %d bytes", g_own_size, g_new_size);
    } else {
        unpack(g_own, g_own_size);
        g_run_valid = g_own_valid;
    }
    return 1;
}

/* A run's save has the options too: the ones before it was loaded stay. */
void gt4_run_options(void)
{
    static char copy[sizeof g_options] __attribute__((aligned(16)));
    memcpy(copy, g_options, sizeof copy);
    run_unpack_options(g_run_game + OPTIONS, copy);
    run_apply_options((s32 *)(g_run_game + OPTIONS));
}

/* ---- The twists of a run's race (include/run_rules.h) that are the race's own matter. A replay of it is given the same.
 * Asked for by DynamicsConductor__initialize and, once a frame, by func_0034DB30. */
#include "../include/run_rules.h"
typedef unsigned char u8;
#define U8(p, o) (*(u8 *)((char *)(p) + (o)))
#define U16(p, o) (*(unsigned short *)((char *)(p) + (o)))
#define F(p, o) (*(float *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))
extern int gt4_run_rule(void); /* src/hal/run_play.cpp */
extern int gt4_run_wear(void);
extern char *func_0034C190(void *conductor, int i);
extern u8 *func_00359510(void *data);
extern s32 TireWearParameters__isWearAvailable(void *);
static int g_rule_steps; /* of this race, since it was set up */

/* the seconds the player is held when the others go (GT4's own, of the driving missions; its wait on the screen too) */
int gt4_run_delay(void)
{
    g_rule_steps = 0;
    return gt4_run_rule() == RUN_RULE_HEAD_START ? 4 : 0;
}
/* the player's setup sheet (car_aids.c has its bytes) */
void gt4_run_sheet(char *spec)
{
    int i;
    if (gt4_run_rule() == RUN_RULE_NO_AIDS)
        for (i = 0x15E; i <= 0x162; i++) U8(spec, i) = 0;
}
/* and the numbers made from it: +0x20 is the weight, in kg */
void gt4_run_numbers(char *numbers)
{
    if (gt4_run_rule() != RUN_RULE_BALLAST) return;
    gt4_dbg("run: ballast, %d kg and a tenth more", U16(numbers, 0x20));
    U16(numbers, 0x20) = (unsigned short)(U16(numbers, 0x20) * 11 / 10);
}
void gt4_run_step(char *conductor)
{
    const int rule = gt4_run_rule();
    char *car, *data, *wear = conductor + 4;
    int i;
    if (!rule) return;
    car = func_0034C190(conductor, 0), data = P(car, 0x10);
    if (rule == RUN_RULE_MANUAL && U8(car, 0x544) == 0 && U8(data, 0x234) != 7 && (U8(data, 0x32) < 2 || U8(data, 0x32) > 4))
        U8(car, 0x546) = 4; /* (not for a CVT, a hybrid or an electric car) */
    if ((rule == RUN_RULE_FAST_WEAR || rule == RUN_RULE_WORN_TYRES) && g_rule_steps % 7200 == 7199)
        gt4_dbg("run: tyres, %.0f %.0f %.0f %.0f, grip %.3f", F(car, 0x210), F(car, 0x2FC), F(car, 0x3E8), F(car, 0x4D4), F(car, 0x1B4));
    if (g_rule_steps++ || !TireWearParameters__isWearAvailable(wear)) return;
    /* A tyre's wear against its grip (func_00356EF0): three pairs of how much is gone and what that costs, from +8. Here the
     * tyres of everyone go within the race, from warm (0; GT4's are cold below it, and it starts them at -10000), or the
     * player's begin a good way down */
    gt4_dbg("run: tyres, wear %.3f %.3f %.3f costs %.3f %.3f %.3f", F(wear, 8), F(wear, 0x10), F(wear, 0x18), F(wear, 0xC), F(wear, 0x14), F(wear, 0x1C));
    if (rule == RUN_RULE_FAST_WEAR)
    {
        const float all = (float)gt4_run_wear();
        int n;
        F(wear, 8) = all * 0.35f, F(wear, 0x10) = all * 0.6f, F(wear, 0x18) = all * 3.0f;
        for (n = 0; n < *(int *)(conductor + 0xF8A0); n++) {
            char *c = func_0034C190(conductor, n);
            const int wheels = U8(func_00359510(P(c, 0x10)), 1);
            for (i = 0; i < wheels; i++) F(c, 0x164 + i * 0xEC + 0xAC) = 0.0f;
        }
    }
    if (rule == RUN_RULE_WORN_TYRES) {
        const int wheels = U8(func_00359510(data), 1);
        for (i = 0; i < wheels; i++) F(car, 0x164 + i * 0xEC + 0xAC) = F(wear, 0x10) + (F(wear, 0x18) - F(wear, 0x10)) * 0.23f; /* (a cold new tyre already costs what the second pair does) */
    }
}
