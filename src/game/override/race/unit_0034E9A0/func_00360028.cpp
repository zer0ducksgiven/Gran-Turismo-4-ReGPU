extern "C" float func_0034FCC0(char *self, int index, float *out);
/* port: Rygar Edition's wet road (runtime/rygar_weather.c): GT4's own noise for its wet courses, over a quieter dry one */
extern "C" int gt4_rygar_weather_splash(void *car, int wheel);
extern "C" void func_00360028(char *arg0, int arg1, float *arg2, float *arg3, float fparg0, float fparg1) {
    char *p;
    int v;
    struct { float v; char pad[60]; } tmp__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    float &tmp = tmp__gt4buf.v;
    p = arg0 + arg1 * 0xEC;
    v = (unsigned char)p[0x1ED];
    if (v < 10) {
        if (v < 7 && v != 0) {
            return;
        }
    } else if (v != 12) {
        return;
    }
    *arg2 = fparg0 * func_0034FCC0(arg0, arg1, &tmp);
    *arg3 = fparg1 * tmp;
    if (gt4_rygar_weather_splash(arg0, arg1)) /* port */
        *arg2 *= 0.4f;
}
