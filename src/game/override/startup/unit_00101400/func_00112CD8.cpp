#include "campaign.h"
#include "grid_ext.h"
struct R { char pad[62];unsigned char count; };struct V { short delta,index;void *fn; };struct S { char pad[0x12C];V *table;char member[1]; };struct G { char pad[0xC4];int count;char pad2[16];char member[1]; };
extern "C" G *D_00622F4C;
extern "C" void func_003BB440(S *,void *);
extern "C" long long func_00447C78(const char*);
extern "C" void func_003D63A8(void *,void *);
static inline R *get(S *s) { V *v=(V*)((char*)s->table+0x98);return ((R*(*)(void*))v->fn)((char*)s+v->delta); }
static inline void set(S *s,int off,int n) { V *v=(V*)((char*)s->table+off);((void(*)(void*,int))v->fn)((char*)s+v->delta,n); }
static inline void setKey(S*s,long long key){V*v=(V*)((char*)s->table+0x20);((void(*)(void*,long long))v->fn)((char*)s+v->delta,key);}
extern "C" void func_00112CD8(S *s) { func_003BB440(s,(char*)D_00622F4C+0x44);int n=D_00622F4C->count;/* GT4 port: grid > 6 cars: a full 6-car race (race row allows 6) gets the grid option's count, no row clamp */ if(gt4_grid_on()&&n>=GT4_GRID_GAME&&get(s)->count>=GT4_GRID_GAME)n=(gt4_coop_shared()?gt4_grid_cars():gt4_grid_own());else if(get(s)->count<n)n=get(s)->count;n=gt4_campaign_field((const char*)D_00622F4C+0x44,n);set(s,0x50,n);setKey(s,func_00447C78((char*)D_00622F4C+4));func_003D63A8(s->member,(char*)D_00622F4C+0xD8); }
