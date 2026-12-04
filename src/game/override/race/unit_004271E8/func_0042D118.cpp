/* compiler: ee-gcc2.96-no-strict-aliasing */
/* GT4 port: a model light's specular colour (func_005CA7C0), as GT Auto's scene script sets it.
 * On the EE the virtual call passes the floats through: f12.. still hold them at the jalr. The
 * decomp dropped them, so the setter read stack garbage: a heap pointer for red and the real
 * values one lane late. The car and the mechanic came out cyan and green. */
struct VE { short adj; short pad; void (*fn)(void *, int, float, float, float, float); };
struct VT { char pad[0x18]; VE e8; };
struct Sub { VT *vt; };
struct Obj { char pad[0xC]; int flag[8]; Sub *sub; };
extern "C" int func_0042CE98(int, float, float, float, float) throw() __attribute__((const));
extern "C" void func_004A1638(int);
extern "C" void func_004A5BF8(int, int, void *);
extern "C" void func_0042D118(Obj *o, int sel, float a, float b, float c, float d) {
    unsigned idx = sel & 0xFF;
    if (idx < 8) {
        Sub *s = o->sub;
        if (s) {
            VE *e = &s->vt->e8;
            e->fn((char *)s + e->adj, idx, a, b, c, d);
        } else {
            float v[4];
            v[0] = a; v[1] = b; v[2] = c; v[3] = d;
            int h = func_0042CE98(idx, a, b, c, d);
            int off = idx * 4;
            int *flags = (int *)((char *)o + 0xC);
            int *p = (int *)((char *)flags + off);
            if (*p == 0) {
                func_004A1638(h);
                *p = 1;
            }
            func_004A5BF8(h, 4, v);
        }
    }
}
