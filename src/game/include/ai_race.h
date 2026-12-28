/* Our computer drivers in the game (src/game/runtime/ai_driver.c, docs/AI-DRIVERS.md). Nothing here does anything while the race's
 * drivers are GT4's own. car: an entrant */
#ifndef GT4_AI_RACE_H
#define GT4_AI_RACE_H
#ifdef __cplusplus
extern "C" {
#endif
void gt4_ai_begin(void *conductor);               /* a race (or its replay) is set up, its cars on the grid */
void gt4_ai_look(void *conductor);                /* once a game frame, before its drivers drive: where everybody is */
int gt4_ai_on(const void *conductor);             /* this race's drivers are ours */
void gt4_ai_before(char *car);                    /* around GT4's driver for a frame (func_00465078), whose steering ours uses */
void gt4_ai_after(char *car);
void gt4_ai_aim(const char *car, int line, float distance, float *x, float *y); /* what it aims at (func_00464868), and the line's point beside it (func_004649F0) */
void gt4_ai_point(int line, float distance, float heading, float *x, float *y);
int gt4_ai_line(const char *car, int line);       /* GT4 wants it on another line of the course: the one it takes, -1 none */
int gt4_ai_ground(const char *pilot, int node, int kind, float *grip); /* the surface at a piece of its line in the race's weather */
/* two cars have touched: where the first was pushed, and their speeds before */
void gt4_ai_contact(char *a, char *b, float nx, float ny, float ax, float ay, float bx, float by, float amount);
int gt4_ai_blameless(const char *car);            /* the contact just now was the other car's fault */
int gt4_ai_shoved(const char *car);               /* it was run into within the last two seconds: what it hits then, or where it ends up, isn't its driver's fault */
int gt4_ai_replay_load(int kept);                 /* what a replay keeps of it (func_0034DB30.cpp), 0: GT4's own drivers */
int gt4_ai_replay_save(void);
int gt4_ai_state(int what);                       /* the automation's */
int gt4_ai_contact_state(int i, int what);
int gt4_ai_line_state(int i, int what);
/* the host's: the setting for this race (its label): 0 GT4's own, else ours at that strength in percent; the road beside the line */
int gt4_ai_drivers(const char *label);
void gt4_ai_driving(const void *car);             /* the car whose driver this thread is thinking for (they think on several), 0 none */
const char *gt4_ai_driving_now(void);
struct AiStation;
void gt4_ai_road(const void *runway, struct AiStation *at, int count, int limits); /* limits: paved ground beyond the track's limits is no road */
#ifdef __cplusplus
}
#endif
#endif
