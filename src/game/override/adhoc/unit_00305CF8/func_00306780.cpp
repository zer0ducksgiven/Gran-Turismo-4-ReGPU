/* GT4 port: registers a builtin (symbol, function) on a class; the upstream source dropped the
 * two arguments the original passes through to 0x32D218 in $a1/$a2. */
extern "C" void func_003065F0(int arg0, void *arg1);
extern "C" void func_0032CF10(void *arg0, int arg1);
extern "C" void func_0032D218(void *arg0, void *symbol, void *function);
extern "C" void func_00306780(int arg0, void *symbol, void *function) {
    char buf[8];
    func_0032D218(buf, symbol, function);
    func_003065F0(arg0, buf);
    func_0032CF10(buf, 2);
}
