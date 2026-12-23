#include "cheats.h"
#include "mod_events.h"
#include "rygar.h"
extern char D_0068BB20[],D_006A5510[];
extern "C" long long func_00447C50(const char *);
struct Slot;
extern "C" Slot* func_00430E08(void*, int);
extern "C" char *func_005A6AB0(char *,const char *,int);
extern "C" char *func_005A6900(char *,const char *,int);
/* GT4 port: the licence cheat touches up a licence test's record as it is looked up (hal/cheats.cpp). */
static inline Slot* gt4_found(const char *name, Slot* rec){ gt4_cheat_licence_record(name,(unsigned *)rec); return rec; }
extern "C" Slot* func_00430D20(void* self,const char *name){
 char buf[64];
 /* a mod event's results are kept outside the save, which has them by the race's place in the table (hal/mod_events.cpp) */
 if(unsigned *mine=gt4_modevent_record(name))return (Slot*)mine;
 if(unsigned *mine=gt4_rygar_ce_record(name))return (Slot*)mine; /* and a Circuit Experience trial's */
 long long n=func_00447C50(name);
 if(n!=-1)return gt4_found(name,func_00430E08(self,n));
 func_005A6AB0(buf,D_0068BB20,64);func_005A6900(buf,name,64);
 n=func_00447C50(buf);
 if(n!=-1)return gt4_found(name,func_00430E08(self,n));
 func_005A6AB0(buf,D_006A5510,64);func_005A6900(buf,name,64);
 n=func_00447C50(buf);
 if(n!=-1)return gt4_found(name,func_00430E08(self,n));
 return 0;
}
