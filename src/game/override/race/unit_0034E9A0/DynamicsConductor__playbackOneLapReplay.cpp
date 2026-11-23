/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Gl { char p[0x84]; struct Gl2 *m84; };
struct Gl2 { char p[0xD54]; int mD54; };
struct Self {
public:
    Gl *m0;
    char pad[0xCBE5 - 4];
    signed char mCBE5;
    char pad2[0xF898 - 0xCBE6];
    unsigned mF898;
    char pad3[0x10140 - 0xF89C];
    void *gt4_vptr; /* GT4 port: gcc 2.9 virtual table pointer */
};
struct Pt { char p[2]; unsigned char m2; signed char m3; char q[8]; float mC; };
struct E7 { char p[0x440]; unsigned char m440; char q[0x4A4 - 0x441]; float m4A4; char r[0x614 - 0x4A8]; unsigned m614; };
struct E { char p[0xC]; struct E6 *m6; char q[0xF4]; E7 e7; };
struct E6 { char p[0xD4]; char m[0xFC]; int m1D0; };
extern "C" E *func_0034C190(Self *, int);
extern "C" Pt *func_00346A28(void *);
extern "C" int func_0033CF48(...);
extern "C" float func_00579398(float);
extern "C" void func_003F58B0(void *, void *, int, float);
extern "C" void Automobile__isDataLoggerActive(void *, int, int, float) throw(); // MIPS: a0=e a1=0 a2=m2, f12=f (f13/f14 set but not read)

extern "C" void DynamicsConductor__playbackOneLapReplay(Self *self, int idx) {
    E *e = func_0034C190(self, idx);
    E6 *s6 = e->m6;
    E7 *s7 = &e->e7;
    if (s6->m1D0 == 0) {
        int fp = 1;
        Pt *pt = func_00346A28(s6->m);
        if (func_0033CF48(self, idx) != 0) {
            fp = 0;
            self->mCBE5 = (signed char)(int)func_00579398(0x1.7eb85p+1f);
            self->m0->m84->mD54 = 1;
        }
        unsigned div = 3;
        float f = pt->mC;
        unsigned char m2 = pt->m2;
        unsigned pos = 100;
        pos -= m2;
        self->mF898 = 100;
        unsigned q = pos / div;
        int v = pt->m3 - 1;
        pos += v;
        ((void (*)(void *, unsigned char a, int b))(*(void *const *)(((const char *)(self)->gt4_vptr + 136) + 4)))((char *)(self) + *(const short *)((const char *)(self)->gt4_vptr + 136), s7->m440, v);
        q = pos / 3;
        func_003F58B0(s6, e, fp, f);
        s7->m614 = q;
        return Automobile__isDataLoggerActive(e, 0, m2, f);
    }
}
