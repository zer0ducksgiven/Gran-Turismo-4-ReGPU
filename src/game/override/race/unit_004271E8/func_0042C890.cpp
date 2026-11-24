/* GT4 port: a motion-target vtable method, called as fn(this, angle) (func_0042B440 ops 6-8); without
 * `this` the angle read the object pointer. Radians to degrees as 0042C890 does (mul.s by 57.29578). */
extern "C" void func_004A7988(float);
extern "C" void func_0042C890(void *self, float a) { func_004A7988(a * 57.29578f); }
