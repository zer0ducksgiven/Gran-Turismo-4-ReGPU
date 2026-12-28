#include "types.h"
#include "rygar.h"
struct Self;struct Context;struct Car;struct Object;
extern "C" void*func_005C15B0(unsigned int, int);
extern "C" void func_005C1628(void*);
extern "C" int func_0035E3F0(Object*);
extern "C" void func_003EE7C0(Self*,Context*);
static inline Car*car(Context*c,int i){return (*(Car***)(*(char**)((char*)c+0x60)+8))[i];}
static inline int cars(Context*c){return **(int**)((char*)c+0x60);}
static inline Object*object(Car*c){return *(Object**)((char*)c+0x18);}
/* Re-grids the drivers by their cars' keys. GT4 port: grid > 6 cars: every entry (6 in the game) */
extern "C" void func_003EE808(Self*self,Context*ctx){
 int i=0;
 int n=cars(ctx);
 int*ranks=(int*)func_005C15B0(4*n, (int)(ctx));
 int*used=(int*)func_005C15B0(4*n, (int)(ctx));
 u32*keys=(u32*)func_005C15B0(4*n, (int)(ctx));
 for(i=0;i<n;++i){used[i]=0;ranks[i]=0;keys[i]=0;}
 for(i=0;i<n;++i)keys[i]=gt4_rygar_qualify_lap(i); /* GT4 port: func_0035E3F0(object(car(ctx,i))), read before the session's cars went: those past the sixth are cleared by now; a player without a lap last where Rygar Edition asks */
 for(i=0;i<n;++i){
 for(int j=i+1;j<n;++j){
 if(keys[i]!=keys[j]){
 if(keys[i]>keys[j])++ranks[i];else ++ranks[j];
 }
 }
 }
 for(i=0;i<n;++i){
 int rank=ranks[i];
 while(used[rank]==1)++rank;
 *(int*)((char*)self+0x2fc+i*0x188)=rank;
 used[rank]=1;
 }
 func_005C1628(ranks);func_005C1628(used);func_005C1628(keys);
 func_003EE7C0(self,ctx);
}
