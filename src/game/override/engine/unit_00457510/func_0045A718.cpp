struct Obj1 {
    char pad[0x2DC];
    int bufIndex;
};

extern "C" void *func_00459470(void *out, const void *a, const void *b, float t);

/* port: the lerp time is the caller's f12, passed through untouched (a3 = 0x16C is only a
   multiplier left in the register); the decomp dropped it */
extern "C" void *func_0045A718(void *arg0, Obj1 *arg1, int arg2, float t)
{
    char *base = (char *)arg1;
    int b = arg1->bufIndex;
    char *cur = base + b * 0x16C + 4 + (arg2 - 1);
    char *other = base + (1 - b) * 0x16C + 4 + (arg2 - 1);
    func_00459470(arg0, other, cur, t);
    return arg0;
}
