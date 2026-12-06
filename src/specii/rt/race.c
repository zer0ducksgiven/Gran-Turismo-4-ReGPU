/* Race debug switches the retail build has as decomp overrides, here as wrappers around the
 * translated Spec II functions. Spec II addresses. */
#include "../ee_ctx.h"

extern int gt4_envflag(const char *name);

/* 0x0020F8B0 DynamicsConductor::getEachEntrantInfo_TypicalRace(self, index, a*, b*, kind*, c*)
   (retail 0x0034CE48). GT4_AUTODRIVE=1 hands the player's car to the B-spec driver: a player kind 0
   becomes 1, which takes the same "typical" tail. */
void f_0020F8B0_t(EeCtx *c);
void f_0020F8B0(EeCtx *c)
{
    static int autodrive = -1;
    const uint32_t kind = G32(8);
    f_0020F8B0_t(c);
    if (autodrive < 0)
        autodrive = gt4_envflag("GT4_AUTODRIVE");
    if (autodrive && *(uint32_t *)E_PTR(kind) == 0)
        *(uint32_t *)E_PTR(kind) = 1;
}
