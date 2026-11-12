typedef int s32;

struct Obj {
    char pad[0x7C];
    s32 unk7C;
};

extern "C" int func_0056F940(void *arg0, s32 arg1, s32 arg2, s32 arg3);

extern "C" int func_004EFA18(Obj *arg0, s32 arg1, s32 arg2) {
    return func_0056F940((char *)arg0 + 4, arg0->unk7C, arg1, arg2);
}
