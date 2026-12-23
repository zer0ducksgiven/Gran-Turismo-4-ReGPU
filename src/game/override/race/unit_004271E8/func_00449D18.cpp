/* Offset-table lookup (layout inferred from the pointer arithmetic): the object points to a table with its entry count at +4;
 * from +0x10 come count 32-bit offsets, followed by the data area they point into. Returns the 16-bit value found at
 * data area + offsets[index], or 0 when index is out of range. */
#include "vspec.h"
#include "types.h"

struct Ent_00449D18 {
    u32 unk0;
    u32 unk4;
};

struct Tab_00449D18 {
    char pad0[4];
    u32 count;
};

struct Self_00449D18 {
    struct Tab_00449D18 *unk0;
};

extern "C" unsigned int func_00449D18(struct Self_00449D18 *self, u32 index) { u16 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =

    if (const char *own = gt4_vspec_string(index)) /* GT4 port: the texts of Vspec's own cars (src/hal/vspec.cpp) */
        return *(const u16 *)own;
    struct Tab_00449D18 *table = self->unk0;
    if (index >= table->count) {
        return 0;
    }
    struct Ent_00449D18 *offsets = (struct Ent_00449D18 *)((char *)table + 0x10);
    char *dataArea = (char *)offsets + (table->count * 4);
    char *offsetSlot = (char *)offsets + (index * 4);
    return *(u16 *)(dataArea + *(u32 *)(char *)offsetSlot);

#undef return
}
