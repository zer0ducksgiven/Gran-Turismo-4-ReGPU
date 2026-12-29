/* GT4 port: which lamp a light flare's test patch is of (src/game/runtime/lamp_key.c). The test is read back some pictures late, and
 * the lamps are numbered anew in each picture: by its number a lamp finds its own light there, not a neighbour's. */
#ifndef GT4_LAMP_KEY_H
#define GT4_LAMP_KEY_H
#ifdef __cplusplus
extern "C" {
#endif
void gt4_lamp_is(const void *owner, const void *lamp); /* the next patch is this lamp's: a car's (owner), or one of the course's (0) */
void gt4_lamp_colour(void);                            /* the draw colour of the patch: its number (the patch writes alpha alone) */
#ifdef __cplusplus
}
#endif
#endif
