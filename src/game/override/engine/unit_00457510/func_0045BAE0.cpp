/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
struct Data { char pad[0xf8a0]; int count; };
struct Item { char pad[0x4f0]; };
struct Obj { Data *data; int count; int other; Item items[1]; };
extern "C" void func_0045C438(Item *, Item *, int);
/* GT4 port: grid > 6 cars: item i >= 6 lives in overflow storage (keyed by its conductor offset 0xDA78) */
static inline Item *gt4_item(Item *base, int i)
{
    if (i < GT4_GRID_GAME)
        return &base[i];
    return (Item *)gt4_grid_slot((char *)base - 0xDA78, 0xDA78, 0x4F0, i);
}
extern "C" void func_0045BAE0(Obj *obj) {
    obj->count = obj->data->count;
    /* GT4 port: grid > 6 cars: never past the overflow storage */
    if (gt4_grid_on() && obj->count > GT4_GRID_MAX)
        obj->count = GT4_GRID_MAX;
    for (int i = 0; i < obj->count; i++)
        func_0045C438(gt4_item(obj->items, i), obj->items, obj->count);
}
