/* The race options (gt4.ini, the launcher's Racing panel, the game's own Options screen): how a race starts, the
 * waits in the driving missions and the driving aids. The game's own ways unless chosen. src/hal/game.cpp reads
 * the settings; GT4_START_TYPE, GT4_SKIP_MISSION_WAIT and GT4_DRIVING_AIDS override them in test runs. */
#ifndef GT4_RACE_OPTIONS_H
#define GT4_RACE_OPTIONS_H
#ifdef __cplusplus
#define GT4_RO_C extern "C"
#else
#define GT4_RO_C extern
#endif
/* start_type: 0 the course's own, 1 rolling, 2 standing */
#define GT4_START_GAME 0
#define GT4_START_ROLLING 1
#define GT4_START_STANDING 2
GT4_RO_C int gt4_start_type(void);
/* What comes of it, 1: the race rolls. The race itself (DynamicsConductor__initialize.cpp) and an event's page (rygar_race.c) ask here.
 * want: GT4_START_*; rolls: the course's own start does; never: its run-up hands no car over (gt4_course_cannot_roll);
 * free: nothing in the race holds it to the course's own (gt4_start_free) */
static inline int gt4_start_rolls(int want, int rolls, int never, int free)
{
    return (free && want != GT4_START_GAME ? want == GT4_START_ROLLING : rolls) && !never;
}
/* type: the race's start type (its row's +0x40); layout: the course's, 1 a drag strip */
static inline int gt4_start_free(int type, int cars, int layout) { return type == 2 && cars >= 2 && layout != 1; }
GT4_RO_C int gt4_course_never_rolls(const char *course);
/* skip_mission_wait: 1 runs the seconds a mission holds the player's car at speed */
GT4_RO_C int gt4_skip_mission_wait(void);
/* driving_aids: 0 the game's own (each car's settings in GT Mode, the save's choice in Arcade), 1 TCS only, 2 none. The garage's
 * cars themselves are set to it (src/game/runtime/car_aids.c), which GT Mode's races go by */
GT4_RO_C int gt4_driving_aids(void);
GT4_RO_C void gt4_dbg(const char *, ...);
#endif
