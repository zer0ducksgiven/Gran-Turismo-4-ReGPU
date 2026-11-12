/* 0x4B0BD8: the device's event hook: calls virtual slot 25 (a 24-byte struct returned through a
 * hidden first argument) and copies 20 bytes of it to the handle's state at +0x84. The upstream
 * source gave the result 20 bytes, so the callee's 24-byte store spilled into a neighbouring local. */
struct State {
    int v[5];
};
struct Target {
    char pad0[0x84];
    State state;
};
struct VEntry {
    short delta;
    short index;
    void *(*fn)(void *out, void *self, Target *t);
};
struct Obj {
    char pad0[0xA4];
    VEntry *vt;
};
extern "C" void func_004B0BD8(Obj *self, Target *t)
{
    VEntry *e = &self->vt[25];
    int buf[8];
    e->fn(buf, (char *)self + e->delta, t);
    for (int i = 0; i < 5; i++)
        t->state.v[i] = buf[i];
}
