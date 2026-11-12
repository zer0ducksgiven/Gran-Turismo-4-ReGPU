/* Thin wrapper: returns func_0054AEF8(the field at +4 of the object). One of a run of such wrappers (func_001D1708..func_001D1868), each around a different callee; purpose unknown. */
typedef int s32;

struct Obj {
    char pad0[4];
    s32 unk4;
};

extern "C" s32 func_0054AEF8(s32 self, int);

extern "C" s32 func_001D17C0(Obj *self, int gt4_p1 = 0)
{
    return func_0054AEF8(self->unk4, gt4_p1);
}
