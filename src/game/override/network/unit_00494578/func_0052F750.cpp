extern "C" {
long long func_00531640(int arg0, int arg1);
int func_00535780(int arg0);
int func_00536CF8(...);
int func_00536D38(...);

int func_0052F750(int arg0, int arg1) {
    int s0 = arg0;
    int s1 = arg1;
    int v0 = func_00535780(func_00536CF8(arg0, arg1));
    if (v0 == 0) {
        long long t0 = func_00531640(s0, s1);
        int t1 = func_00535780(func_00536D38(arg0, arg1));
        v0 = (t1 == 0) ? t0 : t1;
    }
    return v0;
}
}
