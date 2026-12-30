/* compiler: ee-gcc2.96-no-strict-aliasing */
/* Car-versus-car interaction pass over every pair of cars in the race (inferred from the pairwise loop, the front/rear/width
   sums and the per-car running total). GT4 port: a big field's pairs on several cores: first whether and how each two are near
   (func_003F40F8 only reads the cars), then each car's own half of every pair it is in, in the order the game takes them. Its
   half writes that car and its rows of the tables, and reads of the other nothing that this writes. */
#include "grid_ext.h"
#include "rygar.h"
struct Data { float front, rear, width; };
struct Car { char pad0[0x10]; Data *data; char pad14[0x65-0x14]; signed char next; char pad66[0x7e - 0x66]; unsigned char depth; char pad7f[0x6a0-0x7f]; float sum; };
struct Obj { char pad[0xf81a]; unsigned char mode; char pad2[0xf8a0-0xf81b]; int count; };
struct Result { float z1,x1,z2,x2,speed; char pad[12]; };
extern "C" Car *func_0034C190(Obj *, int);
extern "C" int func_003F40F8(Result *, Car *, Car *) throw();
extern "C" int func_003F42D0(Car *, Car *, float *, float *, float, float) throw();
extern "C" float func_003F44A0(Car *, Car *, float, float) throw();
extern "C" int func_003F4520(float,float,float,float,float,float) throw() __attribute__((const));
extern "C" void func_004694A0(void *);
extern "C" void func_004694F8(void *,float,float,float,float,float,float);
extern "C" void func_00469868(Car *,Car *);
extern "C" void func_00469918(Car *,Car *,float,float,float,float);
extern "C" void gt4_cars_run(int first,int n,void (*body)(void *,int),void *arg) throw(); /* src/hal/car_pool.cpp */
extern "C" unsigned gt4_cars_passes(void) throw();

struct Near { float z1,x1,z2,x2,speed; int hit; };
static Near g_near[GT4_GRID_MAX][GT4_GRID_MAX]; /* [i][j], i < j */
struct Pairs { Obj *o; int n, side; float *press; unsigned char *where; Car *car[GT4_GRID_MAX]; };

static void pass_near(void *a,int i) {
    Pairs *s=(Pairs *)a;
    for (int j=i+1; j<s->n; j++) {
        struct { Result v; char pad[160]; } r__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
        Result &r = r__gt4buf.v;
        Near *t=&g_near[i][j];
        t->hit=func_003F40F8(&r,s->car[i],s->car[j]);
        if (t->hit) { t->z1=r.z1; t->x1=r.x1; t->z2=r.z2; t->x2=r.x2; t->speed=r.speed; }
    }
}
/* car c's half of its pair with car d; first: it is the lower of the two, the pair's own order */
static void half(Pairs *s,int c,int d,bool first) {
    const Near *t=first?&g_near[c][d]:&g_near[d][c];
    float *press=&s->press[c*s->side+d];
    unsigned char *where=&s->where[c*s->side+d];
    if (!t->hit) { *press=0.0f; *where=0; return; }
    Car *me=s->car[c], *other=s->car[d];
    Data *da=first?me->data:other->data, *db=first?other->data:me->data;
    float front=da->front+db->rear;
    float rear=da->rear+db->front;
    float width=(da->width+db->width)*0.5f;
    float z,x,oz,ox;
    if (first) { z=t->z1; x=t->x1; oz=t->z2; ox=t->x2; }
    else { z=t->z2; x=t->x2; oz=t->z1; ox=t->x1; float w=front; front=rear; rear=w; }
    func_004694F8((char *)me+0x14,t->speed,z,x,front,rear,width);
    *where=(unsigned char)func_003F4520(t->speed,z,x,front,rear,width);
    float p,q;
    if (s->o->mode!=6 && func_003F42D0(me,other,&p,&q,z,x)) func_00469918(me,other,z,x,p,q);
    else func_00469868(me,other);
    *press=func_003F44A0(me,other,oz,ox);
}
static void pass_half(void *a,int c) {
    Pairs *s=(Pairs *)a;
    for (int d=0; d<c; d++) half(s,c,d,false);
    for (int d=c+1; d<s->n; d++) half(s,c,d,true);
    float sum=0.0f;
    for (int j=0;j<s->n;j++) sum+=s->press[c*s->side+j];
    if(sum>1.0f) sum=1.0f;
    s->car[c]->sum=sum;
}
extern "C" void func_003F4638(Obj *o) {
    int i;
    Pairs s;
    s.o=o;
    s.n=o->count>GT4_GRID_MAX?GT4_GRID_MAX:o->count;
    s.side=gt4_grid_on()?GT4_GRID_MAX:GT4_GRID_GAME;
    s.press=(float *)gt4_grid_pair(o,0xCC14,4,0,0); /* func_003F4428, func_003F4450 */
    s.where=(unsigned char *)gt4_grid_pair(o,0xCCA4,1,0,0); /* func_003F4080 */
    for (i=0; i<s.n; i++) {
        s.car[i]=func_0034C190(o,i);
        s.car[i]->depth=0;
        func_004694A0((char *)s.car[i]+0x14);
    }
    if (s.n>GT4_GRID_GAME && (gt4_cars_passes()>>25&1) && !gt4_rygar_roll_busy()) {
        gt4_cars_run(0,s.n,pass_near,&s);
        gt4_cars_run(0,s.n,pass_half,&s);
    } else {
        for (i=0; i<s.n; i++) pass_near(&s,i);
        for (i=0; i<s.n; i++) pass_half(&s,i);
    }
    for(i=0;i<s.n;i++) {
        int depth=0;
        int next=i;
        for(int j=0;j<s.n;j++) {
            next=func_0034C190(o,next)->next;
            if(next==-1) break;
            depth++;
        }
        s.car[i]->depth=depth;
    }
}
