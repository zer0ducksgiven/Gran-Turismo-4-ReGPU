#include "types.h"

/* GT4 port: the MIPS tail-jumps to func_00579E00, so its result (the checksum check) is the
 * return value; func_0044D1B8 decides "Data is corrupted" on it. */
s32 func_00579E00(void *, void *, s32, s32);

struct func_0044D278_arg0 {
    s32 unk0;
    s32 unk4;
    char pad8[0x4];
    s32 unkC;
};

s32 func_0044D278(void *arg0) {
    char *p = (char *)arg0 + ((struct func_0044D278_arg0 *)arg0)->unk0;
    return func_00579E00(p, p, ((struct func_0044D278_arg0 *)arg0)->unk4, ((struct func_0044D278_arg0 *)arg0)->unkC);
}
