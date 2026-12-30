/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
#include "rygar.h"
/* The AI's car-pair overtaking states, stepped each frame (see func_00414660). GT4 port: grid > 6 cars:
   the pairs live in an N x N copy (gt4_grid_pair); with the grid off the addresses are the game's own */
typedef unsigned char u8;
struct Info { char pad[0xF8A0]; int size; };
struct Grid { Info *info; short cost[6][6]; u8 flag[6][6]; };
extern "C" float func_003F4450(Info *, int, int);
extern "C" u8 func_003F40A8(Info *, int, int);
extern "C" void gt4_cars_run(int first,int n,void (*body)(void *,int),void *arg) throw(); /* src/hal/car_pool.cpp */
extern "C" unsigned gt4_cars_passes(void) throw();
/* (the tables looked up once: 128 cars are 16,256 pairs a step. And a big field's on several cores, two cars at a time: what
   happens to (i, j) and then to (j, i) is told by those two cells alone, the game's order between them kept) */
struct States { int n, side; short *cost; u8 *flag; const float *near_; const u8 *where; };
#define COST(i, j) (cost[(i) * side + (j)])
#define FLAG(i, j) (flag[(i) * side + (j)])
static inline void state(const States *s,int i,int j) {
 const int side=s->side;
 short *const cost=s->cost;
 u8 *const flag=s->flag;
 if(s->near_[i*side+j]>0.0f) {
  if(COST(i,j)<300) COST(i,j)++;
 } else if(COST(i,j)>0) COST(i,j)--;
 u8 t=s->where[i*side+j]&15;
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
static void row(void *a,int i) {
 const States *s=(const States *)a;
 for(int j=i+1;j<s->n;j++) { state(s,i,j); state(s,j,i); }
}
extern "C" void func_004146E8(Grid *g) {
 States s;
 s.n=g->info->size;
 s.side=gt4_grid_on() ? GT4_GRID_MAX : GT4_GRID_GAME;
 s.cost=(short *)gt4_grid_pair(g->info, 0xCD80, 2, 0, 0);
 s.flag=(u8 *)gt4_grid_pair(g->info, 0xCDC8, 1, 0, 0);
 s.near_=(const float *)gt4_grid_pair(g->info, 0xCC14, 4, 0, 0); /* func_003F4450's */
 s.where=(const u8 *)gt4_grid_pair(g->info, 0xCCA4, 1, 0, 0); /* func_003F40A8's */
 if(s.n>GT4_GRID_GAME && (gt4_cars_passes()>>27&1) && !gt4_rygar_roll_busy()) gt4_cars_run(0,s.n,row,&s);
 else for(int i=0;i<s.n;i++) row(&s,i);
}
