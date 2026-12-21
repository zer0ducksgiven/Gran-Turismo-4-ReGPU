/* Rygar Edition's Circuit Experience in the race (src/hal/rygar/circuit.cpp, docs/RYGAR-EDITION-PLAN.md 5.9): a course's
 * sections are its parts with their own start, goal and grid, as GT4's licence tests use. A trial's sector is one more. */
#include "../include/rygar.h"

extern void func_003BAD50(void *objects); /* readies a course's movable objects as it has loaded */
extern void *func_00575E60(int align, int size); /* memalign */
extern void free(void *);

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

static Section g_sections[SECTIONS];
static float g_grid[1][4];
static int g_stands[8][8]; /* the pieces of its START and FINISH */
static void *g_objects; /* the course's objects with those: where the graphics hardware reads, in the game's own memory */

void gt4_rygar_ce_course_over(void)
{
    if (g_objects)
        free(g_objects);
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
