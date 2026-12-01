/* atof: strtod(s, 0). port: the decomp returned int, so the double strtod leaves on the x87 stack
   was never popped, and callers declared int read eax instead of the value. */
extern "C" double func_0057ECD0(const char *str, char **endptr);
extern "C" double func_005A2F70(const char *s) {
    return func_0057ECD0(s, 0);
}
