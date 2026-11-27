/* compiler: ee-gcc2.96-no-strict-aliasing */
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

extern "C" int func_0049B330(Vec3 *, Vec3 *);

/* port: the MIPS leaves the caller's f12 (the frame time) untouched for the node's position(t);
   without it the position is garbage and func_0049B330 culls every car. The slot is the car state
   table's func_003D6FE0, which the port calls as (out, this, index, time) (see its override), so
   the time goes after an index; read from the wrong place, it put the box anywhere and cars
   vanished for single pictures. */
extern "C" int func_00340550(Item *item, float t)
{
    Vec3 p;
    ((void *(*)(Vec3 *, void *, int, float))(*(void *const *)(((const char *)(item->node)->gt4_vptr + 40) + 4)))(&p, (char *)(item->node) + *(const short *)((const char *)(item->node)->gt4_vptr + 40), 0, t);
    Vec3 lo, hi;
    float *px = &p.x, *py = &p.y, *pz = &p.z;
    lo.x = *px - 4.0f;
    lo.y = *py - 4.0f;
    lo.z = *pz - 4.0f;
    hi.x = *px + 4.0f;
    hi.y = *py + 4.0f;
    hi.z = *pz + 4.0f;
    return func_0049B330(&lo, &hi) != 0;
}
