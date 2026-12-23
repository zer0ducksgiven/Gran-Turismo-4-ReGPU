#include "mod_events.h"
// Name pointer and full64 key are independently traced through 00443E00.
// Existing void metadata for this mutator and queue helper remains unasserted.
struct Packet{unsigned char kind,a,b;int value;long long data;}; /* GT4 port: the id whole (a long left its top half unwritten: MCalendar__getEvent) */
extern "C" long long func_00447C50(const char*);
extern "C" void func_0042F0E0(void*,Packet*);
extern "C" void func_0042F448(void*,void*,int,unsigned char,unsigned char,int);
extern "C" char *D_00622F4C;
/* GT4 port: the diary keeps a race by its row, which a save must not have of a mod event: it goes in as a run on its
   course, as GT4 itself notes a race that is no event (func_00114498) */
extern "C" void func_0042F270(void*self,const char* arg,unsigned char a,unsigned char b,int value){if(gt4_modevent_is(arg)){func_0042F448(self,D_00622F4C+4,2,a,b,value);return;}Packet p;p.kind=3;p.data=func_00447C50(arg);p.a=a;p.b=b;p.value=value;func_0042F0E0(self,&p);}
