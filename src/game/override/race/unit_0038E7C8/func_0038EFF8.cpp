/* compiler: ee-gcc2.96-no-strict-aliasing */
/* A car's light goes to the renderer: a night course's lamps (count, one each 0x50), else the course's own lights, by how far the car is
 * out of the shade and how bright the road is there.
 * GT4 port: with Rygar Edition's sun the picture's shadows lie on the car too, so its light has the shade that these don't know of alone
 * (gt4_rygar_scene_car_sun); GT4's is the same as its shadow's. */
typedef int s32;

struct Sub {
    char pad0[0x38];
    float f38;
    char pad3C[0xEF0 - 0x3C];
    float fEF0[4];
};

struct Self {
    char pad0[0x230];
    s32 count;
    float light; /* GT4 port: (its lamps' own path uses the place) */
    s32 lamps;
    Sub *f23C;
    float shade; /* 1 out of the shade */
    float f244;
};

extern "C" void func_0038E7C8(float *out, float *in, float scale) throw();
extern "C" void func_00397E38(Sub *o);
extern "C" void func_00398210(Sub *o, float a, float b);
extern "C" void func_004A1638(s32 a);
extern "C" void func_004A5BF8(s32 a, s32 b, void *c);
extern "C" void func_004A5CC0(s32 a, void *b);
extern "C" void func_004AB040(s32 a);

extern "C" void func_0038EFF8(Self *self) {
    float tmp[4];
    const float inv = 1.0f / self->f23C->f38;
    func_0038E7C8(tmp, self->f23C->fEF0, inv);
    func_004A5CC0(0, tmp);
    if (self->lamps != 0) {
        s32 i = 0;
        for (; i < self->count; i++) {
            char *p = (char *)self + i * 0x50;
            func_004A1638(0x65 + i);
            func_004A5BF8(0x65 + i, 0xD, p);
            func_0038E7C8(tmp, (float *)(p + 0x10), inv);
            func_004A5BF8(0x65 + i, 0, tmp);
            func_0038E7C8(tmp, (float *)(p + 0x20), inv);
            func_004A5BF8(0x65 + i, 1, tmp);
            func_0038E7C8(tmp, (float *)(p + 0x30), inv);
            func_004A5BF8(0x65 + i, 4, tmp);
        }
        for (; i < 8; i++)
            func_004AB040(0x65 + i);
    } else {
        func_00398210(self->f23C, self->light, self->f244);
    }
    func_00397E38(self->f23C);
}
