#include "types.h"

/* GT4 port: the key is the 64-bit car id (table in the high word); it was cut to 32 bits */
extern "C" void func_0042E968(int unused, u64 x, u64 *arr, int n);

extern "C" void func_0042EA18(void *arg0, long long key) {
    func_0042E968(0, (u64)key, (u64 *)((char *)arg0 + 8), 0x400);
}
