/* compiler: ee-gcc2.96-no-strict-aliasing */
/* GT4 port: grid > 6 cars: collision item i (0x4F0 each at the manager's +0xC, conductor +0xDA78): past six,
   overflow storage (as func_0045BB60) */
#include "grid_ext.h"
#include "damage.h"
#include "damage_wall.hpp"
struct Elem { char pad[0x3F4]; int flag; float f3F8; float f3FC; char pad2[0x4F0 - 0x400]; };
struct Obj { char pad[0xC]; Elem el[4]; };
struct Cfg { char pad[0x54C]; float f54C; };
extern "C" Cfg *func_0045B8A8(Obj *, int) throw();
extern "C" void func_0045C488(Elem *, float);
extern "C" void func_0045C530(Elem *, int);
extern "C" void func_0045C578(Elem *);
extern "C" void func_0045C5A8(Elem *);
extern "C" void func_0045C648(Elem *);
extern "C" void func_0045C668(Elem *, float);
extern "C" void func_0045C9F8(Elem *);
extern "C" void func_0045CA60(Elem *, float);
extern "C" void func_0045CC60(Elem *, Cfg *);
extern "C" int func_0045D8E0(Elem *);
extern "C" void func_0045DB78(Elem *, float);
extern "C" void func_0045DF80(Elem *);
extern "C" void func_0045E028(Elem *);
extern "C" void func_0045E570(Elem *);
extern "C" int gt4port_phys_div, gt4port_phys_last;
static inline Elem *gt4_el(Obj *o, int i)
{
    return i < GT4_GRID_GAME ? &o->el[i] : (Elem *)gt4_grid_slot((char *)o->el - 0xDA78, 0xDA78, 0x4F0, i);
}
extern "C" void func_0045BF20(Obj *o, int i) {
 float f=1.0f;
 func_0045C488(gt4_el(o,i),func_0045B8A8(o,i)->f54C);
 func_0045C530(gt4_el(o,i),0);
 for(int n=0;n<2;n++) {
  func_0045C578(gt4_el(o,i));
  func_0045C5A8(gt4_el(o,i));
  func_0045C648(gt4_el(o,i));
  if(func_0045D8E0(gt4_el(o,i))==0) {
   func_0045DB78(gt4_el(o,i),2.0f); break;
  }
  f=gt4_el(o,i)->f3FC;
  func_0045DB78(gt4_el(o,i),f);
  func_0045C668(gt4_el(o,i),f);
  GT4DamageWallProbe wall(gt4_el(o,i),i);
  if(gt4_el(o,i)->flag) func_0045E028(gt4_el(o,i));
  else func_0045E570(gt4_el(o,i));
 }
 func_0045CA60(gt4_el(o,i),f);
 func_0045DF80(gt4_el(o,i));
 func_0045C9F8(gt4_el(o,i));
 func_0045CC60(gt4_el(o,i),func_0045B8A8(o,i));
 if(gt4_damage_on() && (gt4port_phys_div<=1 || gt4port_phys_last)) gt4_damage_commit(i+1);
}
