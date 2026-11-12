typedef int s32;

extern "C" float func_00370070(...);
extern "C" float func_003700B0(...);

extern "C" float func_003700D0(void *arg0, s32 arg1) {
    if (arg1 != 0) {
        return func_00370070(arg0, arg1);
    }
    return func_003700B0(arg0, arg1);
}
