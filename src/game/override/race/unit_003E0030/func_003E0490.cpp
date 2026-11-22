/* compiler: ee-gcc2.96-no-strict-aliasing */
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
extern int PDISTD__UNIT_MANAGER[];
extern char D_006A37F8[];
extern "C" float func_00472940(int *, float);
extern "C" char *func_00472680(int *);
extern "C" double fptodp(float);
extern "C" int func_0057DA20(char *, const char *, ...);
struct Obj { int first; char text[0xB0]; int flag; };
extern "C" void func_003E0490(Obj *self, float v) {
 int *p=PDISTD__UNIT_MANAGER;
 char *buf=self->text;
 float x=func_00472940(p, v);
 char *s=func_00472680(p);
 const char *fmt=D_006A37F8;
 func_0057DA20(buf,fmt,fptodp(x+0x1.47ae14p-8f),s);
 self->flag=1;
}
