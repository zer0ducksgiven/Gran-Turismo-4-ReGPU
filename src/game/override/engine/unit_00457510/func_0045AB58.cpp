struct Obj1 {
    char pad[0x2DC];
    int bufIndex;
};
extern "C" void *func_00459470(void *out, const void *a, const void *b, float t);

/* port: f12 (the lerp time) passes through untouched; the decomp dropped it */
extern "C" void *func_0045AB58(void *arg0, Obj1 *arg1, int arg2, float t) {
    char *base = (char *)arg1;
    int b = arg1->bufIndex;
    char *cur = base + b * 0x16C + arg2 * 0x34 + 0x4C;
    char *other = base + (1 - b) * 0x16C + arg2 * 0x34 + 0x4C;
    func_00459470(arg0, other, cur, t);
    return arg0;
}
