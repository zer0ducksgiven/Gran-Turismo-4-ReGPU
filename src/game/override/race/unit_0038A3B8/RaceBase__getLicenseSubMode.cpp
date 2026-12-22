/* GT4 port (Rygar Edition): a Circuit Experience trial of a sector runs as a B licence test, a full lap's as an S licence's */
#include "rygar.h"
extern "C" int RaceBase__getLicenseSubMode(const signed char* text){int result=0;if(!text)return 0; /* GT4 port: a replay of a race not in the tables now (a trial's, the edition off) */ if(int trial=gt4_rygar_ce_kind((const char*)text))return trial==1?4:8;if(text[2]!='l')return 0;switch(text[4]){case 'b':result=text[3]=='i'?6:4;break;case 'a':result=text[3]=='i'?7:5;break;case 'c':result=9;break;case 's':result=8;break;}return result;}
