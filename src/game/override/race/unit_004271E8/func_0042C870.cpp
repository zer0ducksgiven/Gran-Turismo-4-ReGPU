/* GT4 port: a motion-target vtable method, called as fn(this, x, y, z) (func_0042B440 op 5); on the EE
 * `this` is in a0 and x y z in f12..f14, which 0042C870 hands untouched to func_004A7844 (translate).
 * Decompiled without `this`, the floats arrived one slot late: translate got (this, x, y). */
extern "C" void func_004A7844(float, float, float);
extern "C" void func_0042C870(void *self, float x, float y, float z) { func_004A7844(x, y, z); }
