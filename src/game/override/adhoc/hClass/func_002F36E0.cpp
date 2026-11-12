/* Registers a builtin method (a1 = symbol, a2 = function) on the class a0. GT4 port: the decomp
   dropped the two arguments the original passes through to func_0032DCC0. */
extern "C" void func_003065F0(int arg0, void *arg1);
extern "C" void func_0032D9A0(void *arg0, int arg1);
extern "C" void func_0032DCC0(void *arg0, void *symbol, void *function);
extern "C" void func_002F36E0(int arg0, void *symbol, void *function) {
    char buf[8];
    func_0032DCC0(buf, symbol, function);
    func_003065F0(arg0, buf);
    func_0032D9A0(buf, 2);
}
