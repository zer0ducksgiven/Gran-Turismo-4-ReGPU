/* compiler: ee-gcc2.96-no-strict-aliasing */
struct H { void *p; int pad[3]; };
struct Item { long long x; long long id; long long rest[2]; };
struct G { char pad[16]; Item *items; };
struct It { Item *p; int i; int pad[2]; };
struct Desc { long long data[3]; };
extern "C" void func_002ED5A8(H *, H *);
extern "C" void func_002ED5C0(H *, int);
extern "C" H *func_002EEEB0(H *, void *, H *);
extern "C" H *func_002EFBF0(H *);
extern "C" void func_00309378(H *, int);
extern "C" int gt4_vspec_next_car(void *, int); /* GT4 port: func_00435958, past the cars the garage does not show (src/game/runtime/vspec_car.c) */
extern "C" int func_00448820(long long, Desc *);
extern "C" unsigned char func_004488A8(Desc *);
extern "C" unsigned char func_004488B8(Desc *);
static inline void init(It *i, Item *p, int n) { i->p=p; i->i=n; }
static inline int eq(const It *a, const It *b) { int r=0; if (a->p == b->p) r=a->i == b->i; return r; }
static inline int neq(const It *a,const It *b) { return eq(a,b)^1; }
static inline long long *value(It *a) { Item *e=a->p+a->i; return &e->id; }
static inline void advance(It *a) { a->i=gt4_vspec_next_car(a->p,a->i); }

struct Node { int color; Node *parent; Node *left; Node *right; int value; };
struct Tree { int alloc; Node *header; int count; unsigned char cmp; char pad[19]; };
struct Pair { Node *p; int success; int pad[2]; };
struct NI { Node *p; };
struct Rep { int len, cap, ref, sel; };
struct Str { char *p; int pad[3]; };
struct Name { const char *name; };
extern Rep D_00659FA8;
extern "C" void *func_00326750(int,int,const char *);
extern "C" void func_00326798(void *,int,int,const char *);
extern "C" Name *func_005CB0E0(...);
extern "C" Name *func_005C11A8(...);
extern "C" char *func_005C2560(Rep *);
extern "C" Str *func_005C2630(Str *,unsigned int,unsigned int,const char *,unsigned int);
extern "C" int func_0057F260(const char *) throw();
extern "C" char *func_00448DF0(int);
extern "C" void func_00314B20(H *, Str *);
extern "C" void func_00312318(H *,int);
extern "C" void func_005CAB18(Tree *,Node *);
extern "C" void func_005CAB88(Pair *,Tree *,const int *);
static inline void treeinit(Tree *t) {
 t->header=0;
 t->header=(Node *)func_00326750(20,4,func_005CB0E0(t)->name);
 t->count=0; t->cmp=0;
 t->header->color=0; t->header->parent=0;
 t->header->left=t->header; t->header->right=t->header;
}
static inline NI *increment(NI *it) {
 if(it->p->right) {
  it->p=it->p->right;
  while(it->p->left) it->p=it->p->left;
 } else {
  Node *y=it->p->parent;
  while(it->p==y->right) { it->p=y; y=y->parent; }
  if(it->p->right!=y) it->p=y;
 }
 return it;
}
static inline void nodeinit(NI *i,Node *p) { i->p=p; }
static inline bool nodeneq(const NI *i,const Tree *t) { return i->p!=t->header; }
static inline int nodevalue(const NI *i) { return i->p->value; }
static inline void release(Str *s) {
 Rep *q=(Rep *)(s->p-16);
 if(--q->ref==0) { int cap=q->cap+16; func_00326798(q,cap,4,func_005C11A8(s)->name); }
}
extern "C" H *func_001705E0(H *ret,G *g,int a) {
 struct { Tree v; char pad[240]; } t__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
 Tree &t = t__gt4buf.v;
 H list;
 struct { It v; char pad[240]; } end__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
 It &end = end__gt4buf.v;
 union { It cur; H temp; } u;
 union { Desc desc; struct { H car; Str s; } val; } v;
 Pair out;
 Pair tmp;
 struct { NI v; char pad[240]; } it__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
 NI &it = it__gt4buf.v;
 struct { int v; char pad[60]; } key__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
 int &key = key__gt4buf.v;
 Item *p=g->items;
 treeinit(&t);
 H *pl=&list;
 func_002EFBF0(pl);
 init(&end,p,1000);
 init(&u.cur,p,gt4_vspec_next_car(p,-1));
 for(;neq(&u.cur,&end);advance(&u.cur)) {
  Desc *d=&v.desc;
  func_00448820(*value(&u.cur),d);
  if(a<0 || a==func_004488A8(d)) {
   key=func_004488B8(d);
   Pair *pt=&tmp;
   func_005CAB88(pt,&t,&key);
   int ok=pt->success; Node *node=pt->p;
   out.success=ok; out.p=node;
  }
 }
 it.p=t.header->left;
 for(;nodeneq(&it,&t);increment(&it)) {
  void *obj=pl->p;
  char *text=func_00448DF0(nodevalue(&it));
  Str *ps=&v.val.s;
  Rep *r=&D_00659FA8;
  char *q;
  if(r->sel) q=func_005C2560(r);
  else { q=(char *)(r+1); r->ref++; }
  ps->p=q;
  func_005C2630(ps,0,-1,text,func_0057F260(text));
  H *h=&v.val.car;
  func_00314B20(h,&v.val.s);
  func_002EEEB0(&u.temp,obj,h);
  func_00309378(&u.temp,2);
  func_00312318(h,2);
  release(&v.val.s);
 }
 func_002ED5A8(ret,pl);
 func_002ED5C0(pl,2);
 if(t.count) {
  func_005CAB18(&t,t.header->parent);
  t.header->left=t.header; t.header->parent=0; t.header->right=t.header; t.count=0;
 }
 Node *h=t.header;
 func_00326798(h,20,4,func_005CB0E0(ret, g, a)->name);
 return ret;
}
