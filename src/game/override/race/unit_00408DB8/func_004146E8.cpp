/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
/* The AI's car-pair overtaking states, stepped each frame (see func_00414660). GT4 port: grid > 6 cars:
   the pairs live in an N x N copy (gt4_grid_pair); with the grid off the addresses are the game's own */
typedef unsigned char u8;
struct Info { char pad[0xF8A0]; int size; };
struct Grid { Info *info; short cost[6][6]; u8 flag[6][6]; };
extern "C" float func_003F4450(Info *, int, int);
extern "C" u8 func_003F40A8(Info *, int, int);
#define COST(i, j) (*(short *)gt4_grid_pair(g->info, 0xCD80, 2, (i), (j)))
#define FLAG(i, j) (*(u8 *)gt4_grid_pair(g->info, 0xCDC8, 1, (i), (j)))
extern "C" void func_004146E8(Grid *g) {
 int n=g->info->size;
 for(int i=0;i<n;i++) {
  for(int j=0;j<n;j++) {
   if(i!=j) {
    if(func_003F4450(g->info,i,j)>0.0f) {
     if(COST(i,j)<300) COST(i,j)++;
    } else if(COST(i,j)>0) COST(i,j)--;
    u8 t=func_003F40A8(g->info,i,j)&15;
    switch(FLAG(i,j)) {
    case 0:
     if(FLAG(j,i)==0) {
      if(t==4) FLAG(i,j)=3;
      else if(t==5) FLAG(i,j)=2;
      else if(COST(i,j)>60) FLAG(i,j)=1;
     }
     break;
    case 1:
     if(FLAG(j,i)==0) {
      if(t==4) { FLAG(i,j)=3; break; }
      else if(t==5) { FLAG(i,j)=2; break; }
     }
     if(COST(i,j)==0) FLAG(i,j)=0;
     break;
    case 2:
     if(t==3 || t==4) FLAG(i,j)=3;
     else if(t==0 || t==6) FLAG(i,j)=1;
     else if(t==1 || t==2) { FLAG(j,i)=2; FLAG(i,j)=0; }
     break;
    case 3:
     if(t==1 || t==2) { FLAG(j,i)=2; FLAG(i,j)=0; }
     else if(t==5 || t==6) FLAG(i,j)=2;
     break;
    }
   }
  }
 }
}
