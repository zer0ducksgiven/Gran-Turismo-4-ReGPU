/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Ctx { char pad[0x6E14]; void *anim; };
struct Slot {
    char pad[0x10];
    unsigned short loop : 1;
    unsigned short reverse : 1;
};
extern "C" void *func_00479830(Slot *s, Ctx *c);
extern "C" void func_00473820(void *anim, void *target, float t);

extern "C" void func_00479850(Slot *s, Ctx *c, float t)
{
    func_00473820(c->anim, func_00479830(s, c), t); /* MIPS: a2/a3 (loop, reverse) are set but unread by the callee; f12=t */
}
