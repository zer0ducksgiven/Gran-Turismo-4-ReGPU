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
void gt4_rygar_championship(int on); /* a championship begins (1) or has ended (0): its rules stay as they are now */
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
int gt4_rygar_crash(void *car, int kind);    /* a contact strong enough (0 wall, 1 car, 2 cone): 1 when it is a penalty */
int gt4_rygar_out(void *conductor);          /* the disqualified car's place in the entry list, or -1 */
int gt4_rygar_display(void *display, void *message, void *car); /* that car has a message of ours ("Disqualified!") */
const char *gt4_rygar_under(void *message);  /* the line under a message of the race display (the reason), or 0 */
void gt4_rygar_replay_load(const char *replay); /* the replay's rules from its header, and into it */
void gt4_rygar_replay_save(char *replay);
#ifdef __cplusplus
}
#endif
#endif
