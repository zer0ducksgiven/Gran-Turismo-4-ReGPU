/* port: the uniform range draw of the stage-3 MT generator. The MIPS never touches a0, so the caller's
   a0 (its generator, func_003323B0's r) passes straight through to func_00579548; the decomp's
   (f32, f32) dropped it and natively func_00579548 read a stray stack word (photo shutter crash). */
typedef float f32;
extern "C" f32 func_00579548(void *rng);
extern "C" f32 func_005795A0(void *rng, f32 fparg0, f32 fparg1) {
    return ((fparg1 - fparg0) * func_00579548(rng)) + fparg0;
}
