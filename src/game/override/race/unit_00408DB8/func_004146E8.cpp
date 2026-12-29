/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
/* The AI's car-pair overtaking states, stepped each frame (see func_00414660). GT4 port: grid > 6 cars:
   the pairs live in an N x N copy (gt4_grid_pair); with the grid off the addresses are the game's own */
typedef unsigned char u8;
struct Info { char pad[0xF8A0]; int size; };
struct Grid { Info *info; short cost[6][6]; u8 flag[6][6]; };
extern "C" float func_003F4450(Info *, int, int);
extern "C" u8 func_003F40A8(Info *, int, int);
/* (the tables looked up once: 128 cars are 16,256 pairs a step) */
#define COST(i, j) (cost[(i) * side + (j)])
#define FLAG(i, j) (flag[(i) * side + (j)])
extern "C" void func_004146E8(Grid *g) {
 int n=g->info->size;
 const int side = gt4_grid_on() ? GT4_GRID_MAX : GT4_GRID_GAME;
 short *const cost = (short *)gt4_grid_pair(g->info, 0xCD80, 2, 0, 0);
 u8 *const flag = (u8 *)gt4_grid_pair(g->info, 0xCDC8, 1, 0, 0);
 const float *const near_ = (const float *)gt4_grid_pair(g->info, 0xCC14, 4, 0, 0); /* func_003F4450's */
 const u8 *const where = (const u8 *)gt4_grid_pair(g->info, 0xCCA4, 1, 0, 0); /* func_003F40A8's */
 for(int i=0;i<n;i++) {
  for(int j=0;j<n;j++) {
   if(i!=j) {
    if(near_[i*side+j]>0.0f) {
     if(COST(i,j)<300) COST(i,j)++;
    } else if(COST(i,j)>0) COST(i,j)--;
    u8 t=where[i*side+j]&15;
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
