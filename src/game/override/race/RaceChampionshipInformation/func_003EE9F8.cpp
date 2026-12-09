extern "C" void gt4_dtor_func_003647A0(void *, int) __asm__("_func_003647A0");
struct ShowRoomCar {
public:void *data;gt4_bool4 state;ShowRoomCar() __asm__("_func_00364760");
    ~ShowRoomCar() { gt4_dtor_func_003647A0(this, 2); } /* GT4 port: frees the car data (0x3EEB18 calls it each pass); gcc 2.96 in-charge flag */
    void *gt4_vptr; /* GT4 port: gcc 2.9 virtual table pointer */
};
union Scalar {int integer;float real;};
struct Config {char bytes[32];};struct Entry;struct Directory {int count;int unknown;Entry **entries;};struct Input {char unknown[96];Directory *directory;};
/* GT4 port: grid > 6 cars: the driver slots run past the game's six, so they are indexed (0x188 apart, the
   player's grid place at +0x2FC) rather than a fixed struct of five rivals */
struct Owner {char unknown[764];int count;};
static inline int *place(Owner *self,int i){return (int *)((char *)self+0x2fc+i*0x188);}
extern "C" void *func_005C15B0(unsigned, int);extern "C" void func_005C1628(void*);extern "C" void func_00343490(Config*);extern "C" void func_00364868(ShowRoomCar*,const void*,const Config*);extern "C" int func_00364FA8(ShowRoomCar*,int);extern "C" int func_00364E90(ShowRoomCar*,int*,int,int);extern "C" void func_003EE7C0(Owner*,Input*);
/* Re-grids the rivals by power-to-weight; the player starts last. GT4 port: grid > 6 cars: every entry
   (n = the entry count, 6 in the game) */
extern "C" void func_003EE9F8(Owner*self,Input*input){
 int n=input->directory->count;
 int i=0;self->count=n-1;Scalar *ranks=(Scalar*)func_005C15B0(4*n, (int)(input));Scalar *used=(Scalar*)func_005C15B0(4*n, (int)(input));Scalar *ratios=(Scalar*)func_005C15B0(4*n, (int)(input));
 for(;i<n;++i){used[i].integer=0;ranks[i].integer=0;ratios[i].integer=0;}
 for(i=0;i<n;++i){ShowRoomCar car;Config config;func_00343490(&config);func_00364868(&car,(char*)input->directory->entries[i]+32,&config);int mass=func_00364FA8(&car,0x6B67);int extra;int power=func_00364E90(&car,&extra,0x7073,0);ratios[i].real=(float)(mass/power);}
 for(i=1;i<n;++i){for(int j=i+1;j<n;++j){if(ratios[i].real!=ratios[j].real){if(ratios[i].real>ratios[j].real)++ranks[i].integer;else ++ranks[j].integer;}}}
 int marker=1;int k=1;Scalar *rank=ranks+1;i=n-2;
 if(i>=0) do{int selection=rank->integer;if(used[selection].integer==marker){do{++selection;}while(used[selection].integer==1);}*place(self,k)=selection;++k;used[selection].integer=marker;++rank;}while(--i>=0);
 func_005C1628(ranks);func_005C1628(used);func_005C1628(ratios);func_003EE7C0(self,input);
}
