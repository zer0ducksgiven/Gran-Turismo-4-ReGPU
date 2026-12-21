/* Rygar Edition's Circuit Experience in the race (src/hal/rygar/circuit.cpp, docs/RYGAR-EDITION-PLAN.md 5.9): a course's
 * sections are its parts with their own start, goal and grid, as GT4's licence tests use. A trial's sector is one more. */
#include "../include/rygar.h"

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
    AT(Section *, runway, 0x9C) = g_sections;
    AT(unsigned short, runway, 0x54) = own + 1;
    course->section = own;
}
