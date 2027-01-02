/* MRenderContext.finish: ends the menu project of this context.
 * GT4 port: co-op: an event's page that ended with Start stays (faded out) until the other player is there
 * (runtime/coop_menu.c). */
#include "types.h"

struct Inner {
    char pad0[0x10];
    s32 unk10;
};

struct Buf00109C40 {
    struct Inner *ptr;
    char pad4[0xC];
};

extern "C" s32 func_0022AD20(struct Buf00109C40 *arg0, int);
extern "C" void func_00251C08(s32 arg0);
extern "C" void func_0022ACC8(struct Buf00109C40 *arg0, s32 arg1);
extern "C" int gt4_coop_finish(s32 context);

extern "C" void MRenderContext__finish(int gt4_p0 = 0, int gt4_p1 = 0) {
    struct { struct Buf00109C40 v; char pad[32]; } buf__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    struct Buf00109C40 &buf = buf__gt4buf.v;
    struct Inner *p;

    func_0022AD20(&buf, gt4_p1);
    p = buf.ptr;
    if (!gt4_coop_finish(p->unk10))
        func_00251C08(p->unk10);
    func_0022ACC8(&buf, 2);
}
