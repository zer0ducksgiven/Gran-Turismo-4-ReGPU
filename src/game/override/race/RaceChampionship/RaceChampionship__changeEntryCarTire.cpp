#include "types.h"

struct Struct_00449D58 {
    s64 unk0;
    s32 unk8;
    s32 unkC;
    void *unk10;
} __attribute__((aligned(8)));

struct List {
    s32 n;
    s32 pad4;
    char **items;
};

struct Ctx {
    char pad0[0x60];
    struct List *list;
    char pad64[0xC];
    void *p70;
};

struct Race {
    char pad0[0x6C];
    struct Ctx *ctx;
};

extern "C" long long func_004454C0(void *arg0); /* GT4 port: 64-bit car code */
extern "C" s32 func_004462E0(void *arg0);
extern "C" s32 func_00446320(void *arg0);
extern "C" void func_004468F8(void *arg0, long long arg1);
extern "C" s32 SPEC_DATABASE__RaceSpec__getCourseType(void *arg0);
extern "C" void func_00449D58(struct Struct_00449D58 *arg0);
extern "C" void func_00449D78(struct Struct_00449D58 *arg0, s32 arg1);
extern "C" s32 func_00449E10(struct Struct_00449D58 *arg0, long long arg1);
/* GT4 port: the tire id is 64 bits (table in the high word, which func_004468F8 switches on) */
extern "C" long long func_0044A048(struct Struct_00449D58 *arg0, long long arg1, s32 arg2);

extern "C" void RaceChampionship__changeEntryCarTire(struct Race *self) {
    struct Ctx *ctx = self->ctx;
    s32 r = SPEC_DATABASE__RaceSpec__getCourseType(ctx->p70);
    s32 mode;
    s32 i;
    s32 n;
    struct { struct Struct_00449D58 v; char pad[96]; } t__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    struct Struct_00449D58 &t = t__gt4buf.v;

    if (r == 0) {
        return;
    }
    mode = -1;
    switch (r) {
    case 2:
        mode = 0xB;
        break;
    case 3:
        mode = 0xC;
        break;
    }
    if (mode == -1) {
        return;
    }
    n = ctx->list->n;
    func_00449D58(&t);
    for (i = 0; i < n; i++) {
        void *e = ctx->list->items[i] + 0x20;
        s32 a = func_004462E0(e);
        s32 b = func_00446320(e);
        if (a != mode || b != mode) {
            if (func_00449E10(&t, func_004454C0(e)) != 0) {
                long long v = func_0044A048(&t, 0x19, mode);
                if (v != -1) {
                    func_004468F8(e, v);
                }
                long long w = func_0044A048(&t, 0x1A, mode);
                if (w != -1) {
                    func_004468F8(e, w);
                }
            }
        }
    }
    func_00449D78(&t, 2);
}
