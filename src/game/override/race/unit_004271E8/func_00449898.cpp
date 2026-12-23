#include "types.h"
#include "vspec.h"

struct Obj {
    s32 unk0;
    s32 unk4;
};

extern "C" void func_004AE230(void *buf, s32 arg1, s32 arg2);
extern "C" s32 func_00449948(struct Obj *obj);
extern "C" int func_00575E60(int, int);
extern "C" int free(int);

/* GT4 port: Vspec's new rows get their names as a name file loads (src/hal/vspec.cpp) */
extern "C" s32 func_00449898(struct Obj *arg0, s32 arg1) {
    char buf[0x20] __attribute__((aligned(8)));

    func_004AE230(buf, arg1, 1);
    s32 data = *(s32 *) (buf + 0x10), size = *(s32 *) (buf + 0x8);
    if (data) {
        s32 n = gt4_vspec_table((const char *)arg1, (void *)data, size);
        if (n) {
            s32 p = func_00575E60(0x40, n);
            gt4_vspec_table_copy((void *)p);
            free(data);
            data = p;
            size = n;
        }
    }
    arg0->unk0 = data;
    arg0->unk4 = size;
    if (func_00449948(arg0) == 0) {
        return -1;
    }
    return arg0->unk4;
}
