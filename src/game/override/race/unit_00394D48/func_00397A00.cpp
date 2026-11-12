/* GT4 port: a0 (the object), a1 and f12 (the step) pass straight through to func_00454C58
   on the EE; the decomp's int-only version handed the float over in an integer slot */
extern "C" void func_00454C58(void *self, float t, int arg, int gt4_p3 = 0);
extern "C" void func_00397A00(void *arg0, int arg1, float t)
{
    if (arg0 != 0)
        func_00454C58(arg0, t, arg1);
}
