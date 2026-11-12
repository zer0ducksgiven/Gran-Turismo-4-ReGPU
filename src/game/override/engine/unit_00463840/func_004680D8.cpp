/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned char u8;typedef unsigned short u16;typedef long long s64;
extern u8 D_00623E40[];
extern "C" s64 __divdi3(s64, s64, int, int);
extern "C" int func_004680D8(u16 *data, int gt4_a1, int gt4_a2, int gt4_a3) {
 int total=0,denom=0;
 int i=0,off=0;
 int end;
 unsigned r;
 do {
  end=8;if(i<3)end=i+5;
  int start=i<5?0:i-4;
  if(start<end) {
   u8 weight=D_00623E40[i];
   u16 *p=(u16 *)((off+start)*2+(int)data);
   start=end-start;
   int increment;
   do {
    unsigned a=p[0],b=p[64];
    int third=p[128];
    r=a<1025U?a:1024;
    total+=r*weight;increment = weight<<10;
    denom+=increment;
    r=b<1025U?b:1024;
    total+=r*weight;denom+=increment;
    r=(unsigned)third<257U?third:256;
    unsigned c=(u16)(r*4);
    r=c<1025U?c:1024;
    total+=r*weight;denom+=increment;
    start--;p++;
   }while(start!=0);
  }
  i++;off+=8;
 }while(i<8);
 total=(int)__divdi3((s64)total*10000, denom, 0, gt4_a3);
 total=(total*70+(data[120]*10000/59160)*20+(data[184]*10000/59160)*10)/100;
 return total<=10000?total:10000;
}
