// func_002BD068: adds a per-axis delta (degrees) to an object's three rotation angles and wraps
// each back into 0..360. Written from the EE code (FPU compare loops the recompiler skips); it
// linked as a stub, so nothing using it turned.
float *func_0021A850(void *);

void angle_add_wrap(char *self, const float *delta) __asm__("_func_002BD068");
void angle_add_wrap(char *self, const float *delta)
{
    float *angle = func_0021A850(self + 0xA0);
    int i;
    for (i = 0; i < 3; i++)
    {
        float a;
        if (delta[i] == 0.0f)
            continue;
        a = angle[i] + delta[i];
        while (a < 0.0f)
            a += 360.0f;
        while (a > 360.0f)
            a -= 360.0f;
        angle[i] = a;
    }
}
