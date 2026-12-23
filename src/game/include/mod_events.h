/* Mod events (src/hal/mod_events.cpp): GT Mode races from the events folder. Nothing happens without one. */
#ifndef GT4_MOD_EVENTS_H
#define GT4_MOD_EVENTS_H
#ifdef __cplusplus
extern "C" {
#endif
int gt4_modevent_is(const char *code);
int gt4_modevent_cars(const char *code, int row, int full); /* how many cars it has: its row's count, or full */
int gt4_modevent_gone(const char *code); /* a mod event's code, and it is not there (any more) */
unsigned *gt4_modevent_record(const char *code); /* its record, or 0 for a race of the game's */
const char *gt4_modevent_text(const char *section, const char *key);
const char *gt4_modevent_path(const char *path);
int gt4_modevent_pool(unsigned key, void *to);
#ifdef __cplusplus
}
#endif
#endif
