/* The replay data factory: a new object of kind 'R', 'B', 'D' (the demos), 'F' or 'P'.
   GT4 port: the decomp writes these as C++ classes, and gcc 2.96 put their vptr after the
   root's 0x4C data bytes (at +0x4C). A native compile puts it at +0, so the kind's vtable
   went to +0, the members shifted, and +0x4C kept the abstract root vtable from
   func_001CBFE0: the first virtual call reached __pure_virtual and the game aborted (opening
   Replay Theater > Demo). Built here word for word as on the EE. */
extern "C" void *exception__structor_0(unsigned int); /* operator new */
extern "C" void func_001CBFE0(void *);                  /* the root's constructor */
extern "C" char D_006611F0[]; /* vtable of the common base */
extern "C" char D_00660FC0[]; /* 'R' */
extern "C" char D_00660EA8[]; /* 'B' */
extern "C" char D_00661EC0[]; /* 'D' */
extern "C" char D_00661860[]; /* 'F' */
extern "C" char D_00661758[]; /* 'P' */

/* the base's vector at +0x50 (its first word, the allocator, is left alone) */
static void clear_vector(char *v)
{
    *(int *)(v + 0x4) = 0;
    *(int *)(v + 0x8) = 0;
    *(int *)(v + 0xC) = 0;
}

extern "C" void *func_001D3800(int kind)
{
    char *vt;
    unsigned int size = 0x150;
    switch (kind) {
    case 'R': vt = D_00660FC0; break;
    case 'B': vt = D_00660EA8; break;
    case 'D': vt = D_00661EC0; break;
    case 'F': vt = D_00661860; break;
    case 'P': vt = D_00661758; size = 0x160; break;
    default: return 0;
    }
    char *o = (char *)exception__structor_0(size);
    func_001CBFE0(o);
    *(char **)(o + 0x4C) = D_006611F0;
    clear_vector(o + 0x50);
    *(char **)(o + 0x4C) = vt;
    *(int *)(o + 0x60) = 0;
    if (kind == 'P')
        clear_vector(o + 0x150);
    return o;
}
