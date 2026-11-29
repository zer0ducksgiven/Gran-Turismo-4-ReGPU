/* compiler: ee-gcc2.96-nogcse */
struct Vec { float x,y,z; };
/* the state object's getters take (out, this, index, time) natively (func_0045AA70, func_003D7150):
   the MIPS reads the time from f12 whatever the int slots hold; x86 needs it in the fourth slot */
struct VE { short delta,index; void (*fn)(Vec *,void *,int,float); };
struct Obj { char *vt; };
struct Handle { Obj *p; };
struct Item { char pad[0x2880]; Handle *h; };
struct List { int n; int pad; Item **items; };
struct Block { char pad[0x60]; List *list; };
struct Self { char pad[0x14]; Block *b; };
extern float D_006A0344;
extern "C" unsigned func_00395CC0(Self *o, Vec *v, float *out) {
    Block *b = o->b;
    if (!b) return -1U;
    {
        List *l = b->list;
        float best = D_006A0344;
        int i=0;
        unsigned index=0;
        if (l->n != 0) do {
            Handle *h = l->items[i]->h;
            if (h) {
                Obj *p = h->p;
                if (p) {
                    VE *e = (VE *)(p->vt + 0x28);
                    struct { Vec v; char pad[32]; } pos__gt4buf; /* GT4 port: the callee may write past 12 bytes */
                    e->fn(&pos__gt4buf.v, (char *)p + e->delta, 0, 0.0f);
                    Vec pos = pos__gt4buf.v;
                    float x=v->x-pos.x, y=v->y-pos.y, z=v->z-pos.z;
                    float d=x*x + y*y + z*z;
                    if (d < best) { best=d; index=i; }
                }
            }
            i++;
        } while ((unsigned)i < (unsigned)l->n);
        *out = best;
        return index;
    }
}
