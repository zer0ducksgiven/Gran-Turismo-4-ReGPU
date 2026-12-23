/* The sun's disc in the sky (the course scene's flag 0x400); its rays are func_003985A0's. */
#include "types.h"
#include "rygar.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);
#include "m2c_macros.h"

M2C_UNK func_00398438(void *, f32, f32); /* MIPS: a0 = vec, f12/f13 only; a1..a3/t0..t3 are never read by the callee */
M2C_UNK func_003B83E0(s32, void *, f32, f32, f32, f32, f32); /* extern */

void func_00398650(void *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6, s32 arg7) {
    struct StackFrame_00398650 { f32 sp0; f32 sp4; f32 sp8; s8 pad0[0x4]; } sp_;

    const f32 sun = gt4_rygar_weather_sun(); /* GT4 port: none at night or behind the weather */

    if ((M2C_FIELD(arg0, s32 *, 0x10) & 0x400) && sun > 0) {
        func_00398438(((s8 *)&sp_), M2C_FIELD(arg0, f32 *, 0x9DC), M2C_FIELD(arg0, f32 *, 0x9E0));
        sp_.sp0 *= 0x1.4000000000000p+3f;
        sp_.sp4 *= 0x1.4000000000000p+3f;
        sp_.sp8 *= 0x1.4000000000000p+3f;
        func_003B83E0(arg1, ((s8 *)&sp_), M2C_FIELD(arg0, f32 *, 0x9C0) * sun, M2C_FIELD(arg0, f32 *, 0x9C4) * sun, M2C_FIELD(arg0, f32 *, 0x9C8) * sun, M2C_FIELD(arg0, f32 *, 0x9D8), M2C_FIELD(arg0, f32 *, 0x9D4) * 0x1.4000000000000p+3f);
    }
}
