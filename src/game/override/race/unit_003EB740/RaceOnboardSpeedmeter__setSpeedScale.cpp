#include "types.h"

struct Obj {
    char pad0[0x24];
    s32 f24;
};

struct ScaleRow {
    u32 limit; /* float bits */
    f32 scale;
    s32 texture;
};

extern ScaleRow D_006A3C50[];
extern ScaleRow D_006A3C88[];

extern "C" void RaceDisplayObjectBase__selectTexture(Obj *arg0, s32 arg1);
extern "C" void RaceMeterBase__setScale(Obj *arg0, f32 fparg0, f32 fparg1);

/* port: each table ends with a 0x7FFFFFFF limit, the EE's largest float. On x86 that is a NaN,
   so `speed <= limit` failed for any car past 160 mph / 240 km/h: no dial texture was picked
   and the scale stayed 0, leaving the onboard speedometer with no face or needle. */
static inline f32 ee_limit(u32 bits) {
    if ((bits & 0x7F800000u) == 0x7F800000u)
        bits = (bits & 0x80000000u) | 0x7F7FFFFFu;
    union { u32 u; f32 f; } v;
    v.u = bits;
    return v.f;
}

extern "C" void RaceOnboardSpeedmeter__setSpeedScale(Obj *arg0, s32 arg1, f32 fparg0) {
    f32 f20 = 0.0f;
    ScaleRow *rows = arg1 != 0 ? D_006A3C50 : D_006A3C88;
    s32 count = arg1 != 0 ? 3 : 4;

    for (s32 n = 0; n < count; n++) {
        if (fparg0 <= ee_limit(rows[n].limit)) {
            f20 = rows[n].scale;
            RaceDisplayObjectBase__selectTexture(arg0, rows[n].texture);
            break;
        }
    }

    RaceMeterBase__setScale(arg0, 0.0f, f20);
    arg0->f24 = 0;
}
