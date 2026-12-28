/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Obj { char pad[8]; char *vt; };
struct Self { char pad[0x2880]; Obj *obj; };
struct E1 { short delta,index; int (*fn)(void *); };
struct E2 { short delta,index; void (*fn)(void *,int,int); };
extern "C" int func_003D6F30(void *);
extern "C" int gt4_backfire_heard(char *emitter, int near); /* GT4 port: a bang for each flash (src/game/runtime/backfire.c) */
extern "C" void gt4_gearbox_heard(const char *car); /* GT4 port: whose sound comes next (src/game/runtime/gearbox.c) */
extern "C" void gt4_engine_car(char *car); /* GT4 port: the simulated engine (src/game/runtime/engine_synth.c) */
static inline int check(Obj *o) {
 E1 *e = (E1 *)(o->vt+0x148);
 return e->fn((char *)o+e->delta);
}
static inline void send(Obj *o,int a,int b) {
 E2 *e = (E2 *)(o->vt+0x150);
 e->fn((char *)o+e->delta,a,b);
}
extern "C" int func_003B6B78(Self *self,int arg) {
 gt4_gearbox_heard(*(const char **)((char *)self+0x2894));
 gt4_engine_car((char *)self);
 int r=func_003D6F30((char *)self+0x2890);
 if (gt4_backfire_heard((char *)self+0x2890,1)) {
  if(!check(self->obj)) gt4_backfire_heard((char *)self+0x2890,0);
  return 0;
 }
 if (r != 0) {
  if(check(self->obj)) {
   if(arg) send(self->obj,0,arg);
   return r;
  }
 }
 return 0;
}
