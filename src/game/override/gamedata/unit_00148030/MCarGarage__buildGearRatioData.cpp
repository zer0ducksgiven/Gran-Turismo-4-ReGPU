/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port (Vspec): the gear chart (x: speed in m/s / 100, so 1 is 360 km/h; y: revs / the most; first gear of an R33
   GT-R tops out at 0.206, 74 km/h) gets an upright line at every 100 km/h up to the fastest gear's top speed, drawn
   as segments after the gears'. Only with Vspec on. */
#include "vspec.h"
struct VEntry { short delta, index; int (*fn)(void *); };
struct Obj { int word; char *vt; };
struct Stack {
 int n; short pad4; unsigned short a[10]; unsigned short b[10]; char pad2e[2];
 float c[10]; float d[10]; void *h[4]; char data[0x600];
};
struct Out { int n; float v[512]; };
extern "C" void func_0013BD68(void *, int);
extern "C" void func_0013BDC0(void *, void *);
extern "C" void *func_00147D80(void *);
extern "C" void func_001FFF30(void *, int);
extern "C" void func_00200140(void *, void *, int);
extern "C" void func_003285A8(void *);
extern "C" void func_003285F8(void *);
extern "C" void func_0034B8E8(void *, void *, int);
extern "C" void *func_00441248(void *);
extern "C" void func_004413C8(void *, void *);
extern "C" int func_004456C8(void *);
extern "C" void *func_00575DC8(int) throw();
extern "C" void MCarGarage__buildGearRatioData(void **dst, void *arg1, int count, Obj **arg3) {
 Stack sp;
 void **h=sp.h;
 func_0013BDC0(h, arg1);
 void *obj=func_00147D80(h[0]);
 func_0013BD68(h,2);
 obj=func_00441248(obj);
 if (func_004456C8(obj)) {
  func_004413C8(obj, sp.data);
  if(count>0) { Obj *o=*arg3; VEntry *e=(VEntry *)(o->vt+0x58); sp.data[0x156]=e->fn((char *)o+e->delta); }
  func_0034B8E8(sp.data,&sp,0);
  Out *out=(Out *)func_00575DC8(0x804);
  float scale=100.0f; float max=1.0f;
 int initial=sp.n;
  if(initial>0) { unsigned short *p=sp.b; int n=initial; do {float x=*p++; if(max<x) max=x;} while(--n); }
  out->n=initial*2;
  if(initial>0) {
   int n=sp.n; unsigned short *b=sp.b; float *d=sp.d; unsigned short *a=sp.a; float *c=sp.c; char *v=(char *)out;
   do { float x=*a++; float y=*b++; float g=*c/scale; float f=*d; --n; ++d; ++c;
    *(float *)(v+4)=g; *(float *)(v+8)=x/max; *(float *)(v+12)=f/scale; *(float *)(v+16)=y/max; v+=16;
   } while(n);
  }
  if(gt4_vspec_feature("gear_lines") && initial>0) {
   float top=0.0f; int i,k;
   for(i=0;i<initial;i++) if(top<sp.d[i]/scale) top=sp.d[i]/scale;
   for(k=1;k<=9 && k*(100.0f/3.6f/100.0f)<top && out->n+2<=256;k++) {
    float *v=out->v+out->n*2;
    const float x=k*(100.0f/3.6f/100.0f); /* k hundred km/h, in m/s / 100 */
    v[0]=x; v[1]=0.0f; v[2]=x; v[3]=1.0f;
    out->n+=2;
   }
  }
  func_00200140(h,out,1);
  if(dst!=h) { void *p=h[0]; if(p)func_003285A8(p); if(*dst)func_003285F8(*dst); *dst=p; }
  func_001FFF30(h,2);
 }
}
