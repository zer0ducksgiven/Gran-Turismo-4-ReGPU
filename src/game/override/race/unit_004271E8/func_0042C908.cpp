/* GT4 port: a motion-target vtable method, called as fn(this, x, y, z) (func_0042B440 op 9); 0042C908 hands
 * f12..f14 to func_004A7890 (scale rows). Without `this` the scale was (this, x, y). */
extern "C" void func_004A7890(float, float, float);
extern "C" void func_0042C908(void *self, float x, float y, float z) { func_004A7890(x, y, z); }
