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
