/* compiler: ee-gcc2.96-no-strict-aliasing */
extern int PDISTD__UNIT_MANAGER[];
extern char D_006A37E0[];
extern "C" float func_00472C28(int *, float); // MIPS: a0 = UNIT_MANAGER, f12 = this call's own f12 (untouched pass-through)
extern "C" char *func_00472898(int *);
extern "C" double fptodp(float);
extern "C" int func_0057DA20(char *, const char *, ...);
struct Obj { int first; char text[0xB0]; void update(float f) __asm__ /* MIPS: f12 param passed through to func_00472C28 */("_func_003E02C8"); };
void Obj::update(float f) {
 int *p=PDISTD__UNIT_MANAGER;
 float x=func_00472C28(p, f);
 char *buf=text;
 char *s=func_00472898(p);
 const char *fmt=D_006A37E0;
 func_0057DA20(buf,fmt,fptodp(x),s);
}
