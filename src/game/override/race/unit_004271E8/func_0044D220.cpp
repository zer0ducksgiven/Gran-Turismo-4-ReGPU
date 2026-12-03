typedef int s32;

/* GT4 port: a1 is still the output buffer at the slot-0x40 (save) jalr on the EE; the save
 * writes the serialised data there, then func_0044D2A8 checksums it. */
struct Obj_0044D220 {
public:
    void *gt4_vptr; /* GT4 port: gcc 2.9 virtual table pointer */
};

extern "C" void func_0044D2A8(void *p);

extern "C" s32 func_0044D220(Obj_0044D220 *arg0, void *arg1) {
    const char *e = (const char *)arg0->gt4_vptr + 64;
    s32 r = ((s32 (*)(void *, void *))(*(void *const *)(e + 4)))((char *)arg0 + *(const short *)e, arg1);
    func_0044D2A8(arg1);
    return r;
}
