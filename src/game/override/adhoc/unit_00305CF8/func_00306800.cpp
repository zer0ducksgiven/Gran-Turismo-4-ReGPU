#include "types.h"
/* Defines a static value (a1 = symbol id, a2 = value) on the module a0: wraps the pair in a
   RefCounter (func_00311B90), stores it and releases the wrapper. The decomp dropped a1/a2. */
extern "C" void func_003065F0(int arg0, void *arg1);
extern "C" void func_00311790(void *arg0, int arg1);
extern "C" void func_00311B90(void *arg0, void *arg1, void *arg2);
extern "C" void func_00306800(int arg0, void *arg1, void *arg2) {
    char buf[8];
    func_00311B90(buf, arg1, arg2);
    func_003065F0(arg0, buf);
    func_00311790(buf, 2);
}
