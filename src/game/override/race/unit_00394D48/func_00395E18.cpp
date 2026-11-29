/* compiler: ee-gcc2.96-nogcse */
struct Vec { float x,y,z; };
/* the state object's getters take (out, this, index, time) natively (func_0045AA70, func_003D7150):
   the MIPS reads the time from f12 whatever the int slots hold; x86 needs it in the fourth slot */
struct Ent { short off,pad; void (*fn)(Vec *,void *,int,float); };
struct Obj { char *vt; };
struct Handle { Obj *p; };
struct Rec { char pad[0x2880]; Handle *h; };
struct List { char pad[8]; Rec **r; };
struct Course { char pad[0x60]; List *l; };
struct Self { char pad[0x14]; Course *course; };
extern "C" int func_00395CC0(Self *,Vec *,float *) throw();
extern "C" float func_0057D118(float,float);
extern "C" float func_00395E18(Self *o,Vec *pos,Vec *dir) {
 struct { float v; char pad[60]; } out__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
 float &out = out__gt4buf.v;
 int i = func_00395CC0(o,pos,&out);
 if(i < 0) return 0.0f;
 Course *course = o->course;
 Handle *h = course->l->r[i]->h;
 if (!h) return 0.0f;
 Obj *obj = h->p;
 if (!obj) return 0.0f;
    Ent *e = (Ent *)(obj->vt + 0x28);
    struct { Vec v; char pad[32]; } v__gt4buf; /* GT4 port: the callee may write past 12 bytes */
    e->fn(&v__gt4buf.v,(char *)obj+e->off,0,0.0f);
    const Vec &v = v__gt4buf.v;
    float x = v.x-pos->x;
    float z = v.z-pos->z;
    float dz = dir->z;
    float dx = dir->x;
    return func_0057D118(x*dz-z*dx,x*dx+z*dz);
}
