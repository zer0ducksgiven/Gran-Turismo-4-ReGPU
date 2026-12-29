/* compiler: ee-gcc2.96-no-strict-aliasing */
/* The sun's rays over the picture (the course scene's flag 0x400), as bright as its disc (func_00398650) is seen.
 * GT4 port: none of them at night or behind Rygar Edition's weather, nor with something before its sun (gt4_rygar_env_sunseen). */
#include "rygar.h"
struct Obj { char p0[0x10]; int flags; char p1[12]; float scale; char p2[0x9C0-0x24]; float c0,c4,c8,cc,d0,d4,d8,dc,e0; int e4; float e8; };
struct Renderer { char pad[0xa2c]; int value; };
struct Vec { float x,y,z; char pad[4]; };
extern "C" void func_00398438(Vec *,float,float) throw();
extern "C" void func_003B8400(Renderer *,Vec *,float,float,float,float,float,float);
extern "C" void func_003985A0(Obj *p,Renderer *r) {
 Vec v;
 const float sun=gt4_rygar_weather_sun(); /* GT4 port */
 if((p->flags&0x400) && sun>0) {
  const float seen=sun*gt4_rygar_env_sunseen(); /* GT4 port */
  if(seen<=0) { r->value=p->e4; return; }
  func_00398438(&v,p->dc,p->e0);
  float k=p->scale*0.5f;
  r->value=p->e4;
  v.x*=k; v.y*=k; v.z*=k;
  func_003B8400(r,&v,p->cc,p->e8,p->d0*k,p->c0*seen,p->c4*seen,p->c8*seen);
 }
}
