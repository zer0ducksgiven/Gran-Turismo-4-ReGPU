/* Overflow storage for races with more than six cars (src/game/include/grid_ext.h). */
#include "../include/campaign.h"
#include "../include/grid_ext.h"

extern int gt4_grid_cars_host(void); /* src/hal/game.cpp: gt4.ini grid_cars / GT4_GRID_CARS */
extern int gt4_lap_percent_host(void); /* src/hal/game.cpp: gt4.ini lap_multiplier / GT4_LAP_MULTIPLIER */
extern int gt4_car_room(int menu); /* src/hal/mod_cars.cpp: the place a car's model gets, the biggest installed one's size */
extern unsigned gt4_guest_ram_top(void); /* src/hal/memory.cpp */
extern void gt4_dbg(const char *, ...);

static int n_cars;
/* The menus or an event begin (func_0044CA98, before its pools are made): the other player of a co-op session, who may
   have come or gone since, has a seat */
void gt4_grid_refresh(void)
{
    n_cars = 0;
}
/* Every car of a race gets a place for a model as large as the largest installed (func_003ED948), all in one block of the game's
   memory, which ends below 256 MB. GT4's own cars leave room for 128; a mod's of 2 MB would ask for more than there is and the
   race would not load. Past 64 cars the grid is what fits: a race takes nine places and a half more than its cars, 1 MB more a car,
   and 28 MB (CarFileMost, src/hal/mod_cars.cpp, which has the mods' cars small enough for 64). */
static int fits(int n)
{
    const int room = gt4_car_room(0) >> 10, ram = (int)(gt4_guest_ram_top() >> 10); /* KB */
    const int most = n > 64 ? (ram - (28 << 10) - room * 19 / 2) / (room + 1024) : n;
    if (most >= n)
        return n;
    gt4_dbg("grid: %d cars and not %d: a mod's car needs %d KB a place", most > 64 ? most : 64, n, gt4_car_room(0) >> 10);
    return most > 64 ? most : 64;
}

static int g_run_grid; /* a challenge run's race may have more than the option says, 16 at most: memory for as many is always there */
void gt4_grid_run(int cars) { g_run_grid = cars; }
int gt4_grid_cars(void)
{
    int n = n_cars;
    if (!n) {
        n = gt4_grid_cars_host();
        if (n < GT4_GRID_GAME)
            n = GT4_GRID_GAME;
        if (n > GT4_GRID_MAX)
            n = GT4_GRID_MAX;
        n = fits(n); /* (the mods' cars are read by now; asked many times a step, so once) */
        n_cars = n;
        static int told = GT4_GRID_GAME;
        if (n != told && (told = n))
            gt4_dbg("grid: races hold up to %d cars", n);
    }
    return n > g_run_grid ? n : g_run_grid;
}

extern int gt4_grid_own_host(void); /* src/hal/game.cpp */
/* ... without the seats kept for other players (co-op); never more than there is memory for */
int gt4_grid_own(void)
{
    const int most = gt4_grid_cars();
    int n = gt4_grid_own_host();
    if (n < GT4_GRID_GAME)
        n = GT4_GRID_GAME;
    if (n < g_run_grid)
        n = g_run_grid;
    return n < most ? n : most;
}

static int starts(const char *s, const char *with)
{
    while (*with)
        if (*s++ != *with++)
            return 0;
    return 1;
}

extern int gt4_test_laps_host(void);
int gt4_career_laps(int laps, const char *label)
{
    int percent = gt4_lap_percent_host(), n = gt4_test_laps_host();
    if (n > 0 && laps > 0) return n; /* test runs */
    if (laps <= 0 || percent <= 100 || !label || !label[0] || !label[1] || gt4_campaign_laps_set(label))
        return laps;
    if (label[2] == 'l' || starts(label, "en_") || starts(label, "mt") || starts(label, "sample_") || starts(label, "preview_"))
        return laps; /* a licence or mission, an endurance race, a machine test, Arcade's and the preview's rows */
    n = (laps * percent + 50) / 100; /* to the nearest lap, a half up */
    return n < GT4_LAPS_MAX ? n : GT4_LAPS_MAX;
}

int gt4_champ_slots = GT4_GRID_GAME;

/* One overflow block per distinct array (by its offset in the owning object). The biggest per-car
   strides are the conductor's entrants (0x10A0) and car data (0x1100). */
#define REGIONS 64
#define POOL (12u << 20)
static struct { unsigned off, size; unsigned char *p; } g_reg[REGIONS];
static int g_nreg;
static unsigned char g_pool[POOL] __attribute__((aligned(64)));
static unsigned g_used;
/* the regions by offset, open addressing (index + 1, 0 empty): with 64 cars the collision pass alone
   asks for a slot tens of thousands of times a frame, and a walk of the list was 13% of the game thread */
#define HASH 256
static unsigned char g_hash[HASH];

static int g_regLock;
static unsigned char *region_add(unsigned off, unsigned size);
static unsigned char *region(unsigned off, unsigned size)
{
    unsigned h = (off * 2654435761u) >> 24;
    unsigned char *p;
    int k;
    for (; (k = __atomic_load_n(&g_hash[h], __ATOMIC_ACQUIRE)) != 0; h = (h + 1) & (HASH - 1))
        if (g_reg[k - 1].off == off)
            return g_reg[k - 1].p;
    /* an array's first use: one thread at a time (car_pool.cpp's helpers ask too) */
    while (__atomic_exchange_n(&g_regLock, 1, __ATOMIC_ACQUIRE))
        ;
    p = region_add(off, size);
    __atomic_store_n(&g_regLock, 0, __ATOMIC_RELEASE);
    return p;
}
static unsigned char *region_add(unsigned off, unsigned size)
{
    unsigned h = (off * 2654435761u) >> 24;
    int k;
    for (; (k = g_hash[h]) != 0; h = (h + 1) & (HASH - 1))
        if (g_reg[k - 1].off == off)
            return g_reg[k - 1].p;
    if (g_nreg == REGIONS || g_used + size > POOL) {
        gt4_dbg("grid: out of overflow storage (array +0x%X, %u bytes)", off, size);
        return 0;
    }
    g_reg[g_nreg].off = off;
    g_reg[g_nreg].size = size;
    g_reg[g_nreg].p = g_pool + g_used;
    g_used += (size + 63) & ~63u;
    __atomic_store_n(&g_hash[h], (unsigned char)(g_nreg + 1), __ATOMIC_RELEASE);
    return g_reg[g_nreg++].p;
}

void *gt4_grid_slot(void *base, unsigned off, unsigned stride, int i)
{
    unsigned char *r;
    if (i < GT4_GRID_GAME || !gt4_grid_on()) /* off: the game's own address for any index */
        return (unsigned char *)base + off + (unsigned)i * stride;
    if (i >= GT4_GRID_MAX) {
        gt4_dbg("grid: car %d past the grid's %d (array +0x%X)", i, GT4_GRID_MAX, off);
        i = GT4_GRID_MAX - 1;
    }
    r = region(off, stride * (GT4_GRID_MAX - GT4_GRID_GAME));
    return r ? r + (unsigned)(i - GT4_GRID_GAME) * stride : (unsigned char *)base + off; /* out of room: slot 0 */
}

void *gt4_grid_pair(void *base, unsigned off, unsigned elem, int a, int b)
{
    unsigned char *r;
    if (!gt4_grid_on())
        return (unsigned char *)base + off + ((unsigned)a * GT4_GRID_GAME + (unsigned)b) * elem;
    r = region(0x80000000u | off, elem * GT4_GRID_MAX * GT4_GRID_MAX);
    return r ? r + ((unsigned)a * GT4_GRID_MAX + (unsigned)b) * elem : (unsigned char *)base + off;
}

static unsigned g_diff_next;

void gt4_grid_reset(void)
{
    __builtin_memset(g_pool, 0, g_used);
    g_diff_next = 0;
}

unsigned *gt4_grid_gate_time(void *conductor, int gate, int pos)
{
    unsigned char *r;
    if (!gt4_grid_on())
        return (unsigned *)((unsigned char *)conductor + 0xCDEC) + gate * GT4_GRID_GAME + pos;
    if ((unsigned)gate >= 64u) gate = 63;
    if ((unsigned)pos >= GT4_GRID_MAX) pos = GT4_GRID_MAX - 1;
    r = region(0x40000000u | 0xCDECu, 64u * GT4_GRID_MAX * 4u);
    return r ? (unsigned *)r + (unsigned)gate * GT4_GRID_MAX + (unsigned)pos
             : (unsigned *)((unsigned char *)conductor + 0xCDEC);
}

unsigned char *gt4_grid_gate_car(void *conductor, int gate, int pos)
{
    unsigned char *r;
    if (!gt4_grid_on())
        return (unsigned char *)conductor + 0xD48C + gate * GT4_GRID_GAME + pos;
    if ((unsigned)gate >= 64u) gate = 63;
    if ((unsigned)pos >= GT4_GRID_MAX) pos = GT4_GRID_MAX - 1;
    r = region(0x40000000u | 0xD48Cu, 64u * GT4_GRID_MAX);
    return r ? r + (unsigned)gate * GT4_GRID_MAX + (unsigned)pos
             : (unsigned char *)conductor + 0xD48C;
}

typedef struct { short delta, index; int (*fn)(void *); } Gt4GridVEnt;
extern void *func_0034C190(void *conductor, int car);
extern void RaceDisplayTimeDiffEvent__structor_0(void *org, int car, int diff);

static int grid_num_splits(unsigned char *p)
{
    Gt4GridVEnt *e = (Gt4GridVEnt *)(*(char **)(p + 0x10140) + 0x150);
    return e->fn(p + e->delta);
}

void gt4_grid_report_time_diff(void *conductor)
{
    unsigned char *p = (unsigned char *)conductor;
    void *org = *(void **)conductor;
    int k;
    for (k = 0; k < grid_num_splits(p); k++) {
        int g, f, s2;
        if (k >= 64)
            continue;
        g = p[0xD44C + k]; /* unsigned char G[k] */
        f = p[0xD40C + k]; /* unsigned char F[k] */
        if (f > GT4_GRID_MAX)
            f = GT4_GRID_MAX;
        if (g == f)
            continue;
        for (s2 = g; s2 < f; s2++) {
            int car_idx = *gt4_grid_gate_car(conductor, k, s2);
            if (s2 == 0)
                continue;
            {
                unsigned t = *gt4_grid_gate_time(conductor, k, s2);
                unsigned t0 = *gt4_grid_gate_time(conductor, k, 0);
                unsigned char *car = (unsigned char *)func_0034C190(conductor, car_idx);
                int rank = car ? car[0x5B3] : 0; /* unsigned char: 1..128 */
                if (!(s2 + 1 < rank))
                    RaceDisplayTimeDiffEvent__structor_0(org, car_idx, (int)(t - t0));
                if (s2 == 1 && rank == 2) {
                    int leader_idx = *gt4_grid_gate_car(conductor, k, 0);
                    RaceDisplayTimeDiffEvent__structor_0(org, leader_idx, (int)(t0 - t));
                }
            }
        }
        p[0xD44C + k] = (unsigned char)f;
    }
}

static int grid_gate_gap(void *conductor, int gate, int car_a, int car_b, int *out_diff)
{
    unsigned char *p = (unsigned char *)conductor;
    unsigned t_a = 0x157529FFu, t_b = 0x157529FFu;
    int f, i;
    if ((unsigned)gate >= 64u)
        return 0;
    f = p[0xD40C + gate];
    if (f > GT4_GRID_MAX)
        f = GT4_GRID_MAX;
    for (i = 0; i < f; i++) {
        int c = *gt4_grid_gate_car(conductor, gate, i);
        if (c == car_a)
            t_a = *gt4_grid_gate_time(conductor, gate, i);
        else if (c == car_b)
            t_b = *gt4_grid_gate_time(conductor, gate, i);
    }
    if (t_a == 0x157529FFu || t_b == 0x157529FFu)
        return 0;
    *out_diff = (int)(t_a - t_b);
    return 1;
}

int gt4_grid_car_closing(void *conductor, int car_a, int car_b)
{
    unsigned char *p = (unsigned char *)conductor;
    unsigned char *ca = (unsigned char *)func_0034C190(conductor, car_a);
    unsigned char *s0;
    int num_splits, g1, g2, d1, d2;
    if (!ca)
        return 0;
    s0 = ca + 0x104;
    if (*(short *)(s0 + 0x4AC) == 0)
        return 0;
    if ((*(unsigned *)(s0 + 0x4AC) & 0x00FFFFFFu) == 1u)
        return 0;
    num_splits = grid_num_splits(p);
    if (num_splits <= 0)
        return 0;
    g1 = (int)s0[0x4AE] - 1;
    if (g1 < 0)
        g1 = num_splits - 1;
    if (!grid_gate_gap(conductor, g1, car_a, car_b, &d1) || d1 <= 0)
        return 0;
    g2 = g1 - 1;
    if (g2 < 0)
        g2 = num_splits - 1;
    if (!grid_gate_gap(conductor, g2, car_a, car_b, &d2))
        return 0;
    return d2 > 0 && d1 < d2 ? 1 : 0;
}

#define GT4_DIFF_RING 512u
typedef struct { int car, kind, value; } Gt4DiffSlot;

unsigned gt4_grid_diff_encode(int car, int kind, int value)
{
    Gt4DiffSlot *ring = (Gt4DiffSlot *)region(0x40000000u | 0x3A3520u, GT4_DIFF_RING * sizeof(Gt4DiffSlot));
    unsigned slot = g_diff_next++ & (GT4_DIFF_RING - 1u);
    if (ring) {
        ring[slot].car = car;
        ring[slot].kind = kind;
        ring[slot].value = value;
    }
    return slot;
}

void gt4_grid_diff_decode(unsigned word, int *car, int *kind, int *value)
{
    Gt4DiffSlot *ring = (Gt4DiffSlot *)region(0x40000000u | 0x3A3520u, GT4_DIFF_RING * sizeof(Gt4DiffSlot));
    unsigned slot = word & (GT4_DIFF_RING - 1u);
    if (ring) {
        *car = ring[slot].car;
        *kind = ring[slot].kind;
        *value = ring[slot].value;
    } else {
        *car = 0;
        *kind = 0;
        *value = 0;
    }
}

void gt4_grid_snapshot_buf(void **ptr, unsigned *size)
{
    if (ptr) *ptr = g_pool;
    if (size) *size = g_used;
}

int gt4_grid_hide(void *conductor)
{
    int *count = (int *)((unsigned char *)conductor + 0xF8A0);
    int n = *count;
    if (gt4_grid_on() && n > GT4_GRID_GAME)
        *count = GT4_GRID_GAME;
    return n;
}

void gt4_grid_show(void *conductor, int count)
{
    *(int *)((unsigned char *)conductor + 0xF8A0) = count;
}

/* A window has one camera at work, so a few are kept, the oldest given up for a new one */
static struct { void *camera; unsigned char car[GT4_GRID_MAX]; } g_view[16];
static unsigned char *view_of(void *camera, int make)
{
    static unsigned next;
    for (int i = 0; i < 16; i++)
        if (g_view[i].camera == camera)
            return g_view[i].car;
    if (!make)
        return 0;
    unsigned i = next++ % 16;
    __builtin_memset(&g_view[i], 0, sizeof g_view[i]);
    g_view[i].camera = camera;
    return g_view[i].car;
}

unsigned char *gt4_grid_in_view(void *camera, int car)
{
    if (car < GT4_GRID_GAME)
        return (unsigned char *)camera + 0x164 + car;
    return &view_of(camera, 1)[car < GT4_GRID_MAX ? car : GT4_GRID_MAX - 1];
}

void gt4_grid_view_clear(void *camera)
{
    unsigned char *car = view_of(camera, 0);
    if (car)
        __builtin_memset(car, 0, GT4_GRID_MAX);
}

#define D_00621D28 ((char *)0x00621D28) /* guest RAM is mapped at its PS2 addresses */
char *gt4_grid_planes(void)
{
    static float planes[GT4_GRID_MAX * 5 * 4] __attribute__((aligned(16)));
    return gt4_grid_on() ? (char *)planes : D_00621D28;
}

static unsigned char *g_conductor;
void gt4_grid_set_conductor(void *conductor)
{
    g_conductor = (unsigned char *)conductor;
}

void *gt4_grid_item(void *p)
{
    unsigned char *items, *q = (unsigned char *)p;
    unsigned d;
    if (!g_conductor || !gt4_grid_on())
        return p;
    items = g_conductor + 0xDA78;
    if (q < items + GT4_GRID_GAME * 0x4F0u || q >= items + GT4_GRID_MAX * 0x4F0u)
        return p;
    d = (unsigned)(q - items);
    return (unsigned char *)gt4_grid_slot(g_conductor, 0xDA78, 0x4F0, (int)(d / 0x4F0u)) + d % 0x4F0u;
}

/* The extra car icon slots' buffers (race CarIconMaker__render): game heap, aligned like the race's
   own (func_00393700). Here rather than in the override, which keeps the game's allocator
   prototypes as the imported code has them. */
extern int func_00575E60(int align, int size);
extern void func_00575DA0(int p);
int gt4_icon_buffer_alloc(int size) { return func_00575E60(0x40, size); }
void gt4_icon_buffer_free(int p) { func_00575DA0(p); }

/* The race event pages' entry list (src/hal/grid_list.c): every car's name, colour chip record and
   time as the runner fills its six-row tables, by the same index (grid slot or rank) past the sixth. */
extern char *func_00445450(char *entry);
extern int func_00445AE8(char *entry, char *out16);
static char g_noteName[GT4_GRID_MAX][0x80];
static int g_noteChip[GT4_GRID_MAX][4];
static int g_noteTime[GT4_GRID_MAX];

void gt4_grid_note(int k, char *entry)
{
    const char *s;
    int i;
    if (k < 0 || k >= GT4_GRID_MAX || !entry)
        return;
    s = func_00445450(entry);
    for (i = 0; i < 0x7F && s && s[i]; i++)
        g_noteName[k][i] = s[i];
    g_noteName[k][i] = 0;
    func_00445AE8(entry, (char *)g_noteChip[k]);
}
void gt4_grid_note_time(int k, int t)
{
    if (k >= 0 && k < GT4_GRID_MAX)
        g_noteTime[k] = t;
}
const char *gt4_grid_note_name(int k) { return k >= 0 && k < GT4_GRID_MAX ? g_noteName[k] : ""; }
const int *gt4_grid_note_chip(int k) { return g_noteChip[k >= 0 && k < GT4_GRID_MAX ? k : 0]; }
int gt4_grid_note_time_of(int k) { return k >= 0 && k < GT4_GRID_MAX ? g_noteTime[k] : 0; }
/* power, weight and tyre type (the Arcade page's PS / KG / Tire columns: MQuickWork +0x364 / +0x37C /
   +0x394); -1 leaves a value as it was */
static int g_noteStat[GT4_GRID_MAX][3];
void gt4_grid_note_stats(int k, int power, int weight, int tire)
{
    if (k < 0 || k >= GT4_GRID_MAX) return;
    if (power != -1) g_noteStat[k][0] = power;
    if (weight != -1) g_noteStat[k][1] = weight;
    if (tire != -1) g_noteStat[k][2] = tire;
}
int gt4_grid_note_stat(int k, int which) { return k >= 0 && k < GT4_GRID_MAX && which >= 0 && which < 3 ? g_noteStat[k][which] : 0; }
extern char D_006187A8[];
/* MQuickWork's backing object (the race runner's info: car count +0x478, player's slot +0x4A0) or 0 */
char *gt4_quick_work(void) { return *(char **)D_006187A8; }
