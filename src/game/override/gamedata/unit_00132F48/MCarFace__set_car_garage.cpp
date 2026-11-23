#include "types.h"

/* Port: the decomp declares the two handle classes' destructors (func_00137D60, func_0013BD68) as
 * C++ static members with no address label, so they linked to a stub that did nothing and the
 * handles were never released. The same frame, with the constructors and destructors called by
 * address. The first handle takes 0x11-0x20 bytes, the second at most 0x10. */
extern "C" void func_00137DB8(void *self, void *src);
extern "C" void func_00137D60(void *self, s32 flags);
extern "C" void func_0013BDC0(void *self, void *src);
extern "C" void func_0013BD68(void *self, s32 flags);
extern "C" void func_0013A9E0(void *obj, void *arg);

extern "C" void MCarFace__set_car_garage(void *self, void *a, void *b, void *c) {
    void *x[8];
    void *y[4];
    void *obj;
    (void)self;
    (void)b;
    func_00137DB8(x, a);
    obj = x[0];
    func_0013BDC0(y, c);
    func_0013A9E0(obj, y);
    func_0013BD68(y, 2);
    func_00137D60(x, 2);
}
