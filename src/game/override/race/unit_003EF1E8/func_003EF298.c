#include "types.h"
#include "grid_ext.h"
/* Nonzero when the player (slot 0) has more points than every rival. GT4 port: grid > 6 cars: every
   driver in the championship (the entry count at +0x118; 6 in the game) */
static int first(char *info, int who) { /* who (a driver slot) has more points than every other */
    s32 n = *(s32 *)(info + 0x118), i;
    const s32 lim = *(s32 *)(info + 0x2F8 + who * 0x188);
    if (n > gt4_champ_slots) n = gt4_champ_slots;
    if (n < 6) n = 6;
    for (i = 0; i < n; i++)
        if (i != who && *(s32 *)(info + 0x2F8 + i * 0x188) >= lim) return 0;
    return 1;
}
int gt4_coop_series_friend(void *info); /* runtime/coop_menu.c: the other player's slot in a shared round, else 0 */
s32 func_003EF298(char *arg0) {
    const s32 friend = gt4_coop_series_friend(arg0); /* GT4 port: co-op: either player's championship is both's */
    if (friend && first(arg0, friend)) return 1;
    return first(arg0, 0);
}
