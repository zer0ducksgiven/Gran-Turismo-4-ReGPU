/* GT4 port: looks a name up in a GPB image bundle. Tail calls that pass the name (a1) and the size
 * out-pointer (a2) through: the sorted table at +0 (func_0048F0B8, a binary search), else the one
 * at +4 (func_0048F1D8); 0 when the bundle has neither. */
#include "types.h"

s32 func_0048F0B8(void *table, const void *name);
s32 func_0048F1D8(void *table, const void *name, int *size);

struct func_0048F490_arg0 {
    void *unk0;
    void *unk4;
};

s32 func_0048F490(struct func_0048F490_arg0 *arg0, const void *name, int *size) {
    if (arg0->unk0 != 0) {
        return func_0048F0B8(arg0->unk0, name);
    }
    if (arg0->unk4 != 0) {
        return func_0048F1D8(arg0->unk4, name, size);
    }
    return 0;
}
