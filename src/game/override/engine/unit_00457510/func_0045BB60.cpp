/* port: see g_impact (physics ticks, race func_0034DB30) */
/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
#include "damage.h"
#include "damage_wall.hpp"
struct Item { char pad[0x3f0]; int hit; int special; char pad2[4]; float time; char rest[0xf0]; };
struct Obj { int x, count, y; Item items[1]; };
struct Car { char pad[0x54c]; float value; };
extern "C" {
Car *func_0045B8A8(Obj *, int) throw();
int func_00343BF0(void *);
void func_0045C488(void *,float);
void func_0045C530(void *,int);
void func_0045C578(void *);
void func_0045C5A8(void *);
void func_0045C648(void *);
void func_0045C668(void *,float);
void func_0045C9F8(void *);
void func_0045CA60(void *,float);
void func_0045CC60(void *,void *);
int func_0045D8E0(void *);
void func_0045DB78(void *,float);
void func_0045DF80(void *);
void func_0045E028(void *);
void func_0045E570(void *);
struct OwnTurn { int known; float v[4]; int self; };
int gt4_item_sweep(void *,int,OwnTurn *); /* func_0045ECB0.cpp */
void func_0045F340(void *);
int func_0045FAD0(void *,int); /* (port: 1 when it moved the two) */
int gt4_items_overlap(void *,int) throw();
int gt4_coop_soft_pair(int i,int j) throw(); /* port: runtime/coop.c: the two players of a shared race */
extern int gt4port_phys_tick, gt4port_phys_last, gt4port_phys_div; /* func_0034DB30 */
extern int gt4port_phys_ai_div; /* func_0034DB30: the computer cars' ticks this frame (grid > 6 cars: fewer) */
static float g_impact[GT4_GRID_MAX]; /* the frame's impact so far, per item */
static int g_contact[GT4_GRID_MAX][2]; /* the frame's last car and wall contact (item+0x43C/+0x440), per item */
/* GT4 port: grid > 6 cars: item i >= 6 lives in overflow storage (keyed by its conductor offset 0xDA78) */
static inline Item *gt4_item(Obj *p, int i)
{
    if (i < GT4_GRID_GAME)
        return &p->items[i];
    return (Item *)gt4_grid_slot((char *)p->items - 0xDA78, 0xDA78, 0x4F0, i);
}
void gt4_cars_run(int first,int n,void (*body)(void *,int),void *arg) throw(); /* src/hal/car_pool.cpp */
int gt4_item_near(Item **items,const float *near,int i,int j,int n,int swept) throw();
void gt4_near_take(Item **items,int n,int swept) throw(); /* car_pool.cpp: where they are now, for */
void gt4_near_moved(Item **items,int j) throw(); /* item j is somewhere else since */
void gt4_near_mask(const float *near,int i,unsigned long long *out,int words) throw(); /* all that gt4_item_near would give */
void gt4_sift_outline(const void *item,int i) throw(); /* car_pool.cpp: for gt4_sift_sweep, in gt4_item_sweep */
}
/* GT4 port: the passes in which an item reads and writes only its own data (and the course) go to several cores (car_pool.cpp):
   everything but pushing overlapping cars apart, the kept contacts and the one impulse solved, which stay in the game's order. A test
   for contact also sets the other car's three contact flags (+0x434/+0x438/+0x440), always to 1, and nothing in that pass
   reads them. */
/* a bit an item */
struct Items {
 unsigned long long w[(GT4_GRID_MAX+63)/64];
 void clear() { for(unsigned k=0;k<sizeof w/sizeof *w;k++) w[k]=0; }
 bool any() const { unsigned long long m=0; for(unsigned k=0;k<sizeof w/sizeof *w;k++) m|=w[k]; return m!=0; }
 bool has(int i) const { return w[i>>6]>>(i&63)&1; }
 void add(int i) { w[i>>6]|=1ull<<(i&63); }
 /* the first from i on, in this or in b (n: none) */
 int next(const Items &b,int i,int n) const {
  while(i<n) {
   const unsigned long long m=(w[i>>6]|b.w[i>>6])>>(i&63);
   if(m) { i+=__builtin_ctzll(m); return i<n?i:n; }
   i=(i|63)+1;
  }
  return n;
 }
};
struct Pass {
 Obj *p; int count; float time;
 Item *item[GT4_GRID_MAX];
 const float *near[GT4_GRID_MAX]; /* item i's squared reach to each other item (func_0045C438) */
 float wall[GT4_GRID_MAX]; /* the time item i meets a wall, 2: none */
 Items over[GT4_GRID_MAX]; /* the items that item i overlaps */
};
static void pass_begin(void *a,int i) {
 Pass *s=(Pass *)a;
 /* port: this pass moves every car, and runs on every tick of the frame, so each car moves a tick's
    share. A computer car with fewer ticks of its own has a longer step (+0x54C): its full step here moved
    it that many times too far (three times, at 360 Hz) */
 float step=func_0045B8A8(s->p,i)->value;
 if(i!=0 && gt4port_phys_ai_div!=gt4port_phys_div) step=step*(float)gt4port_phys_ai_div/(float)gt4port_phys_div;
 func_0045C488(s->item[i],step);
 func_0045C530(s->item[i],func_00343BF0(func_0045B8A8(s->p,i))==0);
}
static void pass_over(void *a,int i) {
 Pass *s=(Pass *)a;
 Items m; m.clear();
 Items close; gt4_near_mask(s->near[i],i,close.w,sizeof close.w/sizeof *close.w);
 for(int j=-1;(j=close.next(close,j+1,s->count))<s->count;) if(!gt4_coop_soft_pair(i,j) && gt4_items_overlap(s->item[i],j)) m.add(j);
 s->over[i]=m;
}
/* every pair that overlaps is pushed apart, in the game's order. What pass_over found holds until one of the two has moved */
static void push_apart(Pass *s) {
 Items moved; moved.clear(); bool any=false;
 gt4_near_take(s->item,s->count,0);
 gt4_cars_run(0,s->count,pass_over,s);
 for(int i=0;i<s->count;i++) {
  if(!any && !s->over[i].any()) continue;
  Items close; bool known=false; /* (those near it as things stand now) */
  for(int j=0;j<s->count;j++) {
   /* (a car not moved yet can only touch those it overlapped and those moved since) */
   if(!moved.has(i)) {
    j=s->over[i].next(moved,j,s->count);
    if(j>=s->count) break;
    if(gt4_item_near(s->item,s->near[i],i,j,j+1,0)!=j) continue;
   } else {
    if(!known) { gt4_near_mask(s->near[i],i,close.w,sizeof close.w/sizeof *close.w); known=true; }
    if((j=close.next(close,j,s->count))>=s->count) break;
   }
   if(!gt4_coop_soft_pair(i,j) && func_0045FAD0(s->item[i],j)) {
    moved.add(i),moved.add(j),any=true;
    gt4_near_moved(s->item,i); gt4_near_moved(s->item,j); known=false;
   }
  }
 }
}
static void pass_ahead(void *a,int i) { func_0045C5A8(((Pass *)a)->item[i]); gt4_sift_outline(((Pass *)a)->item[i],i); }
static void pass_test(void *a,int i) {
 Pass *s=(Pass *)a;
 Item *it=s->item[i];
 func_0045C648(it);
 s->wall[i]=func_0045D8E0(it)?it->time:2.0f;
 OwnTurn own; own.known=0; own.self=i;
 Items close; gt4_near_mask(s->near[i],i,close.w,sizeof close.w/sizeof *close.w);
 for(int j=-1;(j=close.next(close,j+1,s->count))<s->count;) if(!gt4_coop_soft_pair(i,j)) gt4_item_sweep(it,j,&own);
}
static void pass_move(void *a,int i) { func_0045C668(((Pass *)a)->item[i],((Pass *)a)->time); }
static void pass_end(void *a,int i) {
 Item *it=((Pass *)a)->item[i];
 func_0045CA60(it,((Pass *)a)->time);
 func_0045DF80(it);
 func_0045C9F8(it);
}
extern "C" {
void func_0045BB60(Obj *p) {
 int count=p->count;
 if(count>GT4_GRID_MAX) count=GT4_GRID_MAX;
 Pass s; /* (the game's stack: below 2 GB) */
 s.p=p; s.count=count;
 float finalTime=1.0f;
 int i,j;
 for(i=0;i<count;i++) {
  s.item[i]=gt4_item(p,i);
  /* (the row is the item's own six floats with the grid off, func_0045ECB0) */
  s.near[i]=gt4_grid_on() ? (const float *)gt4_grid_pair((char *)p->items,0xDA6C+0x4C4,4,*(int *)((char *)s.item[i]+0x4AC),0)
                          : (const float *)((char *)s.item[i]+0x4C4);
 }
 gt4_cars_run(0,count,pass_begin,&s);
 for(int pass=0;pass<2;pass++) {
  push_apart(&s);
  for(i=0;i<count;i++) func_0045C578(gt4_item(p,i));
  gt4_cars_run(0,count,pass_ahead,&s);
  gt4_near_take(s.item,count,1);
  gt4_cars_run(0,count,pass_test,&s);
  int selected=-1; float time=2.0f;
  for(i=0;i<count;i++) {
   if(s.wall[i]<time) {time=s.wall[i];selected=i+0x200;}
   if(gt4_item(p,i)->hit) {
    float t=gt4_item(p,i)->time;
    if(t<time) {time=t;selected=i;}
   }
  }
  for(i=0;i<count;i++) func_0045DB78(gt4_item(p,i),time);
  if(selected<0) break;
  finalTime=time;
  s.time=time;
  gt4_cars_run(0,count,pass_move,&s);
  if(selected&0x200) {
   GT4DamageWallProbe wall(gt4_item(p,selected&~0x200),selected&~0x200);
   if(gt4_item(p,selected&~0x200)->special) func_0045E028(gt4_item(p,selected&~0x200));
   else func_0045E570(gt4_item(p,selected&~0x200));
  } else {
   gt4_damage_set_sel(selected);
   func_0045F340(gt4_item(p,selected));
   gt4_damage_set_sel(-1);
  }
 }
 s.time=finalTime;
 gt4_cars_run(0,count,pass_end,&s);
 for(i=0;i<count;i++) {
  if(gt4port_phys_div>1 && i<GT4_GRID_MAX) {
   float *imp=(float *)((char *)gt4_item(p,i)+0x448);
   if(gt4port_phys_tick==0) g_impact[i]=0.0f;
   g_impact[i]+=*imp;
   /* the contact flags are cleared each call (func_0045C488): keep a contact from any tick, for
      the once-a-frame readers (func_0045CC08 / func_0045CC30: driver messages, pit gating) */
   int *hit=(int *)((char *)gt4_item(p,i)+0x43C);
   if(gt4port_phys_tick==0) g_contact[i][0]=g_contact[i][1]=0;
   if(hit[0]) g_contact[i][0]=hit[0];
   if(hit[1]) g_contact[i][1]=hit[1];
   if(!gt4port_phys_last) continue;
   *imp=g_impact[i];
   if(!hit[0]) hit[0]=g_contact[i][0];
   if(!hit[1]) hit[1]=g_contact[i][1];
  }
  func_0045CC60(gt4_item(p,i),func_0045B8A8(p,i));
 }
 if(gt4_damage_dumping()) for(i=0;i<count;i++) {
  char *it=(char *)gt4_item(p,i);
  gt4_damage_dump_item(i,(unsigned)it,*(unsigned *)(it+0x450),(unsigned)func_0045B8A8(p,i),*(float *)(it+0x48C),*(float *)(it+0x490),*(float *)(it+0x494),*(float *)(it+0x460),*(float *)(it+0x464),*(float *)(it+0x468),*(float *)(it+0x480));
 }
 if(gt4_damage_on() && (gt4port_phys_div<=1 || gt4port_phys_last)) {
  gt4_damage_commit(count);
  for(i=0;i<count;i++) gt4_damage_emit_fx(i,(char *)gt4_item(p,i));
 }
}
}
