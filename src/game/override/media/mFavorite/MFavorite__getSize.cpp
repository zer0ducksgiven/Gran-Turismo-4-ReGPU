/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "types.h"

struct Info { char pad[12]; s32 count; };
struct Holder { char pad[16]; Info *info; };

extern "C" void func_001BFEA8(void *, void *);
extern "C" void func_001BFE50(void *, s32);
extern "C" void func_002FE278(void *, s32);
extern "C" void func_003285A8(void *);
extern "C" void func_003285F8(void *);
extern "C" void func_002FC870(void *, s32);
extern "C" long long func_00430528(void *, s32);
extern "C" int func_00447CA0(long long, char *);

/* GT4 port: how many of the favorites are there. One whose mod or disc image is gone has no label: it isn't counted, as
 * MFavorite__buildLabelList leaves it out of the list, and Arcade says "--" when none is left. */
extern "C" void MFavorite__getSize(void **arg0, void *arg1) {
    void *value[4];
    char label[0x40];
    func_001BFEA8(value, arg1);
    Info *info = ((Holder *)value[0])->info;
    func_001BFE50(value, 2);
    s32 there = 0;
    for (s32 i = 0; i < info->count; i++)
        there += func_00447CA0(func_00430528(info, i), label) != 0;
    func_002FE278(value, there);
    if (arg0 != value) {
        void *now = value[0];
        if (now) func_003285A8(now);
        if (*arg0) func_003285F8(*arg0);
        *arg0 = now;
    }
    func_002FC870(value, 2);
}
