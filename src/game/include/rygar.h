/* Rygar Edition for the game's code (src/hal/rygar, docs/RYGAR-EDITION-PLAN.md). Everything here does nothing unless
 * gt4.ini rygar (or GT4_RYGAR) turns the mod on. */
#ifndef GT4_RYGAR_H
#define GT4_RYGAR_H
#include "rygar_rules.h"
#ifdef __cplusplus
extern "C" {
#endif
void gt4_rygar_rules(const char *race, Gt4RygarRules *to);
int gt4_rygar_feature(const char *key);
void gt4_rygar_championship(int on, const char *race); /* a championship begins (1), goes on from a save (2) or is left (0): its rules stay as they were when it began */
/* credits for a finishing place (0 first) and a championship's bonus, from the race's row */
int gt4_rygar_prize(const char *race, int credits, unsigned place);
int gt4_rygar_bonus(const char *race, int credits);
void gt4_rygar_race_row(unsigned key, void *row); /* a RACE row just read */
/* a byte a triangle of a course's collision mesh: it may be driven on; 0: no map of it, *triangles its size */
const unsigned char *gt4_rygar_road(const void *runway, int *triangles);
void gt4_rygar_log(const char *what, const char *reason, float number, float limit);

/* src/game/runtime/rygar_race.c: the race */
void gt4_rygar_race_begin(void *conductor);  /* set up, its cars on the grid (also a replay's) */
void gt4_rygar_frame(void *conductor);       /* once a game frame, after the physics */
int gt4_rygar_start(void *conductor);        /* GT4_START_* the cup asks for */
void gt4_rygar_start_chosen(void *conductor, int rolls); /* once the start is chosen, before the cars are put on the grid */
int gt4_rygar_crash(void *car, int kind);    /* a contact strong enough (0 wall, 1 car, 2 cone): 1 when it is a penalty */
int gt4_rygar_out(void *conductor);          /* the disqualified car's place in the entry list, or -1 */
int gt4_rygar_display(void *display, void *message, void *car); /* that car has a message of ours ("Disqualified!") */
const char *gt4_rygar_under(void *message);  /* the line under a message of the race display (the reason), or 0 */

/* src/game/runtime/rygar_start.c: the rolling start in two files. car: an entrant */
void gt4_rygar_roll_begin(void *conductor, const unsigned char *room); /* set up, before its cars are put on the grid; 0: another start. room: a replay's, else 0 */
int gt4_rygar_roll_room(unsigned char room[2]);                        /* 1: the race started this way; the room its files had, for a replay */
int gt4_rygar_roll_place(void *conductor, int car, int place, int *distance, float *beside); /* 0: not one of its cars; its metres from the line and beside the racing line */
int gt4_rygar_roll_pace(char *car);                                    /* the run-up's limit in km/h; 0 none, -1 GT4's own way */
void gt4_rygar_roll_aim(const char *car, int line, float *x, float *y); /* what the computer driver aims at, moved into its file */
void gt4_rygar_roll_point(int line, float distance, float heading, float *x, float *y);
int gt4_rygar_roll_keeps(const char *car, int line);                   /* it does not change to that line now */
int gt4_rygar_roll_all(void *conductor);                               /* the first car over the line lets every other one go */

/* src/game/runtime/rygar_qualify.c: the qualifying session before a race. race: the course object, its cars at +0x60 */
void gt4_rygar_qualify_reset(void *race); /* a new event, round or attempt: asks for the session again; 0: the event is left */
int gt4_rygar_qualify_due(void);          /* Start runs the session, not the race */
void gt4_rygar_qualify_begin(void *race); /* clears every car's best lap */
int gt4_rygar_qualify_end(void *race);    /* its cars are still there: 1 when they are to be put on the grid by their laps */
void gt4_rygar_qualify_grid(void *race);  /* a single event's */
unsigned gt4_rygar_qualify_lap(void *race, int i); /* an entry's lap for a championship's (func_003EE808) */
void gt4_rygar_qualify_bspec(void *race); /* B-Spec starts last */
int gt4_rygar_qualify_asked(void);        /* the event has a session */
int gt4_rygar_qualify_place(void);        /* the player's place from it, 1 first */
int gt4_rygar_qualify_time(int place);    /* the lap of the car there, ms; 0: none */
const char *gt4_rygar_text(const char *what); /* the menus' scripts: GetFormatString("@rygar", what) (src/hal/rygar/scripts.cpp) */
const char *gt4_rygar_say(const char *key);   /* a text of ours in the player's language (src/hal/rygar/texts.h) */

void gt4_rygar_replay_load(const char *replay); /* the replay's rules from its header, and into it */
void gt4_rygar_replay_save(char *replay);
#ifdef __cplusplus
}
#endif
#endif
