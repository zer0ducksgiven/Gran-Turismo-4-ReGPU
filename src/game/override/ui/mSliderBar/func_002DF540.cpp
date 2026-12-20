/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port (Vspec menus): L1/R1 (the keys 0xFFC8/0xFFD2; Page Up/Down on a keyboard) move a slider ten steps,
   clamped at its ends. Only with Vspec on. */
#include "vspec.h"
struct Slider { char pad[0xE8]; int step; char padEC[0x18]; int vertical; };
struct Event { char pad[0x20]; int key; };
extern "C" int func_002DF9D8(Slider *, int);
extern "C" int func_002DF9F0(Slider *, int);
extern "C" void func_002DF3A0(Slider *, void *, int) throw();
extern "C" int mWidget__onKeyPress(Slider *, void *, Event *);
static int slider_jump(Slider *self, int up) {
 int changed = 0, i;
 for (i = 0; i < 10; i++)
  changed |= up ? func_002DF9D8(self, self->step) : func_002DF9F0(self, self->step);
 return changed;
}
extern "C" int func_002DF540(Slider *self, void *arg, Event *ev) {
 int changed = 0;
 int key = ev->key;
 const int jump = gt4_vspec_feature("l1r1_jump");
 if (jump && (key == 0xFFC8 || key == 0xFF55)) changed = slider_jump(self, 0);
 else if (jump && (key == 0xFFD2 || key == 0xFF56)) changed = slider_jump(self, 1);
 else if (self->vertical == 0) {
  if (key == 0xFF51 || key == 0xFF96) changed = func_002DF9F0(self, self->step);
  else if (key == 0xFF53 || key == 0xFF98) changed = func_002DF9D8(self, self->step);
 } else {
  if (key == 0xFF52 || key == 0xFF97) changed = func_002DF9F0(self, self->step);
  else if (key == 0xFF54 || key == 0xFF99) changed = func_002DF9D8(self, self->step);
 }
 if (changed) { func_002DF3A0(self, arg, 1); return 1; }
 return mWidget__onKeyPress(self, arg, ev);
}
