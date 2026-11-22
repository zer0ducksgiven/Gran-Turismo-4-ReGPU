/* compiler: ee-gcc2.96-no-strict-aliasing */
struct RaceIndicatorLayout {
    char pad0[0x18];
    char oscillator[0x20];
};

extern "C" void Oscillator__update(void *arg0, float t);

/* port: the MIPS leaves f12 (the frame time) untouched for the callee; the decomp dropped it */
extern "C" void RaceIndicator__virtual_09(RaceIndicatorLayout *arg0, float t) {
    Oscillator__update(arg0->oscillator, t);
}
