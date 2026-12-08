/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
struct Vec3 {
    float x, y, z;
};

class Node {
public:
    void *gt4_vptr; /* GT4 port: gcc 2.9 virtual table pointer */
};

struct Item {
    Node *node;
};

struct Entry {
    Item *item;
    float depth;
};

struct Sorter {
    Entry entries[6];
    int count;
    Vec3 *dir;
    float time;
};

/* port: the node's position(t) is the car state table's func_003D6FE0, called in the port as
   (out, this, index, time); the time must follow an index or the sort depth is garbage */
extern "C" void func_00340738(Sorter *self, Item *item)
{
    Vec3 p;
    if (gt4_grid_on() && self->count >= GT4_GRID_GAME) return; /* GT4 port: grid > 6 cars: the sorter holds 6 entries; further cars are not sorted in */
    ((void *(*)(Vec3 *, void *, int, float))(*(void *const *)(((const char *)(item->node)->gt4_vptr + 40) + 4)))(&p, (char *)(item->node) + *(const short *)((const char *)(item->node)->gt4_vptr + 40), 0, self->time);
    Entry *e = &self->entries[self->count++];
    float d = p.x * self->dir->x + p.y * self->dir->y + p.z * self->dir->z;
    e->item = item;
    e->depth = d;
}
