/* Paint colours of the player's own (src/hal/paints.cpp): they follow a car's paints of the disc. A car's paints are the
   rows of VARIATION with its variation key. Nothing happens without a file in the paints folder. */
#ifndef GT4_PAINTS_H
#define GT4_PAINTS_H
#ifndef GT4_GAME_ABI /* (the host: src/hal/game_abi.h) */
#define GT4_GAME_ABI
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define GT4_PAINT_OWN 0x1000 /* a model's paint number from here on: one of the player's, by its number in all of them */
int GT4_GAME_ABI gt4_paint_count(unsigned variation);  /* the player's paints for the car, those of files gone included */
int GT4_GAME_ABI gt4_paint_listed(unsigned variation); /* as many as the lists show */
/* the player's paint n of the car: its number in all of them, or -1 */
int GT4_GAME_ABI gt4_paint_find(unsigned variation, int n);
unsigned GT4_GAME_ABI gt4_paint_variation(int paint); /* its car's */
unsigned GT4_GAME_ABI gt4_paint_rgb(int paint); /* 0x00BBGGRR */
const char *GT4_GAME_ABI gt4_paint_name(int paint);
/* the disc's paint whose finish it has: chips, 4 words a paint of the disc */
int GT4_GAME_ABI gt4_paint_finish(int paint, const unsigned *chips, int paints);
/* the paint put on a body set: patches is the car's relocated Pat0 */
void GT4_GAME_ABI gt4_paint_put(int paint, const void *patches, void *body, const unsigned *chips, int paints);
/* a menu's car model: the body file it loads ("car/menu/<model>"), and the variation key of that */
void GT4_GAME_ABI gt4_paint_model_file(const void *model, const char *path);
unsigned GT4_GAME_ABI gt4_paint_model_variation(const void *model); /* 0: unknown */
/* the car's chips, with its variation's 64-bit id; the count (src/game/override, func_004458D0) */
int gt4_paint_chips(unsigned long long variation, unsigned *chips, int most);
#ifdef __cplusplus
}
#endif
#endif
