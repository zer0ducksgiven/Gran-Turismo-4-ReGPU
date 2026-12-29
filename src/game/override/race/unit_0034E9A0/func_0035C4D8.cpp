/* compiler: ee-gcc2.96-no-strict-aliasing */
/* At the race start, per car: the tyre kinds fitted (front, rear: +0xFB20, 2 a car), the range of tyre variations
   each kind offers (+0xF928, 4 a car) and the variation registers of that range (+0xF940, 0x50 a car: five for the
   front kind, five at +0x28 for the rear). GT4 port: those are six-entry arrays, and the loop runs over every car:
   cars 6.. use the grid's overflow storage (they wrote over the tail records at +0xFB2C and, from 23 cars, their
   pointers at +0x10024). And every other kind's register, for Rygar Edition's snow tyres (runtime/rygar_tyres.c). */
#include "grid_ext.h"
#include "rygar_tyres.h"
extern "C" void gt4_dtor_func_00449D78(void *, int) __asm__("_func_00449D78");
typedef unsigned char u8;typedef unsigned long long u64;
struct Self;struct CarData;
struct Buf {u64 key;void* data;int count;void* table;Buf() __asm__("_func_00449D58");~Buf() { gt4_dtor_func_00449D78(this, 2); } /* GT4 port: gcc 2.96 in-charge flag */};
extern u64 func_004454C0(CarData*);
extern int func_00449E10(Buf*,u64);
extern int func_004462E0(CarData*);
extern int func_00446320(CarData*);
extern u64 func_0044A048(Buf*, long long, int);
extern void func_0044A2A8(Buf*);
extern u8 D_00620860[],D_00620870[];
inline int firstOf(int i){return D_00620860[i];}
inline int lastOf(int i){return D_00620870[i];}
extern "C" void func_0035C4D8(Self*s){
 int index=0;Buf buf;
 gt4_rygar_tyres_race(s);
 if(*(int*)((u8*)s+0xF8A0)>0){
 do {
  u8*bounds=(u8*)gt4_grid_slot(s,0xF928,4,index);
  u8*ids=(u8*)gt4_grid_slot(s,0xFB20,2,index);
  u64*regs=(u64*)gt4_grid_slot(s,0xF940,0x50,index);
  u8*root=*(u8**)s;u8*list=*(u8**)(root+0x60);u8**cars=*(u8***)(list+8);
  CarData*car=(CarData*)(cars[index]+0x20);
  func_00449E10(&buf,func_004454C0(car));
  int a=func_004462E0(car),b=func_00446320(car);
  ids[0]=a;ids[1]=b;
  u8 low=firstOf(a),high=lastOf(a);
  bounds[0]=low;bounds[1]=high;int first=low,last=high;
  if(first<=last){u64*out=regs;
  do {*out++=func_0044A048(&buf,0x19,first++);}while(first<=last);}
  low=firstOf(b);high=lastOf(b);
  bounds[2]=low;bounds[3]=high;first=low;last=high;
  if(first<=last){u64*out=regs+5;
  do {*out++=func_0044A048(&buf,0x1A,first++);}while(first<=last);}
  for(int kind=0;kind<RYGAR_TYRE_KINDS;kind++){
   gt4_rygar_tyres_part(index,0,kind,func_0044A048(&buf,0x19,kind));
   gt4_rygar_tyres_part(index,1,kind,func_0044A048(&buf,0x1A,kind));}
  func_0044A2A8(&buf);
 ++index;
 }while(index<*(int*)((u8*)s+0xF8A0));
 }
}
