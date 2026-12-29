/* Z-tune's rolling and standing starts for time trials and practice runs. The menus ask (src/hal/solo_start.cpp); this is what
 * the race makes of the answer. gt4port_start_used (DynamicsConductor__initialize.cpp) holds it, so a replay starts as its run did. */
#include "../include/race_options.h"

typedef unsigned char u8;
#define P(p, o) (*(char **)((char *)(p) + (o)))
extern char DynamicsConductorFreeRun__vtable[], DynamicsConductorFreePractice__vtable[];
extern int gt4port_start_used;
extern int gt4_solo_start(void); /* hal/solo_start.cpp */
extern int gt4_course_cannot_roll(void);
extern const char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
int gt4_solo_qualifying = 0; /* 1: the practice run to come is an event's qualifying, which is not asked about (set in rygar_qualify.c) */
extern char D_006235A8[];
extern long long func_00443E00(void *db, int name, int table); /* a row's id, -1: none */
extern int SPEC_DATABASE__DatabaseStorage__getRow_2(void *db, int id, int table, void *to);

/* a course a car can be handed over on at speed: not a drag strip, and not one whose run-up is no road */
int gt4_solo_can_roll(const char *course)
{
    u8 row[32] __attribute__((aligned(8)));
    const long long id = func_00443E00(D_006235A8, (int)course, 0x22);
    gt4_solo_qualifying = 0; /* (the menus ask as a run of our own is chosen) */
    return id != -1 && SPEC_DATABASE__DatabaseStorage__getRow_2(D_006235A8, (int)id, 0x22, row) && row[18] != 1 && !gt4_course_never_rolls(course);
}

/* A run alone being set up. 0: it is another kind of race; 1: it is one, and gt4port_start_used says how it starts */
int gt4_solo_begin(void *conductor, int replay)
{
    const int practice = P(conductor, 0x10140) == DynamicsConductorFreePractice__vtable;
    char *race = P(conductor, 0);
    if (!practice && P(conductor, 0x10140) != DynamicsConductorFreeRun__vtable)
        return 0;
    if (!replay)
    {
        gt4port_start_used = practice && gt4_solo_qualifying ? GT4_START_GAME : gt4_solo_start();
        if (gt4port_start_used == GT4_START_ROLLING && (((u8 *)conductor)[0xCBDE] == 1 || gt4_course_cannot_roll()))
            gt4port_start_used = GT4_START_GAME;
    }
    gt4_dbg("solo start: %s %s, start %d, replay %d", practice ? "practice" : "time trial",
        P(race, 0x70) ? SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)) : "-", gt4port_start_used, replay);
    return 1;
}
