extern "C" void Oscillator__update(char *, float);

/* port: the MIPS leaves f12 (the frame time) untouched for the callee; the decomp dropped it */
extern "C" void func_003BEE58(char *arg0, float t)
{
    Oscillator__update(arg0 + 0x48, t);
}
