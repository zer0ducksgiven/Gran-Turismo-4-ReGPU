#include "types.h"
#include "grid_ext.h"

struct Out {
    s32 type;
    s32 unk4;
    f32 value;
};

extern "C" void RaceDisplaySpeedEvent__decode(Out *out, u32 packed) {
    out->type = (s32)((packed & 0xF) | (gt4_grid_on() ? ((packed >> 18) & 7) << 4 : 0));
    out->value = (f32)((packed >> 4) & 0x3FFF) * 0x1.999998p-4f;
}
