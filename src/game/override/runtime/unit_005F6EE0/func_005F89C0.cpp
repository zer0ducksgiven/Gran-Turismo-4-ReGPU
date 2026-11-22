/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */
struct Obj;

extern "C" void Oscillator__setCycle(Obj *arg0, f32 fparg0, f32 fparg1);

extern "C" void func_005F89C0(char *arg0, f32 fparg0, f32 fparg1) {
    Oscillator__setCycle((Obj *)(arg0 + 0x44), fparg0, fparg1);
}
