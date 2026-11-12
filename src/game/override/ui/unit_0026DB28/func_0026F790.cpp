struct Vec4 {
    float x, y, z, w;
};

extern "C" void func_0026F630(void *self, float *x, float *y, float *z, float *w);

extern "C" void func_0026F790(void *self, Vec4 *a, Vec4 *b, int gt4_a3, int gt4_a4, int gt4_a5, int gt4_a6, int gt4_a7) {
    func_0026F630(self, &a->x, &a->y, &a->z, &a->w);
    func_0026F630(self, &b->x, &b->y, &b->z, &b->w);
}
