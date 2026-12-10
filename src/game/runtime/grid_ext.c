/* Overflow storage for races with more than six cars (src/game/include/grid_ext.h). */
#include "../include/grid_ext.h"

extern int gt4_grid_cars_host(void); /* src/hal/game.cpp: gt4.ini grid_cars / GT4_GRID_CARS */
extern void gt4_dbg(const char *, ...);

int gt4_grid_cars(void)
{
    static int n = 0;
    if (!n) {
        n = gt4_grid_cars_host();
        if (n < GT4_GRID_GAME)
            n = GT4_GRID_GAME;
        if (n > GT4_GRID_MAX)
            n = GT4_GRID_MAX;
        if (n > GT4_GRID_GAME)
            gt4_dbg("grid: races hold up to %d cars", n);
    }
    return n;
}

int gt4_champ_slots = GT4_GRID_GAME;

/* One overflow block per distinct array (by its offset in the owning object). The biggest per-car
   strides are the conductor's entrants (0x10A0) and car data (0x1100). */
#define REGIONS 48
#define POOL (6u << 20)
static struct { unsigned off, size; unsigned char *p; } g_reg[REGIONS];
static int g_nreg;
static unsigned char g_pool[POOL] __attribute__((aligned(64)));
static unsigned g_used;

static unsigned char *region(unsigned off, unsigned size)
{
    int i;
    for (i = 0; i < g_nreg; i++)
        if (g_reg[i].off == off)
            return g_reg[i].p;
    if (g_nreg == REGIONS || g_used + size > POOL) {
        gt4_dbg("grid: out of overflow storage (array +0x%X, %u bytes)", off, size);
        return 0;
    }
    g_reg[g_nreg].off = off;
    g_reg[g_nreg].size = size;
    g_reg[g_nreg].p = g_pool + g_used;
    g_used += (size + 63) & ~63u;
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

void gt4_grid_reset(void)
{
    __builtin_memset(g_pool, 0, g_used);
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
