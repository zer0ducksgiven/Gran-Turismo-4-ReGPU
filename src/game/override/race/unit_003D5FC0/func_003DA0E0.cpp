/* port: the colour it fades to, black, comes in $a0 and goes straight on to func_004AA168; the decomp dropped it, so the B-Spec
   race monitor opened and closed through whatever was in the register (flashes of every colour). */
extern "C" void func_004AA168(int color);
extern "C" void func_004A2808(int mode, float value);
extern "C" void func_004A1638(int n);
extern "C" void func_004AB040(int n);
extern "C" void func_004A29A8(int n);
extern "C" void func_004A7CE0(int *a, int *b, int *c, int *d);
extern "C" void func_004A6290(int a, int b, int c, int d);

extern "C" void func_003DA0E0(int color, float value)
{
    int r[4];
    func_004AA168(color);
    func_004A2808(0x21, value);
    func_004A1638(6);
    func_004AB040(5);
    func_004A29A8(0);
    func_004A7CE0(&r[0], &r[1], &r[2], &r[3]);
    func_004A6290(r[0], r[1], r[2], r[3]);
}
