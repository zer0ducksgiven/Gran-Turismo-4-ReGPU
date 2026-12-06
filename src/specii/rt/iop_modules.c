/* IOP module loading for the Spec II build: the IOP side is native (src/hal/iop*.cpp), so nothing is
 * loaded, as in the retail build (src/game/runtime/game_native.c, 0x00577610). The module name goes to
 * the log. */
#include "../ee_ctx.h"

extern void gt4_tty(const char *s, int len);

/* 0x005242A0 (dir, name, suffix, argsize, args) (retail 0x00577610): load an IOP module */
void f_005242A0(EeCtx *c)
{
    char line[160];
    int n = 0;
    const char *pre = "[iop module] ";
    while (*pre && n < 150)
        line[n++] = *pre++;
    for (int i = 0; i < 3; i++)
        for (const char *p = (const char *)E_PTR(G32(4 + i)); G32(4 + i) && *p && n < 150; p++)
            line[n++] = *p;
    line[n++] = '\n';
    gt4_tty(line, n);
}
