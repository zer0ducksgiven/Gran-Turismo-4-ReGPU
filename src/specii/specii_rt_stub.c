/* specii_rt_stub.c: a minimal runtime for the Spec II whole-program recompilation, enough to check that
 * the generated code links stand-alone (tools/recomp_full.py --compile --link).  Every hook just traps:
 * the real ones come from the host (stage A3/A4).  Not part of the shipped build.
 *
 * Exports gt4s_link_entry(), the entry point of the link check: it calls the translation of the
 * image's entry point (0x100008) through the dispatcher, which references every translated function. */
#include "ee_ctx.h"

static void stub_fail(void) { __builtin_trap(); }

void gt4s_call_miss(EeCtx *c, uint32_t target) { (void)c; (void)target; stub_fail(); }
void gt4s_bad_jump(EeCtx *c, uint32_t pc, uint32_t target) { (void)c; (void)pc; (void)target; stub_fail(); }
void gt4s_syscall(EeCtx *c, uint32_t code) { (void)c; (void)code; stub_fail(); }
void gt4s_trap(EeCtx *c, uint32_t pc, uint32_t word) { (void)c; (void)pc; (void)word; stub_fail(); }
void gt4s_unhandled(EeCtx *c, uint32_t pc, uint32_t word) { (void)c; (void)pc; (void)word; stub_fail(); }
uint32_t gt4s_mfc0(EeCtx *c, uint32_t reg) { (void)c; (void)reg; stub_fail(); return 0; }
void gt4s_mtc0(EeCtx *c, uint32_t reg, uint32_t value) { (void)c; (void)reg; (void)value; stub_fail(); }
void gt4s_cop0(EeCtx *c, uint32_t pc, uint32_t word) { (void)c; (void)pc; (void)word; stub_fail(); }
void gt4s_vcallms(EeCtx *c, uint32_t addr) { (void)c; (void)addr; stub_fail(); }

void gt4s_link_entry(void)
{
    static EeCtx ctx;
    gt4s_call(&ctx, 0x100008);
}
