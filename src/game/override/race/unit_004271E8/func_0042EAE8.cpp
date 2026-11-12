#include "types.h"

extern "C" int func_0042EA80(void *arg0, unsigned long long key, void *arg2, s32 arg3);

extern "C" int func_0042EAE8(void *arg0, void *arg1) {
    return func_0042EA80(arg0, (unsigned long long)(long long)(s32)(long)arg1, (char *)arg0 + 0x2008, 0x80);
}
