extern char D_006235A8[];
struct Packed{long long a,b;} __attribute__((packed));
extern "C" void SPEC_DATABASE__DisabledInfo__searchInfo(long long, int);
extern "C" int SPEC_DATABASE__DatabaseStorage__getRow_2(void*,int,int,void*);
extern "C" int SPEC_DATABASE__GetCarNameInfo(long long index,Packed* output){SPEC_DATABASE__DisabledInfo__searchInfo(index, (int)output);Packed value;if(!SPEC_DATABASE__DatabaseStorage__getRow_2(D_006235A8,(int)index,39,&value))return 0;*output=value;return 1;}
