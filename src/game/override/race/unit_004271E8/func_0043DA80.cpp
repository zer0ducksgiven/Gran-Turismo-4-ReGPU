#include "types.h"

struct Item { char pad[0xB8]; };
struct Self { s32 m0; Item items[2]; };
extern "C" void func_0043D850(Item *);
extern "C" void gt4_layout_defaults(Self *); /* GT4 port */

extern "C" void func_0043DA80(Self *self) {
    Item *p = self->items;
    s32 i;
    for (i = 1; i >= 0; i--) {
        func_0043D850(p++);
    }
    gt4_layout_defaults(self); /* GT4 port: the buttons chosen in the launcher (src/game/runtime/pad_layout.c) */
}
