#include "types.h"

extern "C" s32 SPEC_DATABASE__DatabaseStorage__getRow(void *arg0, long long arg1, void *arg2);
extern "C" char *func_00443E60(void *arg0, long long);
extern "C" void func_005A609C(void *arg0, const char *arg1);
extern char D_006235A8[];

/* GT4 port: the id is 64-bit (the table in its high word); an s32 lost the table, the row came
   from the wrong table and overran the 16-byte buffer into the caller's saved registers (a crash
   after buying wheels). The buffer is padded in case a row is longer. */
extern "C" void func_00446E60(long long arg0, void *arg1) {
    struct { char v[0x10]; char pad[0x100]; } buf;

    if (arg0 != -1 && SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, arg0, &buf) != 0) {
        func_005A609C(arg1, func_00443E60(D_006235A8, arg0));
    }
}
