/* compiler: ee-gcc2.96-no-strict-aliasing */
extern char D_00846640[];
extern "C" unsigned long long func_00485BA0(const char *);
extern "C" int func_004859A0(void *, unsigned long long);
extern "C" long long func_0060A410(void *, int);
extern "C" void func_0045FFF8(int index, unsigned select, int mode, float volume);

/* Port: the draft called func_0045FFF8 as a member function, which on this target passes the
   object in ecx and the float second: the index became the select and the volume was lost, so
   no music stream (default_quick, the race BGM) ever started. The EE call is a plain one:
   (object, select, mode) with the volume in f12. */
extern "C" void func_00460220(const char *name, unsigned select, float volume, int mode) {
    int i = func_004859A0(D_00846640, func_00485BA0(name));
    if (i >= 0)
        func_0045FFF8((int)func_0060A410(D_00846640, i), select, mode, volume);
}
