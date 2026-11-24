#include "types.h"

/* GT4 port: the key is the 64-bit course id (table 0x22 in the high word), as the MIPS passes it
   (daddu); it used to be cut to 32 bits. Saves from those builds hold the cut key, so that is tried too. */
extern "C" int func_0042EA80(void *arg0, unsigned long long key, void *arg2, s32 arg3);

extern "C" int func_0042EAE8(void *arg0, long long key) {
    if (func_0042EA80(arg0, (unsigned long long)key, (char *)arg0 + 0x2008, 0x80))
        return 1;
    return (key >> 32) != 0 && func_0042EA80(arg0, (unsigned long long)(long long)(s32)key, (char *)arg0 + 0x2008, 0x80);
}
