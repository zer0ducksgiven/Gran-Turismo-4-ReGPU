#include "types.h"

/* GT4 port: the callback takes (context, text); on the EE the text is still in a1 at the jalr
 * (0048117C), the decomp passed only the context. Strobe text records then got a code address
 * as their localized string, so static labels (the licence result's "Time") drew nothing. */
struct Obj {
    s32 (*unk0)(s32, s32);
    s32 unk4;
};

extern "C" s32 func_00481168(Obj *arg0, s32 arg1) {
    s32 (*temp_v1)(s32, s32);
    s32 var_v0;

    temp_v1 = arg0->unk0;
    var_v0 = arg1;
    if (temp_v1 != 0) {
        var_v0 = temp_v1(arg0->unk4, arg1);
    }
    return var_v0;
}
