#include "types.h"
#include "grid_ext.h"
/* Nonzero when the player (slot 0) has more points than every rival. GT4 port: grid > 6 cars: every
   driver in the championship (the entry count at +0x118; 6 in the game) */
s32 func_003EF298(char *arg0) {
    s32 lim = *(s32 *)(arg0 + 0x2F8);
    char *p = arg0 + 0x480;
    s32 n = *(s32 *)(arg0 + 0x118);
    s32 i = 1;
    if (n > gt4_champ_slots) n = gt4_champ_slots;
    if (n < 6) n = 6;
    do {
        if (*(s32 *)p >= lim) return 0;
        p += 0x188;
        i++;
    } while (i < n);
    return 1;
}
