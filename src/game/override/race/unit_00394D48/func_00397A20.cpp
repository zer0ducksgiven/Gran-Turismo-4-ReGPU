/* GT4 port: a0, a1 and f12 (the step) pass straight through to func_004504C8 on the EE */
extern "C" void func_004504C8(void *, int, int, float);
extern "C" void func_00397A20(void *arg0, int arg1, float t)
{
    if (arg0 != 0)
        func_004504C8(arg0, arg1, 0, t);
}
