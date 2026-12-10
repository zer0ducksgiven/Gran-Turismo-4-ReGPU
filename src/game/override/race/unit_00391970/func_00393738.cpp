/* compiler: ee-gcc2.96-no-strict-aliasing */
/* A car icon slot's destructor: frees its image buffer (icon at +0, small icon at +0x3000).
   GT4 port: grid > 6 cars: the race's first slot also lets go the extra slots (CarIconMaker__render) */
struct Pair { void *a; void *b; };
extern "C" void gt4_icon_buffer_free(int p); /* runtime/grid_ext.c: the game heap free */
extern "C" void func_005C1628(void *arg0);
extern "C" void gt4_icon_pairs_release(void *base);
extern "C" void func_00393738(Pair *self, int flags) {
    gt4_icon_pairs_release(self);
    gt4_icon_buffer_free((int)self->a);
    if (flags & 1)
        func_005C1628(self);
}
