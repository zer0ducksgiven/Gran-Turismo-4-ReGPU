#include "types.h"
#include "grid_ext.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);


struct func_0045C438_arg0 {
    char pad0[0x388];
    f32 unk388;
    char pad38C[0x11C];
    s32 unk4A8;
};

/* GT4 port: grid > 6 cars: item k of the array at base (conductor+0xDA78) */
static char *gt4_item_k(s32 base, int k)
{
    if (k < GT4_GRID_GAME)
        return (char *)base + k * 0x4F0;
    return (char *)gt4_grid_slot((char *)base - 0xDA78, 0xDA78, 0x4F0, k);
}

void func_0045C438(void *arg0, s32 arg1, s32 arg2) {
    f32 *var_a1;
    f32 *var_v0;
    f32 *var_v1;
    f32 temp_f0;
    f32 temp_f1;
    s32 var_a2;

    var_a2 = arg2;
    ((struct func_0045C438_arg0 *)arg0)->unk4A8 = arg1;
    if (gt4_grid_on()) {
        /* GT4 port: grid > 6 cars: the per-other-car radius tables are N x N (keyed 0xDA6C+0x4AC / +0x4C4);
           the item's own index goes in item+0x4AC (the old radiusSum[6] slot, unused when on) */
        int self = -1, k;
        if (var_a2 > GT4_GRID_MAX)
            var_a2 = GT4_GRID_MAX;
        for (k = 0; k < var_a2; k++)
            if (gt4_item_k(arg1, k) == (char *)arg0) {
                self = k;
                break;
            }
        if (self < 0)
            return;
        *(s32 *)((s8 *)arg0 + 0x4AC) = self;
        for (k = 0; k < var_a2; k++) {
            temp_f0 = *(f32 *)(gt4_item_k(arg1, k) + 0x388);
            temp_f1 = ((struct func_0045C438_arg0 *)arg0)->unk388 + temp_f0;
            *(f32 *)gt4_grid_pair(arg0, 0xDA6C + 0x4AC, 4, self, k) = temp_f1;
            *(f32 *)gt4_grid_pair(arg0, 0xDA6C + 0x4C4, 4, self, k) = temp_f1 * temp_f1;
        }
        return;
    }
    if (var_a2 > 0) {
        var_a1 = (f32 *)(arg1 + 0x388);
        var_v1 = (f32 *)((s8 *)arg0 + 0x4C4);
        var_v0 = (f32 *)((s8 *)arg0 + 0x4AC);
        do {
            temp_f0 = *var_a1;
            var_a1 += 0x13C;
            var_a2 -= 1;
            temp_f1 = ((struct func_0045C438_arg0 *)arg0)->unk388 + temp_f0;
            *var_v0 = temp_f1;
            var_v0 += 1;
            *var_v1 = temp_f1 * temp_f1;
            var_v1 += 1;
        } while (var_a2 != 0);
    }
}
