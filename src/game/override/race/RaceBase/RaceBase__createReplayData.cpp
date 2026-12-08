/* compiler: ee-gcc2.96-no-strict-aliasing */
/* RaceBase::createReplayData(): fills the replay file header from the race information and the
 * state of every entered car. GT4 port: the decomp's C with its two virtual calls written out (the
 * course name, slot +0x220, and the extra block at +0x148, slot +0xE0, as the recompiled code
 * makes them), so the bigger grid option can bound the car loop: the header holds eight cars
 * (cars[8] ends where the input records start), and a race of more wrote past it. */
#include "grid_ext.h"
typedef int s32;
typedef unsigned int u32;
typedef unsigned char u8;
typedef long long s64;

extern "C" void *memset(void *, int, unsigned int) __asm__("_func_005A48D8");
extern "C" char *func_005A609C(char *, const char *); /* strcpy */
extern "C" u32 func_003BBB60(void *param, s32 index);  /* CarParameter::getColor */

struct CarState {
    s64 d[0x2F];
};
struct CarSetting {
    s32 w[8];
};
struct CarParameter {
    char pad0[0x10];
    s32 code;
};
struct Car {
    char pad0[0x20];
    CarState state;       /* 0x20 */
    s32 m198;
    char pad19C[4];
    CarParameter param;   /* 0x1A0 */
    char pad1B4[0x3290];
    s32 m3444;
    s32 option[6];        /* 0x3448 */
    char pad3460[8];
    CarSetting setting;   /* 0x3468 */
};
struct CarList {
    s32 count;
    s32 pad4;
    Car **cars;
};
struct RaceHeader {
    s32 w[0x18];
};
struct RaceInformation {
    RaceHeader header;
    CarList *entries;     /* 0x60 */
    s32 pad64;
    s64 m68;
    s64 m70;
    s64 m78;
};

struct ReplayCar {
    CarState state;
    CarSetting setting;   /* 0x178 */
    s32 m198;
    s32 m19C;
    u8 option[6];         /* 0x1A0 */
    char pad1A6[0x82];
};
struct ReplayData {
    s32 size;
    u32 magic;
    s32 version;
    s32 mC;
    char course[0x40];    /* 0x10 */
    RaceHeader header;    /* 0x50 */
    s64 mB0;
    s64 mB8;
    s32 carCode;          /* 0xC0 */
    u32 carColor;
    char mC8[0x80];
    char m148[0x810];
    s32 count;            /* 0x958 */
    s32 pad95C;
    ReplayCar cars[8];    /* 0x960 */
    s32 m1AA0;
};

struct VEntry { short delta, index; void *fn; };
struct RaceBase {
    char pad0[0x64];
    char *vtbl;             /* 0x64 */
    s32 pad68;
    RaceInformation *info;  /* 0x6C */
    char pad70[0xC54];
    s32 mCC4;
};

static inline VEntry *slot(RaceBase *self, int off) { return (VEntry *)(self->vtbl + off); }

extern "C" void RaceBase__createReplayData(RaceBase *self, ReplayData *r) {
    memset(r->course, 0, sizeof(r->course));
    memset(r->cars, 0, sizeof(r->cars));
    memset(r->mC8, 0, sizeof(r->mC8));
    r->size = 0x1AA4; /* file size: the struct without its tail padding */
    r->magic = 0x4D345447;
    r->version = 0x40000;
    r->mC = self->mCC4;
    {
        VEntry *e = slot(self, 0x220);
        func_005A609C(r->course, ((const char *(*)(char *))e->fn)((char *)self + e->delta));
    }
    RaceInformation *ri = self->info;
    r->header = ri->header;
    r->mB0 = ri->m68;
    r->mB8 = ri->m78;
    CarParameter *param = &ri->entries->cars[0]->param;
    r->carCode = param->code;
    r->carColor = func_003BBB60(param, -1);
    {
        VEntry *e = slot(self, 0xE0);
        ((void (*)(char *, char *))e->fn)((char *)self + e->delta, r->m148);
    }
    s32 n = ri->entries->count;
    if (n > 8 && gt4_grid_on()) /* GT4 port: grid > 8 cars: the header has room for eight */
        n = 8;
    r->count = n;
    for (s32 i = 0; i < r->count; i++) {
        Car *car = ri->entries->cars[i];
        ReplayCar &rc = r->cars[i];
        rc.state = car->state;
        rc.setting = car->setting;
        rc.m198 = car->m198;
        rc.m19C = car->m3444;
        for (int k = 0; k < 6; k++)
            rc.option[k] = (u8)car->option[k];
    }
    r->m1AA0 = 0;
}
