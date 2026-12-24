#include "types.h"
#include "rygar.h"
extern char *D_00622F4C;
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

s32 func_00329CB0(void *, s32, s32, s32); /* extern */
s32 func_004365B8(s32);                         /* extern */

void gt4_car_aids_riding(void *game);           /* src/game/runtime/car_aids.c */
void gt4_layout_loaded(char *game);             /* src/game/runtime/pad_layout.c */

void func_0043AC28(s32 arg0) {
    s8 sp[0x10];
    gt4_layout_loaded((char *)arg0); /* GT4 port: the buttons chosen in the launcher */
    func_004365B8(arg0 + 0x38CB0);
    /* GT4 port (Rygar Edition): what goes with this save */
    gt4_rygar_loaded(arg0 == (s32)D_00622F4C);
    gt4_car_aids_riding((void *)arg0); /* and the driving aids option, in the car you are in */
    func_00329CB0(sp, (s32)"afterGameLoadHook", 0, 0);
}
