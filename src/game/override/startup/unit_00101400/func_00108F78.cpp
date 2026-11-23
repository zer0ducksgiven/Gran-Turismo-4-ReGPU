extern "C" char gt4_vt_D_00659E80[] __asm__("_D_00659E80");
extern "C" void func_00109048(void *self, int value, float duration);
/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef int s32;
typedef float f32;

/* The root class (its constructor is func_00109658); the vptr sits after its 0x64 bytes. */
struct func_00109658 {
    char pad0[0x64];
    
    void *gt4_vptr; /* GT4 port: gcc 2.9 vtable pointer */
};

/* The base class, named after its constructor so that __13func_00101030 resolves. */
struct func_00101030 : func_00109658 {
    s32 m68;
    func_00101030();
    
};

/* No known name: named after its vtable (0x00659E80) so that _vt$10D_00659E80 resolves. */
struct D_00659E80 : func_00101030 {
    s32 *m6C;
    D_00659E80(s32 *args);
    
    /* GT4 port: func_00109048 is a plain function (self, value, duration); a member declaration resolved to an unimplemented mangled stub */
};

extern "C" D_00659E80 *D_006186F8;

D_00659E80::D_00659E80(s32 *args) : m6C(args) {
    gt4_vptr = (void *)gt4_vt_D_00659E80; /* GT4 port: this class's gcc 2.9 table */
    func_00109048(this, *args, 3.0f); /* MIPS: a0 = this, a1 = *args, f12 = 3.0f */
    m6C++;
    D_006186F8 = this;
}
