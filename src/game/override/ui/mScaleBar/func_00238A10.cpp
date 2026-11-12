struct Temp{int a,b,c,d;};
extern "C" void func_0020D738(Temp*, void**, int, void*, void*, int, int, int);extern "C" void func_002319A0(void*,Temp*);extern "C" void func_0020D1B8(Temp*,int);
extern "C" void func_00238A10(char* self, void* output, int gt4_a2, int gt4_a3, int gt4_a4, int gt4_a5, int gt4_a6, int gt4_a7){void** slot=(void**)(self+252);Temp value;if(*slot){func_0020D738(&value, slot, 2, output, self, gt4_a5, gt4_a6, gt4_a7);func_002319A0(output,&value);func_0020D1B8(&value,2);}}
