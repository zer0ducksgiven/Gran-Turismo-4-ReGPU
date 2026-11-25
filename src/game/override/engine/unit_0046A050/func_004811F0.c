#include "types.h"
#define NULL 0

/* GT4 port: the MIPS leaves a1-a3 as they came (jalr with only a0 set), so the callback gets the
   caller's a1-a3 too: func_0047D710 passes the text context, the item's name and its rectangle,
   which the arcade results icon callback (func_003DF800 -> func_003DF820) reads. */
struct func_004811F0_arg0 {
    s32 (**unk0)(s32, void *, void *, void *);
    s32 unk4;
};

void func_004811F0(struct func_004811F0_arg0 *arg0, void *a1, void *a2, void *a3) {
    s32 (*temp_v0)(s32, void *, void *, void *);

    temp_v0 = (s32 (*)(s32, void *, void *, void *))arg0->unk0;
    if (temp_v0 != NULL) {
        temp_v0(arg0->unk4, a1, a2, a3);
    }
}
