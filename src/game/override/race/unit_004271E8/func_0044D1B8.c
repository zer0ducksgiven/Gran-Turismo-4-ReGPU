#include "types.h"

/* GT4 port: returns v0 on the EE: 0 when the checksum fails, else the load slot's result.
 * func_001CFFF8 treats 0 as a corrupted replay. */
typedef struct { s16 d; s16 pad; s32 (*fn)(void *, s32, s32); } E;
s32 func_0044D278(s32);
s32 func_0044D1B8(s8 *arg0, s32 arg1, s32 arg2) {
    s32 r = func_0044D278(arg1);
    if (r != 0) {
        E *e = (E *)(*(s8 **)arg0 + 0x38);
        r = e->fn(arg0 + e->d, arg1, arg2);
    }
    return r;
}
