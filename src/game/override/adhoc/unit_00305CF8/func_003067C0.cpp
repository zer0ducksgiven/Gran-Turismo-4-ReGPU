/* Override: the original passes a1/a2 (the function's symbol and code) through to 0x310468. */
extern "C" void func_003065F0(int arg0, void *arg1);
extern "C" void func_00310028(void *arg0, int arg1);
extern "C" void func_00310468(void *arg0, int arg1, int arg2);
extern "C" void func_003067C0(int arg0, int arg1, int arg2) {
    char buf[8];
    func_00310468(buf, arg1, arg2);
    func_003065F0(arg0, buf);
    func_00310028(buf, 2);
}
