/* ModelSet2::Callback::LOD(float): MIPS is a tail call `j func_00454FB0` with a0 = this, f12 = the
 * projected size, and v0 (the level) passing straight through. The decomp's void/no-arg draft took
 * neither the float nor returned the level, so every model whose callback is this default (RaceCourse:
 * the crowd models) got a garbage size and the lowest level of detail at any distance. */
extern int func_00454FB0(float);
int func_004574E0(void *self, float d)
{
    (void)self;
    return func_00454FB0(d);
}
