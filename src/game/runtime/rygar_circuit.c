/* Rygar Edition's Circuit Experience in the race (src/hal/rygar/circuit.cpp, docs/RYGAR-EDITION-PLAN.md 5.9): a course's
 * sections are its parts with their own start, goal and grid, as GT4's licence tests use. A trial's sector is one more. */
#include "../include/rygar.h"

extern void func_003BAD50(void *objects); /* readies a course's movable objects as it has loaded */
extern void *func_00575E60(int align, int size); /* memalign */
extern void func_00575DA0(void *); /* the game heap's free (the one of that name here is the host's) */

typedef struct {
    float start, goal;
    unsigned short a, cars, stands, stops;
    int more[2];
    float (*grid)[4]; /* x, y, z, heading */
    void *stand;
} Section;

typedef struct {
    int pad;
    char *data;
    char more[0xA8];
    int section;
} RaceCourse;

#define AT(type, base, offset) (*(type *)((char *)(base) + (offset)))
#define SECTIONS 64
#define BODY 0x104

static Section g_sections[SECTIONS];
static float g_grid[1][4];
static int g_stands[8][8]; /* the pieces of its START and FINISH */
static void *g_objects; /* the course's objects with those: where the graphics hardware reads, in the game's own memory */

void gt4_rygar_ce_course_over(void)
{
    if (g_objects)
        func_00575DA0(g_objects);
    g_objects = 0;
}

/* The sector's START and FINISH; most courses have not got the models, which then come from others */
static void Gates(char *course, Section *sector)
{
    void *own = AT(void *, course, 0xBC);
    int count, size;
    if (!own)
        return;
    size = gt4_rygar_ce_gates(own, g_stands, 8, &count);
    if (size) {
        gt4_rygar_ce_course_over();
        g_objects = func_00575E60(0x80, size);
        if (!g_objects)
            return;
        gt4_rygar_ce_objects(g_objects);
        func_003BAD50(g_objects);
        AT(void *, course, 0xBC) = g_objects;
    }
    sector->stands = count;
    sector->stand = g_stands;
}

void gt4_rygar_ce_course(void *race_course)
{
    RaceCourse *course = race_course;
    char *runway = course->data ? AT(char *, course->data, 0xDC) : 0;
    float ends[2], grid[4];
    int i, own, kind;
    if (!runway)
        return;
    own = AT(unsigned short, runway, 0x54);
    kind = gt4_rygar_ce_section(AT(float, runway, 0x14), own, ends, grid);
    if (kind != 1 || own >= SECTIONS)
        return;
    for (i = 0; i < own; i++)
        g_sections[i] = AT(Section *, runway, 0x9C)[i];
    __builtin_memset(&g_sections[own], 0, sizeof g_sections[own]);
    g_sections[own].start = ends[0];
    g_sections[own].goal = ends[1];
    g_sections[own].cars = 1;
    __builtin_memcpy(g_grid[0], grid, sizeof grid);
    g_sections[own].grid = g_grid;
    g_sections[own].stand = g_grid;
    Gates(course->data, &g_sections[own]);
    AT(Section *, runway, 0x9C) = g_sections;
    AT(unsigned short, runway, 0x54) = own + 1;
    course->section = own;
}

/* ---- a trial started again by holding a button, as the pause menu's RETRY does it (RacePS2Base__play runs again on 5) */
extern char *D_00622F4C;
extern char *func_0034C190(void *conductor, int i);
extern void RaceBase__terminate(void *race, int how, float, float);
extern void *func_004A5B70(int); /* room in the frame's list, 16 bytes each */
extern void func_0049FD50(int n, void *points, void *, void *colours, int, int); /* a strip of triangles */
extern void func_004A1638(int);
extern void func_004A2808(int, float);
#define STEPS 30 /* of 1/60 s */
static int g_hold; /* steps held; -1: until it is let go */

void gt4_rygar_ce_frame(void *race)
{
    char *conductor = AT(char *, race, 0x70), *car;
    int driven;
    if (!gt4_rygar_ce_kind(D_00622F4C + 0x44) || AT(int, race, 0xCC8) != 0) {
        g_hold = 0;
        return;
    }
    driven = !AT(int, race, 0xCD0) && !AT(int, race, 0xD48)
                 && AT(float, AT(char *, race, 0x6C), 0xD4) < 0.0f && conductor && (car = func_0034C190(conductor, 0)) && !AT(unsigned char, car, BODY + 0x4B2);
    if (!gt4_rygar_ce_restart())
        g_hold = 0;
    else if (!driven)
        g_hold = -1;
    else if (g_hold >= 0 && ++g_hold >= STEPS) {
        g_hold = -1;
        RaceBase__terminate(race, 5, 0.0f, 0.0f);
    }
}

/* An arrow that goes round a ring as the button is held */
static void Strip(int n, const float (*at)[2], unsigned colour)
{
    float *point = func_004A5B70(n);
    unsigned *colours = func_004A5B70((n + 3) / 4);
    int i;
    for (i = 0; i < n; i++) {
        point[i * 3] = at[i][0], point[i * 3 + 1] = at[i][1], point[i * 3 + 2] = 0.0f;
        colours[i] = colour;
    }
    func_0049FD50(n, point, 0, colours, 0, 0);
}
static void Arc(float x, float y, float in, float out, int from, int to, unsigned colour) /* of 48 parts, from the top, to the right */
{
    float at[18][2];
    while (from < to) {
        const int n = to - from < 8 ? to - from : 8;
        int i;
        for (i = 0; i <= n; i++) {
            const float a = (from + i) * (6.2831853f / 48.0f), s = __builtin_sinf(a), c = -__builtin_cosf(a);
            at[2 * i][0] = x + s * in, at[2 * i][1] = y + c * in, at[2 * i + 1][0] = x + s * out, at[2 * i + 1][1] = y + c * out;
        }
        Strip(2 * n + 2, at, colour);
        from += n;
    }
}
void gt4_rygar_ce_ring(void)
{
    const float x = 320.0f, y = 170.0f;
    const int n = g_hold * 48 / STEPS;
    float head[3][2], a, s, c;
    if (n < 6) /* a tap shows nothing */
        return;
    a = n * (6.2831853f / 48.0f), s = __builtin_sinf(a), c = -__builtin_cosf(a);
    head[0][0] = x + s * 19.0f, head[0][1] = y + c * 19.0f, head[1][0] = x + s * 37.0f, head[1][1] = y + c * 37.0f;
    head[2][0] = x + s * 28.0f - c * 12.0f, head[2][1] = y + c * 28.0f + s * 12.0f;
    func_004A1638(6);
    func_004A2808(0x44, 1.0f);
    Arc(x, y, 22.0f, 34.0f, 0, 48, 0x50000000);
    Arc(x, y, 25.0f, 31.0f, 0, n, 0x8000A8FF);
    Strip(3, head, 0x8000A8FF);
}
