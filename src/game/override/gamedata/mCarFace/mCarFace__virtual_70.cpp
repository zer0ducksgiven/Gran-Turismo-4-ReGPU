/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Vec4 { float x, y, w, h; };
struct Obj;
struct Entry {
    short delta, index;
    void (*fn)(void *, void *, void *, Vec4 *, void *, void *, void *, int);
};
struct Obj { int x; Entry *vt; };
struct Self {
    char pad0[0xA0];
    char fA0[0x2C];
    int fCC;
    char fD0[0x68];
    char f138[0x164];
    int field29c;
    int field2a0;
    Obj *obj;
};
extern "C" void mWidget__virtual_70(void *, void *, int);
extern "C" float func_002313E0(void *);
extern "C" float func_00231400(void *);
extern "C" float mWidget__getWindowW(void *);
extern "C" float mWidget__getWindowH(void *);
extern "C" int func_00146598(void *); /* a garage car's label */
extern "C" int func_00147D80(void *);
extern "C" int func_00441248(int);
extern "C" signed char SPEC_DATABASE__CarEquipments__getVariationOrder(int);
extern "C" void func_00154BB8(void *);
extern "C" void func_001574E8(void *);
extern "C" int gt4_car_photo(unsigned face, const char *label, int colour, int ready); /* src/hal/rygar/car_photos.cpp */
extern "C" void gt4_car_photo_mark(int shot, int drawn); /* src/game/runtime/rygar_scene.c */
#define I(p,o) (*(int*)((char*)(p)+(o)))
#define F(p,o) (*(float*)((char*)(p)+(o)))
extern "C" void mCarFace__virtual_70(Self *self, void *arg1, int arg2) {
    Obj **holder = &self->obj;
    mWidget__virtual_70(self, arg1, 0);
    if (arg2 && *holder) {
        float x = func_002313E0(arg1);
        float y = func_00231400(arg1);
        float w = mWidget__getWindowW(self);
        float h = mWidget__getWindowH(self);
        Vec4 rect;
        rect.x = x;
        rect.y = y;
        rect.w = w;
        rect.h = h;
        Obj *obj = *holder;
        Entry *e = obj->vt + 58;
        /* GT4 port: a card of the used car dealer's or the Auction's that shows the car's photo: its car is drawn when one is
           taken of it, over the whole picture (hal/rygar/car_photos.h) */
        void *garage = *(void **)((char *)self + 0x2A8);
        if (w < 200.0f && garage) {
            const int shot = gt4_car_photo((unsigned)(unsigned long)self, (const char *)(unsigned long)(unsigned)func_00146598(garage),
                SPEC_DATABASE__CarEquipments__getVariationOrder(func_00441248(func_00147D80(garage))),
                I(obj, 0x174) && I(obj, 0x2A4) && !I(obj, 0x15C));
            if (shot == 0) {
                /* what the car's own draw does without one (mCarModelPS2__virtual_57): the loader waits for the car before to be out
                   of the picture, and would do so for ever */
                func_00154BB8((char *)obj + 0x1B4);
                func_001574E8(obj);
                return;
            }
            if (shot > 0) {
                F(obj, 0x4C) = F(obj, 0x50) = 1.0f; /* (it fades in) */
                rect.x = 128.0f, rect.y = 128.0f, rect.w = 384.0f, rect.h = 192.0f; /* (the longest cars are half as wide again as it) */
                gt4_car_photo_mark(shot, 0);
                e->fn((char *)obj + e->delta, arg1, &self->fCC, &rect, self->fA0, self->fD0, self->f138, self->field29c);
                gt4_car_photo_mark(shot, 1);
                return;
            }
        }
        e->fn((char *)obj + e->delta, arg1, &self->fCC, &rect,
              self->fA0, self->fD0, self->f138, self->field29c);
    }
}
