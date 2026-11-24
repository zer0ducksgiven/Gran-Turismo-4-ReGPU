#include "types.h"

/* GT4 port: the key is the 64-bit course id (table 0x22 in the high word); it was cut to 32 bits */
extern "C" int func_0042EA80(void *arg0, unsigned long long key, void *arg2, s32 arg3);

extern "C" int func_0042EAE8(void *arg0, long long key) {
    return func_0042EA80(arg0, (unsigned long long)key, (char *)arg0 + 0x2008, 0x80);
}
