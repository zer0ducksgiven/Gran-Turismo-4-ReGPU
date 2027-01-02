/* Bigger race grids (the launcher's "Extended Grid" option): races with more than GT4's six cars.
 *
 * GT4 sizes everything per car for six: arrays of 6 inside the race's DynamicsConductor (embedded in
 * the race object at fixed offsets, so it can't grow), the entry list, the HUD and results tables.
 * With a bigger grid the first six cars keep their places in those arrays and cars 7 and up get
 * overflow storage here (gt4_grid_slot). Tables over car pairs (6 x 6) move whole to an N x N table
 * (gt4_grid_pair). Everything is off (the game's own code paths) when gt4_grid_cars() is 6.
 *
 * The overflow storage is the port's own static memory (the guest heap has about 3.5 MB to spare and
 * each extra car's model already takes about 1.35 MB of it). One race's conductor at a time:
 * gt4_grid_reset() clears it when a conductor is built.
 */
#ifndef GT4_GRID_EXT_H
#define GT4_GRID_EXT_H

#ifdef __cplusplus
extern "C" {
#endif

#define GT4_GRID_GAME 6   /* the game's own car slots */
#define GT4_GRID_MAX 128  /* the most cars a race may hold here */

/* The race's car count: 6 normally; the grid option (gt4.ini grid_cars, GT4_GRID_CARS) up to GT4_GRID_MAX */
int gt4_grid_cars(void);
void gt4_grid_run(int cars); /* a challenge run's race of so many, from before it is made until it is gone (0) */
void gt4_grid_refresh(void);
/* The grid this player chose: gt4_grid_cars() without the seat kept for the other player of a shared race (co-op) */
int gt4_grid_own(void);
int gt4_coop_shared(void); /* hal/coop_net.cpp: this race is run with the other player */
/* more cars like the n given, each a different one (src/hal/rivals.cpp): labels of 64 characters, and opponents' codes */
int gt4_rivals(const char *labels, int n, const char *mine, int loose, unsigned seed, int want, char *out, long long *codes);
/* nonzero when a race may hold more than the game's six cars */
static inline int gt4_grid_on(void) { return gt4_grid_cars() > GT4_GRID_GAME; }

/* Extended Grid's lap multiplier: the laps a race runs, given its own count and its label in the race table
   (RaceSpec__getRaceLabel). Only career races grow (GT Mode events and championships): endurance races (en_...),
   licences and missions (..l..: usl0m0001) and one-car rows keep theirs, and a race against the clock has 0 laps.
   The career runners (func_00113B48, func_00118EF0) apply it to the course they build, which everything in the race
   and on its own page reads; MRaceData__getNumberOfLaps applies it for the event pages before it. */
#define GT4_LAPS_MAX 255 /* the race table's own limit (a byte); GT4's longest race is 228 */
int gt4_career_laps(int laps, const char *label);

/* The race screens' per-car tables (names, records, ranks: the runner HUD / results object in
   startup/unit_00101400) have six rows. Row of car or rank k, given the player's: the first six as the
   game has them; a player past the sixth takes the last row after the first five. -1: no row. */
static inline int gt4_grid_row(int k, int player)
{
    if (!gt4_grid_on() || k < GT4_GRID_GAME - 1 || (k == GT4_GRID_GAME - 1 && player < GT4_GRID_GAME))
        return k;
    return k == player ? GT4_GRID_GAME - 1 : -1;
}

/* The race event pages' entry list (src/hal/grid_list.c): the runner's six-row table writers note
   every car here by the same index (grid slot or rank), the sixth and past included */
void gt4_grid_note(int k, char *entry);
void gt4_grid_note_time(int k, int t);
void gt4_grid_note_stats(int k, int power, int weight, int tire); /* -1: unchanged */

/* GT Mode Championship: the driver slots of the championship information (0x188 bytes each from +0x180,
   car, points and grid place kept for the whole series). 6 normally; its runner (func_00118EF0) sets
   gt4_grid_cars() while a championship runs with the grid option on. */
extern int gt4_champ_slots;

/* The drivers past the sixth of a championship that is left, kept beside the memory card, whose block for it (the
   game data's +0x38BF8) has room for six: src/hal/champ_grid.cpp. (Host functions: hal/game_abi.h, before this
   header, says how the game calls them.) */
#ifndef GT4_GAME_ABI
#define GT4_GAME_ABI
#endif
typedef struct { long long car; int paint, points; } Gt4ChampDriver; /* car: its row in the tables, a 64-bit id */
void GT4_GAME_ABI gt4_champ_keep(const void *block, const Gt4ChampDriver *driver); /* one more driver; 0: from the start, for this block; no block: none */
int GT4_GAME_ABI gt4_champ_kept(const void *block, int most);     /* how many there are for this block, at most that many */
void GT4_GAME_ABI gt4_champ_driver(int i, Gt4ChampDriver *to);    /* one of them */

/* Per-car slot i of a 6-entry array at base + off with the given stride: i < 6 is the game's own,
   i >= 6 the overflow copy of that array (keyed by off, sized GT4_GRID_MAX - 6 entries). */
void *gt4_grid_slot(void *base, unsigned off, unsigned stride, int i);
/* Element (a, b) of a 6 x 6 per-car-pair table at base + off: the inline table when the grid is off,
   an N x N copy (keyed by off) when it is on. */
void *gt4_grid_pair(void *base, unsigned off, unsigned elem, int a, int b);
/* Runs a six-car subsystem (recompiled code that reads the conductor's car count at +0xF8A0 and keeps
   tables of 6, e.g. the pit crew) on the first six cars only: gt4_grid_hide returns the real count and
   leaves the conductor saying at most 6 until gt4_grid_show puts it back. */
int gt4_grid_hide(void *conductor);
void gt4_grid_show(void *conductor, int count);
/* The cars' collision planes (5 planes of 16 bytes per car, D_00621D28 holds 6 cars): the game's table
   with the grid off, an N-car copy with it on */
char *gt4_grid_planes(void);
/* Whether a car is in a race camera's way: a byte a car behind the camera's +0x164, room for six, then the camera's
   own fields (its random numbers at +0x180, its course at +0x190). The car's byte, past the sixth car kept here. */
unsigned char *gt4_grid_in_view(void *camera, int car);
/* None is (the cars past the sixth; a camera being set up) */
void gt4_grid_view_clear(void *camera);
/* Clears the overflow storage (a new race's conductor) */
void gt4_grid_reset(void);

/* Passing-gate tables (H[64][N] at +0xCDEC, I[64][N] at +0xD48C): per-checkpoint arrival times and car
   indices. With the grid off they stay inline (6 cars); with it on they live in overflow storage. */
unsigned *gt4_grid_gate_time(void *conductor, int gate, int pos);
unsigned char *gt4_grid_gate_car(void *conductor, int gate, int pos);
/* Extended-grid versions of DynamicsConductor__ReportTimeDifference_Race and func_003FA508 (closing-in check). */
void gt4_grid_report_time_diff(void *conductor);
int gt4_grid_car_closing(void *conductor, int car_a, int car_b);
/* RaceDisplayDiffEvent payload (car index 0..127, kind 0..3, value): the game's 32-bit packed word has
   only 4 bits for the car index (0..15). With the grid on, entries go in a ring buffer larger than the
   256-slot RaceEventQueue so cars 16..127 keep full precision for time/lap diffs and general times. */
unsigned gt4_grid_diff_encode(int car, int kind, int value);
void gt4_grid_diff_decode(unsigned word, int *car, int *kind, int *value);

/* The race's conductor (set as it is built): recompiled code that indexes its collision items inline is
   steered back to the overflow items by gt4_grid_item */
void gt4_grid_set_conductor(void *conductor);
/* A collision item pointer (conductor+0xDA78+i*0x4F0) as recompiled code computed it inline: for i >= 6 the
   overflow item i, otherwise the pointer as it is */
void *gt4_grid_item(void *p);

#ifdef __cplusplus
}
#endif

#endif
