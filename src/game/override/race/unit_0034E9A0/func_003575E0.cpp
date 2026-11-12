static inline float fsqrt(float x) {
    float r;
    (r) = __builtin_sqrtf(x);
    return r;
}

extern "C" float func_0057D118(float, float);

/* Returns $f0 (0003575E0 asm: $f0 = 0 unless the tail call to func_0057D118 runs); the callers read it as f32. */
extern "C" float func_003575E0(float *out, float x, float y) {
    float d = fsqrt(y * y + x * x);
    if (d >= 0x1.638e36p+1f) {
        d = 1.0f;
    } else if (d <= 0x1.1c71c6p-2f) {
        d = 0.0f;
    } else {
        d = (d - 0x1.1c71c6p-2f) * 0x1.99999ep-2f;
    }
    *out = d;
    if (d != 0.0f) {
        return func_0057D118(-y, x);
    }
    return 0.0f;
}
