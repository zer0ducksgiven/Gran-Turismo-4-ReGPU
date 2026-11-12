/* Override: mLocalizedText::mLocalizedText() (0x2B6F00). The decomp's C++ class gets clang's vtable
   layout (vptr at +0); the game's objects carry gcc 2.96's at +4. From the asm: RefCounter base
   ctor, vtable 0x66E840 at +4, two empty strings at +8 and +0xC. */
struct Rep { int len, cap, ref, sel; };
extern Rep D_00659FA8;
extern "C" char *func_005C2560(Rep *);
extern "C" void func_00328420(void *self);
extern char D_0066E840[];

static inline char *empty_str() {
    Rep *r = &D_00659FA8;
    if (r->sel) return func_005C2560(r);
    r->ref++;
    return (char *)(r + 1);
}

extern "C" void func_002B6F00(char *self) __asm__("_func_002B6F00");
extern "C" void func_002B6F00(char *self)
{
    func_00328420(self);
    *(char **)(self + 4) = D_0066E840;
    *(char **)(self + 8) = empty_str();
    *(char **)(self + 0xC) = empty_str();
}
