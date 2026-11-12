/* m2c --valid-syntax drafts (tools/m2c.py) of asm-only graphics library functions: the
 * scratchpad page allocator (records of 0x14 bytes at +0xC38). Pure integer code, compiled as is. */
typedef signed char s8; typedef unsigned char u8; typedef short s16; typedef unsigned short u16; typedef int s32; typedef unsigned u32;
typedef long long s64; typedef unsigned long long u64; typedef float f32; typedef double f64;
#include "../include/m2c_macros.h"
s8 func_004AA858(void *arg0, s16 arg1) {
    s16 temp_a0;
    s16 temp_v0;
    s16 var_t0;
    s32 *temp_a0_3;
    s32 temp_a0_2;
    s32 temp_v1_3;
    s32 temp_v1_4;
    s32 var_t1;
    s32 var_t1_2;
    s8 temp_a0_4;
    s8 temp_a1;
    s8 temp_t0;
    s8 temp_v1_2;
    s8 var_a2;
    s8 var_a2_2;
    s8 var_t5;
    s8 var_v0;
    void *temp_a1_2;
    void *temp_t2;
    void *temp_t3;
    void *temp_v0_2;
    void *temp_v1;

    var_v0 = -1;
    if ((s32) M2C_FIELD(arg0, u16 *, 0xEC0) >= arg1) {
        var_a2 = M2C_FIELD(arg0, s8 *, 0xEB8);
        var_t5 = -1;
        var_t0 = 0;
        if (var_a2 >= 0) {
            var_t1 = var_a2 * 4;
            do {
                temp_v1 = ((var_t1 + var_a2) * 4) + arg0;
                temp_v0 = M2C_FIELD(temp_v1, s16 *, 0xC3E);
                temp_a0 = temp_v0 - arg1;
                if ((var_t5 < 0) && (temp_a0 >= 0)) {
                    var_t5 = var_a2;
                    if (var_t0 < temp_a0) {
                        var_t0 = temp_a0;
                    }
                } else {
                    var_t0 = (var_t0 < temp_v0) ? temp_v0 : var_t0;
                }
                var_a2 = M2C_FIELD(temp_v1, s8 *, 0xC3B);
                var_t1 = var_a2 * 4;
            } while (var_a2 >= 0);
        }
        M2C_FIELD(arg0, u16 *, 0xEC0) = (u16) var_t0;
        temp_a0_2 = (var_t5 * 0x14) + 0xC30;
        temp_t2 = arg0 + temp_a0_2;
        if (M2C_FIELD(temp_t2, s16 *, 0xE) != arg1) {
            temp_v1_2 = M2C_FIELD(arg0, s8 *, 0xEBF);
            var_v0 = -1;
            if (temp_v1_2 >= 0) {
                var_a2_2 = temp_v1_2;
                var_t1_2 = var_a2_2 * 4;
                temp_v1_3 = (var_a2_2 * 0x14) + 0xC30;
                temp_t3 = arg0 + temp_v1_3;
                M2C_FIELD(arg0, s8 *, 0xEBF) = (s8) M2C_FIELD(temp_t3, u8 *, 0xB);
                temp_t0 = M2C_FIELD(temp_t2, s8 *, 0xC);
                if (temp_t0 >= 0) {
                    M2C_FIELD(((temp_t0 * 0x14) + arg0), s8 *, 0xC3D) = var_a2_2;
                }
                M2C_FIELD(temp_t3, s8 *, 8) = 0;
                temp_v0_2 = arg0 + 0x10;
                temp_a0_3 = temp_v0_2 + temp_a0_2;
                *(s32 *)(temp_v0_2 + temp_v1_3) = *temp_a0_3;
                M2C_FIELD(temp_t3, s8 *, 0xD) = var_t5;
                M2C_FIELD(temp_t3, s8 *, 0xC) = temp_t0;
                M2C_FIELD(temp_t3, s16 *, 0xE) = arg1;
                *temp_a0_3 += arg1 << 0xB;
                M2C_FIELD(temp_t2, s8 *, 0xC) = var_a2_2;
                M2C_FIELD(temp_t2, s16 *, 0xE) = (s16) ((u16) M2C_FIELD(temp_t2, s16 *, 0xE) - arg1);
                goto block_25;
            }
        } else {
            temp_a1 = M2C_FIELD(temp_t2, s8 *, 0xA);
            temp_a0_4 = M2C_FIELD(temp_t2, s8 *, 0xB);
            if (temp_a1 >= 0) {
                M2C_FIELD(((temp_a1 * 0x14) + arg0), s8 *, 0xC3B) = temp_a0_4;
            } else {
                M2C_FIELD(arg0, s8 *, 0xEB8) = temp_a0_4;
            }
            if (temp_a0_4 < 0) {
                M2C_FIELD(arg0, s8 *, 0xEB9) = temp_a1;
            } else {
                M2C_FIELD(((temp_a0_4 * 0x14) + arg0), s8 *, 0xC3A) = temp_a1;
            }
            M2C_FIELD(((var_t5 * 0x14) + arg0), s8 *, 0xC38) = 0;
            var_a2_2 = var_t5;
            var_t1_2 = var_t5 * 4;
block_25:
            var_v0 = var_a2_2;
            temp_v1_4 = (var_t1_2 + var_a2_2) * 4;
            temp_a1_2 = arg0 + (temp_v1_4 + 0xC30);
            M2C_FIELD(temp_a1_2, s32 *, 0x14) = 0;
            M2C_FIELD((temp_v1_4 + arg0), s32 *, 0xC48) = 0;
            M2C_FIELD(temp_a1_2, s8 *, 9) = 0;
        }
    }
    return var_v0;
}
void func_004AAAF0(void *arg0) {
    s32 temp_a2_2;
    s32 temp_v0_2;
    s32 var_t5;
    s32 var_v0;
    s32 var_v0_2;
    s8 temp_a0;
    s8 temp_a0_3;
    s8 temp_a1;
    s8 temp_t4;
    s8 temp_v1;
    s8 temp_v1_2;
    s8 var_t0;
    s8 var_t3;
    u8 temp_t6;
    void *temp_a0_2;
    void *temp_a2;
    void *temp_t1;
    void *temp_t1_2;
    void *temp_t2;
    void *temp_v0;
    void *temp_v0_3;
    void *temp_v0_4;

    var_t3 = M2C_FIELD(arg0, s8 *, 0xEBC);
    temp_v0 = arg0 + ((var_t3 * 0x14) + 0xC30);
    temp_a0 = M2C_FIELD(temp_v0, s8 *, 0xA);
    temp_v1 = M2C_FIELD(temp_v0, s8 *, 0xB);
    if (temp_a0 >= 0) {
        M2C_FIELD(((temp_a0 * 0x14) + arg0), s8 *, 0xC3B) = temp_v1;
    } else {
        M2C_FIELD(arg0, s8 *, 0xEBC) = temp_v1;
    }
    if (temp_v1 >= 0) {
        M2C_FIELD(((temp_v1 * 0x14) + arg0), s8 *, 0xC3A) = temp_a0;
    } else {
        M2C_FIELD(arg0, s8 *, 0xEBD) = temp_a0;
    }
    temp_t1 = arg0 + ((var_t3 * 0x14) + 0xC30);
    M2C_FIELD(temp_t1, s8 *, 8) = 0;
    var_t5 = var_t3 * 4;
    var_t0 = M2C_FIELD(temp_t1, s8 *, 0xC);
    temp_t4 = M2C_FIELD(temp_t1, s8 *, 0xD);
    if (var_t0 >= 0) {
        temp_a2 = arg0 + ((var_t0 * 0x14) + 0xC30);
        if (M2C_FIELD(temp_a2, u8 *, 8) == 1) {
            M2C_FIELD(temp_a2, s8 *, 0xD) = temp_t4;
            M2C_FIELD(temp_a2, u16 *, 0xE) = (u16) (M2C_FIELD(temp_a2, u16 *, 0xE) + M2C_FIELD(temp_t1, u16 *, 0xE));
            if (temp_t4 >= 0) {
                M2C_FIELD(((temp_t4 * 0x14) + arg0), s8 *, 0xC3C) = var_t0;
            }
            M2C_FIELD(temp_t1, u8 *, 0xB) = (u8) M2C_FIELD(arg0, u8 *, 0xEBF);
            M2C_FIELD(arg0, u8 *, 0xEBF) = (u8) var_t3;
            var_t3 = var_t0;
            var_t5 = var_t3 * 4;
            var_t0 = M2C_FIELD(temp_a2, s8 *, 0xC);
        }
    }
    if (temp_t4 >= 0) {
        temp_a2_2 = (temp_t4 * 0x14) + 0xC30;
        temp_t1_2 = arg0 + temp_a2_2;
        temp_t6 = M2C_FIELD(temp_t1_2, u8 *, 8);
        var_v0 = var_t5 + var_t3;
        if (temp_t6 == 1) {
            temp_a0_2 = arg0 + 0x10;
            temp_v0_2 = (var_v0 * 4) + 0xC30;
            temp_t2 = arg0 + temp_v0_2;
            M2C_FIELD(temp_t1_2, u16 *, 0xE) = (u16) (M2C_FIELD(temp_t1_2, u16 *, 0xE) + M2C_FIELD(temp_t2, u16 *, 0xE));
            *(s32 *)(temp_a0_2 + temp_a2_2) = *(s32 *)(temp_a0_2 + temp_v0_2);
            M2C_FIELD(temp_t1_2, s8 *, 0xC) = var_t0;
            if (var_t0 >= 0) {
                M2C_FIELD(((var_t0 * 0x14) + arg0), s8 *, 0xC3D) = temp_t4;
            }
            var_v0_2 = var_t5 + var_t3;
            if (M2C_FIELD(temp_t2, u8 *, 8) == temp_t6) {
                temp_a0_3 = M2C_FIELD(temp_t2, s8 *, 0xA);
                temp_v1_2 = M2C_FIELD(temp_t2, s8 *, 0xB);
                if (temp_a0_3 >= 0) {
                    M2C_FIELD(((temp_a0_3 * 0x14) + arg0), s8 *, 0xC3B) = temp_v1_2;
                } else {
                    M2C_FIELD(arg0, s8 *, 0xEB8) = temp_v1_2;
                }
                if (temp_v1_2 >= 0) {
                    M2C_FIELD(((temp_v1_2 * 0x14) + arg0), s8 *, 0xC3A) = temp_a0_3;
                } else {
                    M2C_FIELD(arg0, s8 *, 0xEB9) = temp_a0_3;
                }
                M2C_FIELD((((var_t5 + var_t3) * 4) + arg0), s8 *, 0xC38) = 0;
                var_v0_2 = var_t5 + var_t3;
            }
            M2C_FIELD(((var_v0_2 * 4) + arg0), u8 *, 0xC3B) = (u8) M2C_FIELD(arg0, u8 *, 0xEBF);
            M2C_FIELD(arg0, u8 *, 0xEBF) = (u8) var_t3;
            var_t3 = temp_t4;
            var_t5 = var_t3 * 4;
            goto block_25;
        }
    } else {
block_25:
        var_v0 = var_t5 + var_t3;
    }
    if (M2C_FIELD(((var_v0 * 4) + arg0), u8 *, 0xC38) == 0) {
        temp_a1 = M2C_FIELD(arg0, s8 *, 0xEB9);
        if (temp_a1 < 0) {
            M2C_FIELD(arg0, s8 *, 0xEB8) = var_t3;
        } else {
            M2C_FIELD(((temp_a1 * 0x14) + arg0), s8 *, 0xC3B) = var_t3;
        }
        temp_v0_3 = arg0 + (((var_t5 + var_t3) * 4) + 0xC30);
        M2C_FIELD(temp_v0_3, s8 *, 0xA) = temp_a1;
        M2C_FIELD(temp_v0_3, s8 *, 0xB) = -1;
        M2C_FIELD(arg0, s8 *, 0xEB9) = var_t3;
        M2C_FIELD(temp_v0_3, s8 *, 8) = 1;
    }
    temp_v0_4 = ((var_t5 + var_t3) * 4) + arg0;
    if ((s32) M2C_FIELD(arg0, u16 *, 0xEC0) < M2C_FIELD(temp_v0_4, s16 *, 0xC3E)) {
        M2C_FIELD(arg0, u16 *, 0xEC0) = (u16) M2C_FIELD(temp_v0_4, s16 *, 0xC3E);
    }
}
