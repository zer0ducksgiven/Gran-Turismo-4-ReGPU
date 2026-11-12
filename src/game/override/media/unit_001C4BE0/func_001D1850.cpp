/* Thin wrapper: returns func_0054B9F0(the field at +4 of the object). One of a run of such wrappers (func_001D1708..func_001D1868), each around a different callee; purpose unknown. */
typedef int s32;

struct Obj {
    char pad0[4];
    s32 unk4;
};

extern "C" s32 func_0054B9F0(s32 self, int, int, int);

extern "C" s32 func_001D1850(Obj *self, int gt4_p1 = 0, int gt4_p2 = 0, int gt4_p3 = 0)
{
    return func_0054B9F0(self->unk4, gt4_p1, gt4_p2, gt4_p3);
}
