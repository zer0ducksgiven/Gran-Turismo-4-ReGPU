#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

int gt4_coop_player(int i); /* GT4 port: runtime/coop.c: car i is the other player's in a shared Track Meet */

void DynamicsConductorFreePractice__virtual_29(s32 arg0, s32 arg1, s32 *arg2, s32 *arg3, s32 *arg4) {
    if (arg1 == 0 || gt4_coop_player(arg1)) {
        *arg2 = 6;
        *arg3 = 0;
        *arg4 = 0;
        return;
    }
    *arg2 = 5;
    *arg3 = -((arg1 * 0xC8) + 0x12C);
    *arg4 = 0x78;
}
