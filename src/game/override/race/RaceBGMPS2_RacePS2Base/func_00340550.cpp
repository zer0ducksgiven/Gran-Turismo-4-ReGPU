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
   without it the position is garbage and func_0049B330 culls every car */
extern "C" int func_00340550(Item *item, float t)
{
    Vec3 p = ((Vec3 (*)(void *, float))(*(void *const *)(((const char *)(item->node)->gt4_vptr + 40) + 4)))((char *)(item->node) + *(const short *)((const char *)(item->node)->gt4_vptr + 40), t);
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
