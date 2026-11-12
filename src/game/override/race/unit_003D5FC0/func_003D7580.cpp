typedef int s32;

struct Obj {
    char pad0[4];
    s32 unk4;
};

extern "C" float func_003446A0(s32 arg0);

extern "C" float func_003D7580(Obj *arg0)
{
    return func_003446A0(arg0->unk4);
}
