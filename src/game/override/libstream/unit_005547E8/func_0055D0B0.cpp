/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Context {
    void *result;
    void *key;
    int depth;
};

/* Port: the voice mask is 64 bits (one bit per SDDRV voice item, 46 of them; the EE loads it with
   ld). As an unsigned long it was cut to 32 bits on this target, so the pop never found the free
   core-1 items 32-45; the steal walk then re-keyed them while they were still on the free list,
   and their end (ENVX back to 0, func_0055D890) pushed them a second time: a cycle that
   func_0055C758 walked forever once the SPU2 reported real envelopes. */
struct Index {
    void *root;
    int pad4;
    unsigned long long hash;
};

extern "C" void *func_0055C758(void *root, long long hash);
extern "C" void func_0055C9A0(void *root, Index *self, int (*visit)(void *, Context *), Context *ctx,
                              int (*leave)(void *, Context *));
extern "C" int func_0055D070(void *node, Context *ctx);
extern "C" int func_0055D028(void *node, Context *ctx);

extern "C" void *func_0055D0B0(Index *self, void *key)
{
    void *r = func_0055C758(self->root, (long long)self->hash);
    if (r != 0)
        return r;
    struct { Context v; char pad[48]; } ctx__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Context &ctx = ctx__gt4buf.v;
    ctx.key = key;
    ctx.result = 0;
    ctx.depth = 0;
    func_0055C9A0(self->root, self, func_0055D070, &ctx, func_0055D028);
    return ctx.result;
}
