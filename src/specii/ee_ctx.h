/* ee_ctx.h: the register context and instruction macros of the Spec II whole-program recompilation.
 *
 * tools/recomp_full.py turns every function of the Spec II image into `void f_XXXXXXXX(EeCtx *c)`.
 * Arguments and results stay in the registers where the EE put them; there are no per-function C
 * signatures.  The generated code is a sequence of the E_* macros below, one per MIPS instruction.
 *
 * Conventions
 *  - Guest address == host address (src/hal/memory.*): a load or store is a plain pointer access.
 *    Nothing here special-cases hardware; the boundary stage (A3) replaces functions that touch it.
 *  - GPRs are 128 bits (ee_q).  Scalar code uses the low 64 bits (GP(n)); 32-bit results are sign
 *    extended to 64.  Only MMI, lq/sq and qmfc2/qmtc2 touch the upper 64 bits.
 *  - The generated functions take `EeCtx *restrict c`: guest memory never overlaps the context, so
 *    clang may keep registers in host registers between guest loads/stores within a function.
 *  - FPU registers hold raw float bits.  Arithmetic goes through gt4s_f* (ee_fpu.c), the EE's
 *    non-IEEE single precision bit for bit (no NaN/Inf, truncation, saturation), unless
 *    GT4S_FPU_FAST is defined (then host floats with the EE's saturation of x/0).
 *  - VU0 macro mode (COP2) works on c->vf; VCALLMS goes to gt4s_vcallms().
 *  - Code is never executed from RAM.  Each function starts with E_DIRTY: if its code in memory is not
 *    what it was translated from, rt/interp.c interprets it instead (see gt4s_fn_range).
 *
 * Runtime hooks the host must provide are declared at the end (gt4s_*); src/specii/specii_rt_stub.c
 * is a minimal implementation used to check that the generated code links.
 *
 * ABI version: bump when EeCtx's layout or a macro's meaning changes.
 */
#ifndef GT4S_EE_CTX_H
#define GT4S_EE_CTX_H

#include <stdint.h>
#include <stddef.h>

#define GT4S_CTX_ABI 1

#ifdef __cplusplus
extern "C" {
#endif

#define GT4S_INLINE static inline __attribute__((always_inline))

/* ---------------------------------------------------------------------------------------------- state */

/* One 128-bit EE register (or VU0 vf register viewed as integers). */
typedef union __attribute__((aligned(16))) ee_q {
    uint64_t d[2];
    int64_t sd[2];
    uint32_t w[4];
    int32_t sw[4];
    uint16_t h[8];
    int16_t sh[8];
    uint8_t b[16];
    int8_t sb[16];
} ee_q;

/* A VU0 vector register: x y z w. */
typedef union __attribute__((aligned(16))) vu_vec {
    float f[4];
    uint32_t u[4];
    int32_t s[4];
} vu_vec;

typedef struct EeCtx {
    ee_q gpr[32];            /* gpr[0] is always zero; nothing writes it */
    uint64_t hi, lo;         /* HI/LO (64 bit each) */
    uint64_t hi1, lo1;       /* the second pipeline's HI1/LO1 (MMI) */
    uint32_t sa;             /* shift amount register, in BITS (mtsab/mtsah/mtsa), used by qfsrv */
    uint32_t entry;          /* mid-function entry selector: set by an entry stub, consumed by the function */

    uint32_t f[32];          /* FPU registers, raw float bits */
    uint32_t facc;           /* FPU accumulator, raw float bits */
    uint32_t fcr31;          /* FCR31 without the condition bit */
    uint32_t fpcond;         /* FCR31 bit 23 (the C flag): 0 or 1 */

    vu_vec vf[32];           /* VU0 vf0..vf31 (vf0 is 0,0,0,1 and never written) */
    vu_vec vacc;             /* VU0 ACC */
    float vq;                /* VU0 Q */
    float vi_i;              /* VU0 I */
    uint32_t vr;             /* VU0 R (23 bit LFSR state with the exponent of 1.0) */
    uint32_t vi[32];         /* vi0..vi15 (16 bit, vi0 is 0) and the control registers vi16..vi31
                                (16 status, 17 MAC, 18 clip, 27 CMSAR0, 28 FBRST, ...) */
    uint32_t vu0_busy;       /* COP2 condition (bc2t/bc2f): 1 while a micro program runs; calls are synchronous: 0 */

    void *host;              /* the host's own pointer (thread, bridge state); never touched by the translation */
} EeCtx;

/* A jump to another translated function that ends the current one: a guaranteed tail call (same signature) */
#define E_TAIL(fn)  do { __attribute__((musttail)) return fn(c); } while (0)
/* The back edge of a loop that stores nothing (tools/recomp_full.py spin_loop): memory is read afresh
   each time round, and pending interrupts run (rt/specii_rt.c), as on the EE where they preempt. */
void gt4s_spin(EeCtx *c);
#define E_SPIN()    do { __asm__ volatile("" ::: "memory"); gt4s_spin(c); } while (0)

#define GP(n)   (c->gpr[n].d[0])
#define GPH(n)  (c->gpr[n].d[1])
#define G32(n)  ((uint32_t)c->gpr[n].d[0])
#define S64(n)  ((int64_t)c->gpr[n].d[0])
#define SX(x)   ((uint64_t)(int64_t)(int32_t)(x))
#define E_PTR(a)     ((void *)(uintptr_t)(uint32_t)(a))
#define E_EA(s, off) ((uint32_t)(GP(s) + (uint64_t)(int64_t)(off)))

/* ---------------------------------------------------------------------------------------------- hooks */

/* functable.c: every translated function and mid-function entry, sorted by guest address */
typedef void (*gt4s_fn)(EeCtx *restrict c);
typedef struct gt4s_fn_entry { uint32_t addr; gt4s_fn fn; } gt4s_fn_entry;
extern const gt4s_fn_entry gt4s_functable[];
extern const uint32_t gt4s_functable_count;
gt4s_fn gt4s_find(uint32_t addr);   /* the translation at exactly this address, or 0 */

/* functable.c: per translated function (in address order) the code it was translated from: the range
   its instructions span and a hash of the words there.  A function whose words in memory hash otherwise
   (the disc differs from the image the build used, or code was rewritten at run time) is dirty: its
   translation hands over to the interpreter (rt/interp.c) on entry.  flags bit 0: a host override. */
typedef struct gt4s_fn_range { uint32_t start, lo, hi, hash, flags; } gt4s_fn_range;
extern const gt4s_fn_range gt4s_fnrange[];
extern const uint32_t gt4s_fnrange_count;
extern const uint32_t gt4s_code_hi;        /* end of the translated code */
extern const uint32_t gt4s_setjmp_addr;    /* setjmp (recomp_full.py SETJMP_ADDRS) */
extern uint8_t gt4s_dirty[];
/* Interpret the guest code at pc as a function (returns when it jumps to the ra it was entered with) */
void gt4s_interp(EeCtx *c, uint32_t pc);
/* the prologue of every translated function: hand over when the function's code changed */
#define E_DIRTY(idx, addr) do { if (__builtin_expect(gt4s_dirty[idx], 0)) { gt4s_interp(c, addr); return; } } while (0)

/* Dispatch to the translation of the guest function or entry at `target` (functable.c).  An address
   without a translation goes to gt4s_call_miss. */
void gt4s_call(EeCtx *c, uint32_t target);
void gt4s_call_miss(EeCtx *c, uint32_t target);
/* A jump through a register that is not a return (jr rX): the same dispatch as gt4s_call (functable.c);
   the generated code returns after it. */
void gt4s_jump(EeCtx *c, uint32_t target);
/* A computed jump whose target is not in the recovered jump table, or a branch/jump/fall-through to an
   address with no translation (data, padding).  pc is the jumping instruction (or the fall-through source). */
void gt4s_bad_jump(EeCtx *c, uint32_t pc, uint32_t target);
void gt4s_syscall(EeCtx *c, uint32_t code);
/* break and the conditional traps (teq, tge, ...): pc, instruction word. */
void gt4s_trap(EeCtx *c, uint32_t pc, uint32_t word);
/* An instruction the translator has no semantics for. */
void gt4s_unhandled(EeCtx *c, uint32_t pc, uint32_t word);
/* Car physics in ticks (rt/physics.c, rt/physics_nested.c; tools/recomp_full.py tick_dt.txt and
   gen_patches.txt): the ticks this frame, a spring's 1/60 s as a tick, the wheel contact's air test. */
extern int gt4s_phys_div;
uint32_t gt4s_phys_tick_dt(void);
extern uint32_t gt4s_wheel_acc;
int gt4s_wheel_air(EeCtx *c);
/* COP0: mfc0/mtc0, and gt4s_cop0 for the privileged ei, di, eret, tlbr..tlbp and bc0x */
uint32_t gt4s_mfc0(EeCtx *c, uint32_t reg);
void gt4s_mtc0(EeCtx *c, uint32_t reg, uint32_t value);
void gt4s_cop0(EeCtx *c, uint32_t pc, uint32_t word);
/* VCALLMS / VCALLMSR: run the VU0 micro program at byte address `addr` (imm15 * 8) on c's vf/vi. */
void gt4s_vcallms(EeCtx *c, uint32_t addr);
/* setjmp/longjmp across translated code: the host buffer (__builtin_setjmp, 5 pointers) for the guest
   jmp_buf at `guest_buf` (rt/sdk.c). Translated calls to setjmp take it; the longjmp override uses it. */
void **gt4s_sj_buf(uint32_t guest_buf);

/* ---------------------------------------------------------------------------------------------- FPU */

#ifndef GT4S_FPU_FAST
/* ee_fpu_inline.h: the EE's add, subtract, multiply and conversions on raw bits, inlined; ee_fpu.c:
   its divide and square root. */
#include "ee_fpu_inline.h"
uint32_t gt4s_fdiv(uint32_t a, uint32_t b);
uint32_t gt4s_fsqrt(uint32_t a);
uint32_t gt4s_frsqrt(uint32_t s, uint32_t t);
#else
GT4S_INLINE float gt4s_bf(uint32_t x) { union { uint32_t u; float f; } v; v.u = x; return v.f; }
GT4S_INLINE uint32_t gt4s_fb(float x) { union { uint32_t u; float f; } v; v.f = x; return v.u; }
GT4S_INLINE uint32_t gt4s_fadd(uint32_t a, uint32_t b) { return gt4s_fb(gt4s_bf(a) + gt4s_bf(b)); }
GT4S_INLINE uint32_t gt4s_fsub(uint32_t a, uint32_t b) { return gt4s_fb(gt4s_bf(a) - gt4s_bf(b)); }
GT4S_INLINE uint32_t gt4s_fmul(uint32_t a, uint32_t b) { return gt4s_fb(gt4s_bf(a) * gt4s_bf(b)); }
GT4S_INLINE uint32_t gt4s_fdiv(uint32_t a, uint32_t b) {
    if (!(b & 0x7F800000u)) return ((a ^ b) & 0x80000000u) | 0x7FFFFFFFu;
    return gt4s_fb(gt4s_bf(a) / gt4s_bf(b));
}
GT4S_INLINE uint32_t gt4s_fsqrt(uint32_t a) { return gt4s_fb(__builtin_sqrtf(gt4s_bf(a & 0x7FFFFFFFu))); }
GT4S_INLINE uint32_t gt4s_frsqrt(uint32_t s, uint32_t t) { return gt4s_fdiv(s, gt4s_fsqrt(t)); }
GT4S_INLINE uint32_t gt4s_cvtsw(int32_t v) { return gt4s_fb((float)v); }
GT4S_INLINE int32_t gt4s_cvtws(uint32_t a) {
    float f = gt4s_bf(a);
    return f >= 2147483648.0f ? 0x7FFFFFFF : f <= -2147483648.0f ? (int32_t)0x80000000u : (int32_t)f;
}
#endif

/* c.eq/c.lt/c.le: exponent 0 is zero and no pattern is a NaN, so the floats order as sign-magnitude
   integers.  Returns -1, 0, 1. */
GT4S_INLINE int32_t gt4s_fcmp(uint32_t a, uint32_t b)
{
    int32_t x = (a & 0x7F800000u) ? (int32_t)((a >> 31) ? a ^ 0x7FFFFFFFu : a) : 0;
    int32_t y = (b & 0x7F800000u) ? (int32_t)((b >> 31) ? b ^ 0x7FFFFFFFu : b) : 0;
    return (x > y) - (x < y);
}

#define E_ADD_S(d, s, t)   (c->f[d] = gt4s_fadd(c->f[s], c->f[t]))
#define E_SUB_S(d, s, t)   (c->f[d] = gt4s_fsub(c->f[s], c->f[t]))
#define E_MUL_S(d, s, t)   (c->f[d] = gt4s_fmul(c->f[s], c->f[t]))
#define E_DIV_S(d, s, t)   (c->f[d] = gt4s_fdiv(c->f[s], c->f[t]))
#define E_SQRT_S(d, t)     (c->f[d] = gt4s_fsqrt(c->f[t]))
#define E_RSQRT_S(d, s, t) (c->f[d] = gt4s_frsqrt(c->f[s], c->f[t]))
#define E_ABS_S(d, s)      (c->f[d] = c->f[s] & 0x7FFFFFFFu)
#define E_NEG_S(d, s)      (c->f[d] = c->f[s] ^ 0x80000000u)
#define E_MOV_S(d, s)      (c->f[d] = c->f[s])
#define E_ADDA_S(s, t)     (c->facc = gt4s_fadd(c->f[s], c->f[t]))
#define E_SUBA_S(s, t)     (c->facc = gt4s_fsub(c->f[s], c->f[t]))
#define E_MULA_S(s, t)     (c->facc = gt4s_fmul(c->f[s], c->f[t]))
#define E_MADD_S(d, s, t)  (c->f[d] = gt4s_fadd(c->facc, gt4s_fmul(c->f[s], c->f[t])))
#define E_MSUB_S(d, s, t)  (c->f[d] = gt4s_fsub(c->facc, gt4s_fmul(c->f[s], c->f[t])))
#define E_MADDA_S(s, t)    (c->facc = gt4s_fadd(c->facc, gt4s_fmul(c->f[s], c->f[t])))
#define E_MSUBA_S(s, t)    (c->facc = gt4s_fsub(c->facc, gt4s_fmul(c->f[s], c->f[t])))
#define E_CVT_W_S(d, s)    (c->f[d] = (uint32_t)gt4s_cvtws(c->f[s]))
#define E_CVT_S_W(d, s)    (c->f[d] = gt4s_cvtsw((int32_t)c->f[s]))
#define E_MAX_S(d, s, t)   (c->f[d] = gt4s_fcmp(c->f[s], c->f[t]) > 0 ? c->f[s] : c->f[t])
#define E_MIN_S(d, s, t)   (c->f[d] = gt4s_fcmp(c->f[s], c->f[t]) < 0 ? c->f[s] : c->f[t])
#define E_C_F_S()          (c->fpcond = 0)
#define E_C_EQ_S(s, t)     (c->fpcond = gt4s_fcmp(c->f[s], c->f[t]) == 0)
#define E_C_LT_S(s, t)     (c->fpcond = gt4s_fcmp(c->f[s], c->f[t]) < 0)
#define E_C_LE_S(s, t)     (c->fpcond = gt4s_fcmp(c->f[s], c->f[t]) <= 0)
#define E_MFC1(t, d)       (GP(t) = SX(c->f[d]))
#define E_MTC1(t, d)       (c->f[d] = (uint32_t)GP(t))
#define E_LWC1(ft, s, off) (c->f[ft] = *(uint32_t *)E_PTR(E_EA(s, off)))
#define E_SWC1(ft, s, off) (*(uint32_t *)E_PTR(E_EA(s, off)) = c->f[ft])
/* cfc1/ctc1: FCR0 is the revision (0x2E00), FCR31 the control/status with the C flag at bit 23 */
GT4S_INLINE uint32_t gt4s_cfc1(const EeCtx *c, uint32_t idx)
{
    return idx == 31 ? (c->fcr31 & ~0x800000u) | (c->fpcond << 23) : idx == 0 ? 0x2E00u : 0u;
}
GT4S_INLINE void gt4s_ctc1(EeCtx *c, uint32_t idx, uint32_t v)
{
    /* FCR31 keeps only the C flag, the cause bits (I D O U) and the sticky flags (SI SD SO SU): 0x0083C078 */
    if (idx == 31) { c->fcr31 = v & 0x0003C078u; c->fpcond = (v >> 23) & 1; }
}
#define E_CFC1(t, idx)     (GP(t) = SX(gt4s_cfc1(c, idx)))
#define E_CTC1(t, idx)     gt4s_ctc1(c, idx, (uint32_t)GP(t))

/* ---------------------------------------------------------------------------------------------- integer */

#define E_LI(t, v)         (GP(t) = (v))
#define E_ADDU(d, s, t)    (GP(d) = SX(G32(s) + G32(t)))
#define E_SUBU(d, s, t)    (GP(d) = SX(G32(s) - G32(t)))
#define E_DADDU(d, s, t)   (GP(d) = GP(s) + GP(t))
#define E_DSUBU(d, s, t)   (GP(d) = GP(s) - GP(t))
#define E_AND(d, s, t)     (GP(d) = GP(s) & GP(t))
#define E_OR(d, s, t)      (GP(d) = GP(s) | GP(t))
#define E_XOR(d, s, t)     (GP(d) = GP(s) ^ GP(t))
#define E_NOR(d, s, t)     (GP(d) = ~(GP(s) | GP(t)))
#define E_SLT(d, s, t)     (GP(d) = S64(s) < S64(t))
#define E_SLTU(d, s, t)    (GP(d) = GP(s) < GP(t))
#define E_MOVE(d, s)       (GP(d) = GP(s))
#define E_ADDIU(t, s, i)   (GP(t) = SX(G32(s) + (uint32_t)(int32_t)(i)))
#define E_DADDIU(t, s, i)  (GP(t) = GP(s) + (uint64_t)(int64_t)(i))
#define E_SLTI(t, s, i)    (GP(t) = S64(s) < (int64_t)(i))
#define E_SLTIU(t, s, i)   (GP(t) = GP(s) < (uint64_t)(int64_t)(i))
#define E_ANDI(t, s, i)    (GP(t) = GP(s) & (uint64_t)(i))
#define E_ORI(t, s, i)     (GP(t) = GP(s) | (uint64_t)(i))
#define E_XORI(t, s, i)    (GP(t) = GP(s) ^ (uint64_t)(i))
#define E_SLL(d, t, sa)    (GP(d) = SX(G32(t) << (sa)))
#define E_SRL(d, t, sa)    (GP(d) = SX(G32(t) >> (sa)))
#define E_SRA(d, t, sa)    (GP(d) = SX((int32_t)G32(t) >> (sa)))
#define E_SLLV(d, t, s)    (GP(d) = SX(G32(t) << (G32(s) & 31)))
#define E_SRLV(d, t, s)    (GP(d) = SX(G32(t) >> (G32(s) & 31)))
#define E_SRAV(d, t, s)    (GP(d) = SX((int32_t)G32(t) >> (G32(s) & 31)))
#define E_DSLL(d, t, sa)   (GP(d) = GP(t) << (sa))
#define E_DSRL(d, t, sa)   (GP(d) = GP(t) >> (sa))
#define E_DSRA(d, t, sa)   (GP(d) = (uint64_t)(S64(t) >> (sa)))
#define E_DSLLV(d, t, s)   (GP(d) = GP(t) << (GP(s) & 63))
#define E_DSRLV(d, t, s)   (GP(d) = GP(t) >> (GP(s) & 63))
#define E_DSRAV(d, t, s)   (GP(d) = (uint64_t)(S64(t) >> (GP(s) & 63)))
#define E_MOVZ(d, s, t)    do { if (GP(t) == 0) GP(d) = GP(s); } while (0)
#define E_MOVN(d, s, t)    do { if (GP(t) != 0) GP(d) = GP(s); } while (0)

/* HI/LO.  mult/multu/div/divu use hi/lo, the MMI forms with a 1 suffix hi1/lo1.  The R5900 forms of
   mult/multu/madd also copy LO to rd: the generator adds E_MFLO for that. */
#define E_MFHI(d)  (GP(d) = c->hi)
#define E_MFLO(d)  (GP(d) = c->lo)
#define E_MTHI(s)  (c->hi = GP(s))
#define E_MTLO(s)  (c->lo = GP(s))
#define E_MFHI1(d) (GP(d) = c->hi1)
#define E_MFLO1(d) (GP(d) = c->lo1)
#define E_MTHI1(s) (c->hi1 = GP(s))
#define E_MTLO1(s) (c->lo1 = GP(s))

GT4S_INLINE void e_mul(uint64_t *hi, uint64_t *lo, int32_t a, int32_t b, int acc)
{
    int64_t base = acc ? (int64_t)(((uint64_t)(uint32_t)*hi << 32) | (uint32_t)*lo) : 0;
    int64_t m = base + (int64_t)a * (int64_t)b;
    *lo = SX((uint32_t)m);
    *hi = SX((uint32_t)((uint64_t)m >> 32));
}
GT4S_INLINE void e_mulu(uint64_t *hi, uint64_t *lo, uint32_t a, uint32_t b, int acc)
{
    uint64_t base = acc ? (((uint64_t)(uint32_t)*hi << 32) | (uint32_t)*lo) : 0;
    uint64_t m = base + (uint64_t)a * (uint64_t)b;
    *lo = SX((uint32_t)m);
    *hi = SX((uint32_t)(m >> 32));
}
/* div: a zero divisor gives LO = -1 or 1 (by the dividend's sign) and HI = dividend; INT_MIN / -1 gives
   LO = INT_MIN, HI = 0 (R5900 / PCSX2) */
GT4S_INLINE void e_div(uint64_t *hi, uint64_t *lo, int32_t a, int32_t b)
{
    if (b == 0) { *lo = a < 0 ? 1 : (uint64_t)-1; *hi = SX(a); }
    else if (a == (int32_t)0x80000000 && b == -1) { *lo = SX(a); *hi = 0; }
    else { *lo = SX(a / b); *hi = SX(a % b); }
}
GT4S_INLINE void e_divu(uint64_t *hi, uint64_t *lo, uint32_t a, uint32_t b)
{
    if (b == 0) { *lo = (uint64_t)-1; *hi = SX(a); }
    else { *lo = SX(a / b); *hi = SX(a % b); }
}
#define E_MULT(s, t)    e_mul(&c->hi, &c->lo, (int32_t)G32(s), (int32_t)G32(t), 0)
#define E_MULTU(s, t)   e_mulu(&c->hi, &c->lo, G32(s), G32(t), 0)
#define E_MADD(s, t)    e_mul(&c->hi, &c->lo, (int32_t)G32(s), (int32_t)G32(t), 1)
#define E_MADDU(s, t)   e_mulu(&c->hi, &c->lo, G32(s), G32(t), 1)
#define E_DIV(s, t)     e_div(&c->hi, &c->lo, (int32_t)G32(s), (int32_t)G32(t))
#define E_DIVU(s, t)    e_divu(&c->hi, &c->lo, G32(s), G32(t))
#define E_MULT1(s, t)   e_mul(&c->hi1, &c->lo1, (int32_t)G32(s), (int32_t)G32(t), 0)
#define E_MULTU1(s, t)  e_mulu(&c->hi1, &c->lo1, G32(s), G32(t), 0)
#define E_MADD1(s, t)   e_mul(&c->hi1, &c->lo1, (int32_t)G32(s), (int32_t)G32(t), 1)
#define E_MADDU1(s, t)  e_mulu(&c->hi1, &c->lo1, G32(s), G32(t), 1)
#define E_DIV1(s, t)    e_div(&c->hi1, &c->lo1, (int32_t)G32(s), (int32_t)G32(t))
#define E_DIVU1(s, t)   e_divu(&c->hi1, &c->lo1, G32(s), G32(t))

/* SA (bits).  mtsab: byte amount (rs ^ imm) & 15; mtsah: halfword amount (rs ^ imm) & 7 */
#define E_MFSA(d)        (GP(d) = c->sa)
#define E_MTSA(s)        (c->sa = G32(s) & 127u)
#define E_MTSAB(s, imm)  (c->sa = (((G32(s) & 15u) ^ ((uint32_t)(imm) & 15u)) << 3))
#define E_MTSAH(s, imm)  (c->sa = (((G32(s) & 7u) ^ ((uint32_t)(imm) & 7u)) << 4))

/* ---------------------------------------------------------------------------------------------- memory */

#define E_LB(t, s, o)   (GP(t) = (uint64_t)(int64_t)*(int8_t *)E_PTR(E_EA(s, o)))
#define E_LBU(t, s, o)  (GP(t) = *(uint8_t *)E_PTR(E_EA(s, o)))
#define E_LH(t, s, o)   (GP(t) = (uint64_t)(int64_t)*(int16_t *)E_PTR(E_EA(s, o)))
#define E_LHU(t, s, o)  (GP(t) = *(uint16_t *)E_PTR(E_EA(s, o)))
#define E_LW(t, s, o)   (GP(t) = SX(*(int32_t *)E_PTR(E_EA(s, o))))
#define E_LWU(t, s, o)  (GP(t) = *(uint32_t *)E_PTR(E_EA(s, o)))
#define E_LD(t, s, o)   (GP(t) = *(uint64_t *)E_PTR(E_EA(s, o)))
/* a load into $zero still reads (a device register); the value is discarded */
#define E_LOAD0(ty, s, o) ((void)*(volatile ty *)E_PTR(E_EA(s, o)))
#define E_SB(t, s, o)   (*(uint8_t *)E_PTR(E_EA(s, o)) = (uint8_t)GP(t))
#define E_SH(t, s, o)   (*(uint16_t *)E_PTR(E_EA(s, o)) = (uint16_t)GP(t))
#define E_SW(t, s, o)   (*(uint32_t *)E_PTR(E_EA(s, o)) = (uint32_t)GP(t))
/* sw in a function that addresses the device registers: a store into VIF0's (0x10003800-0x10003BFF)
   or to channel 0's CHCR is reported: VIF0 runs then (hal/dmac.cpp Ch0Service), as the hardware would */
void gt4s_io_store(EeCtx *c, uint32_t addr);
#define E_SD(t, s, o)   (*(uint64_t *)E_PTR(E_EA(s, o)) = GP(t))

/* Loads and stores in a function that addresses the device registers (a lui 0x1000 base). The IPU's
   pages (its registers, its FIFOs, the DMA channel page of channels 3 and 4, the DMAC control page)
   go to hal/ipu.cpp directly: the pages are no-access, and the trap behind them costs an exception per
   access, which held the movies to a picture every second or so. Anything else is plain memory. */
uint32_t gt4_ipu_rd(uint32_t address);
void gt4_ipu_wr(uint32_t address, uint32_t value);
uint64_t gt4_ipu_rd64(uint32_t address);
void gt4_ipu_wr128(uint32_t address, const void *qword);
GT4S_INLINE int e_ipu_page(uint32_t a)
{
    const uint32_t p = a & 0xFFFFF000u;
    return p == 0x10002000u || p == 0x10007000u || p == 0x1000B000u || p == 0x1000E000u;
}
#define E_LW_IO(t, s, o)  do { const uint32_t a_ = E_EA(s, o); if (e_ipu_page(a_)) GP(t) = SX(gt4_ipu_rd(a_)); else E_LW(t, s, o); } while (0)
#define E_LWU_IO(t, s, o) do { const uint32_t a_ = E_EA(s, o); if (e_ipu_page(a_)) GP(t) = gt4_ipu_rd(a_); else E_LWU(t, s, o); } while (0)
#define E_LD_IO(t, s, o)  do { const uint32_t a_ = E_EA(s, o); if (e_ipu_page(a_)) GP(t) = gt4_ipu_rd64(a_); else E_LD(t, s, o); } while (0)
#define E_LOAD0_IO(ty, s, o) do { const uint32_t a_ = E_EA(s, o); if (e_ipu_page(a_)) (void)gt4_ipu_rd(a_); else E_LOAD0(ty, s, o); } while (0)
/* a store into VIF0's registers (0x10003800-0x10003BFF) or to channel 0's CHCR is also reported: VIF0
   runs then (hal/dmac.cpp Ch0Service), as the hardware would */
#define E_SW_IO(t, s, o) do { const uint32_t a_ = E_EA(s, o); if (e_ipu_page(a_)) { gt4_ipu_wr(a_, (uint32_t)GP(t)); break; } E_SW(t, s, o);                               if ((a_ & 0x1FFFFC00u) == 0x10003800u || (a_ & 0x1FFFFFF0u) == 0x10008000u) gt4s_io_store(c, a_ & 0x1FFFFFFFu); } while (0)
#define E_SD_IO(t, s, o) do { const uint32_t a_ = E_EA(s, o); if (e_ipu_page(a_)) { gt4_ipu_wr(a_, (uint32_t)GP(t)); gt4_ipu_wr(a_ + 4, (uint32_t)(GP(t) >> 32)); }                               else E_SD(t, s, o); } while (0)

/* lwl/lwr/swl/swr/ldl/ldr/sdl/sdr (little endian), as PCSX2 */
GT4S_INLINE uint64_t e_lwl(uint64_t old, uint32_t a)
{
    uint32_t sh = (a & 3) << 3, mem = *(uint32_t *)E_PTR(a & ~3u);
    return SX(((uint32_t)old & (0x00FFFFFFu >> sh)) | (mem << (24 - sh)));
}
GT4S_INLINE uint64_t e_lwr(uint64_t old, uint32_t a)
{
    uint32_t sh = (a & 3) << 3, mem = *(uint32_t *)E_PTR(a & ~3u);
    if (!sh) return SX(mem);
    return (old & 0xFFFFFFFF00000000ull) | (((uint32_t)old & (0xFFFFFFFFu << (32 - sh))) | (mem >> sh));
}
GT4S_INLINE void e_swl(uint64_t v, uint32_t a)
{
    uint32_t sh = (a & 3) << 3, *p = (uint32_t *)E_PTR(a & ~3u);
    *p = ((uint32_t)v >> (24 - sh)) | (*p & (0xFFFFFF00u << sh));
}
GT4S_INLINE void e_swr(uint64_t v, uint32_t a)
{
    uint32_t sh = (a & 3) << 3, *p = (uint32_t *)E_PTR(a & ~3u);
    *p = ((uint32_t)v << sh) | (*p & (0x00FFFFFFu >> (24 - sh)));
}
GT4S_INLINE uint64_t e_ldl(uint64_t old, uint32_t a)
{
    uint32_t sh = (a & 7) << 3;
    uint64_t mem = *(uint64_t *)E_PTR(a & ~7u);
    return (old & (0x00FFFFFFFFFFFFFFull >> sh)) | (mem << (56 - sh));
}
GT4S_INLINE uint64_t e_ldr(uint64_t old, uint32_t a)
{
    uint32_t sh = (a & 7) << 3;
    uint64_t mem = *(uint64_t *)E_PTR(a & ~7u);
    return (old & (0xFFFFFFFFFFFFFF00ull << (56 - sh))) | (mem >> sh);
}
GT4S_INLINE void e_sdl(uint64_t v, uint32_t a)
{
    uint32_t sh = (a & 7) << 3;
    uint64_t *p = (uint64_t *)E_PTR(a & ~7u);
    *p = (v >> (56 - sh)) | (*p & (0xFFFFFFFFFFFFFF00ull << sh));
}
GT4S_INLINE void e_sdr(uint64_t v, uint32_t a)
{
    uint32_t sh = (a & 7) << 3;
    uint64_t *p = (uint64_t *)E_PTR(a & ~7u);
    *p = (v << sh) | (*p & (0x00FFFFFFFFFFFFFFull >> (56 - sh)));
}
#define E_LWL(t, s, o) (GP(t) = e_lwl(GP(t), E_EA(s, o)))
#define E_LWR(t, s, o) (GP(t) = e_lwr(GP(t), E_EA(s, o)))
#define E_LDL(t, s, o) (GP(t) = e_ldl(GP(t), E_EA(s, o)))
#define E_LDR(t, s, o) (GP(t) = e_ldr(GP(t), E_EA(s, o)))
#define E_SWL(t, s, o) e_swl(GP(t), E_EA(s, o))
#define E_SWR(t, s, o) e_swr(GP(t), E_EA(s, o))
#define E_SDL(t, s, o) e_sdl(GP(t), E_EA(s, o))
#define E_SDR(t, s, o) e_sdr(GP(t), E_EA(s, o))

/* lq/sq ignore the low four address bits (define GT4S_LQ_UNMASKED to use the address as given) */
#ifdef GT4S_LQ_UNMASKED
#define E_QA(s, o) E_EA(s, o)
#else
#define E_QA(s, o) (E_EA(s, o) & ~15u)
#endif
#define E_LQ(t, s, o)  do { ee_q q_; __builtin_memcpy(&q_, E_PTR(E_QA(s, o)), 16); c->gpr[t] = q_; } while (0)
#define E_SQ(t, s, o)  do { ee_q q_ = c->gpr[t]; __builtin_memcpy(E_PTR(E_QA(s, o)), &q_, 16); } while (0)
#define E_LQ_IO(t, s, o) do { const uint32_t a_ = E_QA(s, o); if (e_ipu_page(a_)) { uint32_t w_[4]; for (int i_ = 0; i_ < 4; i_++) w_[i_] = gt4_ipu_rd(a_ + 4 * i_);                               __builtin_memcpy(&c->gpr[t], w_, 16); } else E_LQ(t, s, o); } while (0)
#define E_SQ_IO(t, s, o) do { const uint32_t a_ = E_QA(s, o); if (e_ipu_page(a_)) { ee_q q_ = c->gpr[t]; gt4_ipu_wr128(a_, &q_); } else E_SQ(t, s, o); } while (0)
#define E_LQC2(ft, s, o) do { vu_vec q_; __builtin_memcpy(&q_, E_PTR(E_QA(s, o)), 16); c->vf[ft] = q_; } while (0)
#define E_SQC2(ft, s, o) do { vu_vec q_ = c->vf[ft]; __builtin_memcpy(E_PTR(E_QA(s, o)), &q_, 16); } while (0)

/* ---------------------------------------------------------------------------------------------- MMI */

#define E_MMI_UNROLL _Pragma("clang loop unroll(full)")
#define Q_EACH(N, STMT) do { E_MMI_UNROLL for (int i = 0; i < (N); i++) { STMT; } } while (0)
#define Q_BIN(name, N, F, EXPR) \
    GT4S_INLINE ee_q name(ee_q a, ee_q b) { ee_q d; Q_EACH(N, d.F[i] = (EXPR)); return d; }
#define Q_SAT(name, N, F, T, LO, HI, OP) \
    GT4S_INLINE ee_q name(ee_q a, ee_q b) { ee_q d; Q_EACH(N, { int64_t x_ = (int64_t)a.F[i] OP (int64_t)b.F[i]; \
        d.F[i] = (T)(x_ < (LO) ? (LO) : x_ > (HI) ? (HI) : x_); }); return d; }

Q_BIN(q_paddw, 4, w, a.w[i] + b.w[i])
Q_BIN(q_psubw, 4, w, a.w[i] - b.w[i])
Q_BIN(q_pcgtw, 4, w, a.sw[i] > b.sw[i] ? ~0u : 0u)
Q_BIN(q_pmaxw, 4, sw, a.sw[i] > b.sw[i] ? a.sw[i] : b.sw[i])
Q_BIN(q_paddh, 8, h, (uint16_t)(a.h[i] + b.h[i]))
Q_BIN(q_psubh, 8, h, (uint16_t)(a.h[i] - b.h[i]))
Q_BIN(q_pcgth, 8, h, a.sh[i] > b.sh[i] ? 0xFFFF : 0)
Q_BIN(q_pmaxh, 8, sh, a.sh[i] > b.sh[i] ? a.sh[i] : b.sh[i])
Q_BIN(q_paddb, 16, b, (uint8_t)(a.b[i] + b.b[i]))
Q_BIN(q_psubb, 16, b, (uint8_t)(a.b[i] - b.b[i]))
Q_BIN(q_pcgtb, 16, b, a.sb[i] > b.sb[i] ? 0xFF : 0)
Q_SAT(q_paddsw, 4, sw, int32_t, -2147483648LL, 2147483647LL, +)
Q_SAT(q_psubsw, 4, sw, int32_t, -2147483648LL, 2147483647LL, -)
Q_SAT(q_paddsh, 8, sh, int16_t, -32768, 32767, +)
Q_SAT(q_psubsh, 8, sh, int16_t, -32768, 32767, -)
Q_SAT(q_paddsb, 16, sb, int8_t, -128, 127, +)
Q_SAT(q_psubsb, 16, sb, int8_t, -128, 127, -)
Q_SAT(q_padduw, 4, w, uint32_t, 0, 4294967295LL, +)
Q_SAT(q_psubuw, 4, w, uint32_t, 0, 4294967295LL, -)
Q_SAT(q_padduh, 8, h, uint16_t, 0, 65535, +)
Q_SAT(q_psubuh, 8, h, uint16_t, 0, 65535, -)
Q_SAT(q_paddub, 16, b, uint8_t, 0, 255, +)
Q_SAT(q_psubub, 16, b, uint8_t, 0, 255, -)
Q_BIN(q_pceqw, 4, w, a.w[i] == b.w[i] ? ~0u : 0u)
Q_BIN(q_pceqh, 8, h, a.h[i] == b.h[i] ? 0xFFFF : 0)
Q_BIN(q_pceqb, 16, b, a.b[i] == b.b[i] ? 0xFF : 0)
Q_BIN(q_pminw, 4, sw, a.sw[i] < b.sw[i] ? a.sw[i] : b.sw[i])
Q_BIN(q_pminh, 8, sh, a.sh[i] < b.sh[i] ? a.sh[i] : b.sh[i])
/* padsbh: halves 0-3 rs - rt, halves 4-7 rs + rt */
GT4S_INLINE ee_q q_padsbh(ee_q a, ee_q b)
{
    ee_q d;
    Q_EACH(4, d.h[i] = (uint16_t)(a.h[i] - b.h[i]));
    Q_EACH(4, d.h[4 + i] = (uint16_t)(a.h[4 + i] + b.h[4 + i]));
    return d;
}
/* abs with saturation (the one-operand forms read rt; the generator passes rt as b) */
GT4S_INLINE ee_q q_pabsw(ee_q a, ee_q b) { ee_q d; (void)a; Q_EACH(4, d.sw[i] = b.w[i] == 0x80000000u ? 0x7FFFFFFF : b.sw[i] < 0 ? -b.sw[i] : b.sw[i]); return d; }
GT4S_INLINE ee_q q_pabsh(ee_q a, ee_q b) { ee_q d; (void)a; Q_EACH(8, d.sh[i] = b.h[i] == 0x8000 ? 0x7FFF : b.sh[i] < 0 ? -b.sh[i] : b.sh[i]); return d; }
/* interleave / pack: rt supplies the even lanes, rs the odd ones */
GT4S_INLINE ee_q q_pextlw(ee_q a, ee_q b) { ee_q d; d.w[0] = b.w[0]; d.w[1] = a.w[0]; d.w[2] = b.w[1]; d.w[3] = a.w[1]; return d; }
GT4S_INLINE ee_q q_pextuw(ee_q a, ee_q b) { ee_q d; d.w[0] = b.w[2]; d.w[1] = a.w[2]; d.w[2] = b.w[3]; d.w[3] = a.w[3]; return d; }
GT4S_INLINE ee_q q_pextlh(ee_q a, ee_q b) { ee_q d; Q_EACH(4, { d.h[2 * i] = b.h[i]; d.h[2 * i + 1] = a.h[i]; }); return d; }
GT4S_INLINE ee_q q_pextuh(ee_q a, ee_q b) { ee_q d; Q_EACH(4, { d.h[2 * i] = b.h[4 + i]; d.h[2 * i + 1] = a.h[4 + i]; }); return d; }
GT4S_INLINE ee_q q_pextlb(ee_q a, ee_q b) { ee_q d; Q_EACH(8, { d.b[2 * i] = b.b[i]; d.b[2 * i + 1] = a.b[i]; }); return d; }
GT4S_INLINE ee_q q_pextub(ee_q a, ee_q b) { ee_q d; Q_EACH(8, { d.b[2 * i] = b.b[8 + i]; d.b[2 * i + 1] = a.b[8 + i]; }); return d; }
GT4S_INLINE ee_q q_ppacw(ee_q a, ee_q b) { ee_q d; d.w[0] = b.w[0]; d.w[1] = b.w[2]; d.w[2] = a.w[0]; d.w[3] = a.w[2]; return d; }
GT4S_INLINE ee_q q_ppach(ee_q a, ee_q b) { ee_q d; Q_EACH(4, { d.h[i] = b.h[2 * i]; d.h[4 + i] = a.h[2 * i]; }); return d; }
GT4S_INLINE ee_q q_ppacb(ee_q a, ee_q b) { ee_q d; Q_EACH(8, { d.b[i] = b.b[2 * i]; d.b[8 + i] = a.b[2 * i]; }); return d; }
GT4S_INLINE ee_q q_pext5(ee_q a, ee_q b)
{
    ee_q d; (void)a;
    Q_EACH(4, d.w[i] = ((b.w[i] & 0x001Fu) << 3) | ((b.w[i] & 0x03E0u) << 6) | ((b.w[i] & 0x7C00u) << 9) | ((b.w[i] & 0x8000u) << 16));
    return d;
}
GT4S_INLINE ee_q q_ppac5(ee_q a, ee_q b)
{
    ee_q d; (void)a;
    Q_EACH(4, d.w[i] = ((b.w[i] >> 3) & 0x1Fu) | ((b.w[i] >> 6) & 0x3E0u) | ((b.w[i] >> 9) & 0x7C00u) | ((b.w[i] >> 16) & 0x8000u));
    return d;
}
GT4S_INLINE ee_q q_pinth(ee_q a, ee_q b) { ee_q d; Q_EACH(4, { d.h[2 * i] = b.h[i]; d.h[2 * i + 1] = a.h[4 + i]; }); return d; }
GT4S_INLINE ee_q q_pinteh(ee_q a, ee_q b) { ee_q d; Q_EACH(4, { d.h[2 * i] = b.h[2 * i]; d.h[2 * i + 1] = a.h[2 * i]; }); return d; }
GT4S_INLINE ee_q q_pcpyld(ee_q a, ee_q b) { ee_q d; d.d[0] = b.d[0]; d.d[1] = a.d[0]; return d; }
GT4S_INLINE ee_q q_pcpyud(ee_q a, ee_q b) { ee_q d; d.d[0] = a.d[1]; d.d[1] = b.d[1]; return d; }
GT4S_INLINE ee_q q_pand(ee_q a, ee_q b) { ee_q d; d.d[0] = a.d[0] & b.d[0]; d.d[1] = a.d[1] & b.d[1]; return d; }
GT4S_INLINE ee_q q_por(ee_q a, ee_q b) { ee_q d; d.d[0] = a.d[0] | b.d[0]; d.d[1] = a.d[1] | b.d[1]; return d; }
GT4S_INLINE ee_q q_pxor(ee_q a, ee_q b) { ee_q d; d.d[0] = a.d[0] ^ b.d[0]; d.d[1] = a.d[1] ^ b.d[1]; return d; }
GT4S_INLINE ee_q q_pnor(ee_q a, ee_q b) { ee_q d; d.d[0] = ~(a.d[0] | b.d[0]); d.d[1] = ~(a.d[1] | b.d[1]); return d; }
/* rt-only permutes (rs ignored) */
GT4S_INLINE ee_q q_pexeh(ee_q a, ee_q b) { ee_q d = b; (void)a; d.h[0] = b.h[2]; d.h[2] = b.h[0]; d.h[4] = b.h[6]; d.h[6] = b.h[4]; return d; }
GT4S_INLINE ee_q q_pexch(ee_q a, ee_q b) { ee_q d = b; (void)a; d.h[1] = b.h[2]; d.h[2] = b.h[1]; d.h[5] = b.h[6]; d.h[6] = b.h[5]; return d; }
GT4S_INLINE ee_q q_prevh(ee_q a, ee_q b) { ee_q d; (void)a; Q_EACH(4, { d.h[i] = b.h[3 - i]; d.h[4 + i] = b.h[7 - i]; }); return d; }
GT4S_INLINE ee_q q_pexew(ee_q a, ee_q b) { ee_q d = b; (void)a; d.w[0] = b.w[2]; d.w[2] = b.w[0]; return d; }
GT4S_INLINE ee_q q_pexcw(ee_q a, ee_q b) { ee_q d = b; (void)a; d.w[1] = b.w[2]; d.w[2] = b.w[1]; return d; }
GT4S_INLINE ee_q q_prot3w(ee_q a, ee_q b) { ee_q d; (void)a; d.w[0] = b.w[1]; d.w[1] = b.w[2]; d.w[2] = b.w[0]; d.w[3] = b.w[3]; return d; }
GT4S_INLINE ee_q q_pcpyh(ee_q a, ee_q b) { ee_q d; (void)a; Q_EACH(4, { d.h[i] = b.h[0]; d.h[4 + i] = b.h[4]; }); return d; }
/* shifts by sa */
#define Q_SHIFT(name, N, F, OP, MASK) \
    GT4S_INLINE ee_q name(ee_q b, uint32_t sa) { ee_q d; Q_EACH(N, d.F[i] = b.F[i] OP (sa & (MASK))); return d; }
Q_SHIFT(q_psllh, 8, h, <<, 15)
Q_SHIFT(q_psrlh, 8, h, >>, 15)
Q_SHIFT(q_psrah, 8, sh, >>, 15)
Q_SHIFT(q_psllw, 4, w, <<, 31)
Q_SHIFT(q_psrlw, 4, w, >>, 31)
Q_SHIFT(q_psraw, 4, sw, >>, 31)
/* variable word shifts: the low word of each doubleword, result sign extended to 64 bits */
GT4S_INLINE ee_q q_psllvw(ee_q a, ee_q b) { ee_q d; d.sd[0] = (int32_t)(b.w[0] << (a.w[0] & 31)); d.sd[1] = (int32_t)(b.w[2] << (a.w[2] & 31)); return d; }
GT4S_INLINE ee_q q_psrlvw(ee_q a, ee_q b) { ee_q d; d.sd[0] = (int32_t)(b.w[0] >> (a.w[0] & 31)); d.sd[1] = (int32_t)(b.w[2] >> (a.w[2] & 31)); return d; }
GT4S_INLINE ee_q q_psravw(ee_q a, ee_q b) { ee_q d; d.sd[0] = b.sw[0] >> (a.w[0] & 31); d.sd[1] = b.sw[2] >> (a.w[2] & 31); return d; }

/* qfsrv: the 256-bit {rs, rt} shifted right by SA bits, low 128 bits */
GT4S_INLINE ee_q e_qfsrv(ee_q a, ee_q b, uint32_t sa)
{
    ee_q d;
    sa &= 127;
    if (sa == 0) return b;
    if (sa < 64) {
        d.d[0] = (b.d[0] >> sa) | (b.d[1] << (64 - sa));
        d.d[1] = (b.d[1] >> sa) | (a.d[0] << (64 - sa));
    } else if (sa == 64) {
        d.d[0] = b.d[1]; d.d[1] = a.d[0];
    } else {
        uint32_t s2 = sa - 64;
        d.d[0] = (b.d[1] >> s2) | (a.d[0] << (64 - s2));
        d.d[1] = (a.d[0] >> s2) | (a.d[1] << (64 - s2));
    }
    return d;
}

/* plzcw: for each of the two low words, the number of leading bits equal to the sign bit, minus one */
GT4S_INLINE uint32_t e_clsb(uint32_t v)
{
    uint32_t x = v ^ ((uint32_t)((int32_t)v >> 31));
    return x ? (uint32_t)__builtin_clz(x) - 1u : 31u;
}
#define E_PLZCW(d, s) do { uint32_t a0_ = e_clsb((uint32_t)c->gpr[s].w[0]), a1_ = e_clsb(c->gpr[s].w[1]); \
    c->gpr[d].w[0] = a0_; c->gpr[d].w[1] = a1_; } while (0)

#define E_Q3(d, s, t, fn)     (c->gpr[d] = fn(c->gpr[s], c->gpr[t]))
#define E_QSH(d, t, sa, fn)   (c->gpr[d] = fn(c->gpr[t], (sa)))
#define E_QFSRV(d, s, t)      (c->gpr[d] = e_qfsrv(c->gpr[s], c->gpr[t], c->sa))

/* HI/LO as the 128-bit pair used by the parallel multiplies: hi4[0..1] = hi, hi4[2..3] = hi1, same for lo */
GT4S_INLINE void e_hl_get(const EeCtx *c, uint32_t hi[4], uint32_t lo[4])
{
    hi[0] = (uint32_t)c->hi; hi[1] = (uint32_t)(c->hi >> 32); hi[2] = (uint32_t)c->hi1; hi[3] = (uint32_t)(c->hi1 >> 32);
    lo[0] = (uint32_t)c->lo; lo[1] = (uint32_t)(c->lo >> 32); lo[2] = (uint32_t)c->lo1; lo[3] = (uint32_t)(c->lo1 >> 32);
}
GT4S_INLINE void e_hl_put(EeCtx *c, const uint32_t hi[4], const uint32_t lo[4])
{
    c->hi = ((uint64_t)hi[1] << 32) | hi[0]; c->hi1 = ((uint64_t)hi[3] << 32) | hi[2];
    c->lo = ((uint64_t)lo[1] << 32) | lo[0]; c->lo1 = ((uint64_t)lo[3] << 32) | lo[2];
}

/* pmultw/pmaddw/pmsubw (signed) and pmultuw/pmadduw (unsigned): two 32x32->64 products on words 0 and 2;
   (hi, lo) hold the product (accumulated) with each 32-bit half sign extended, rd gets the 64-bit product */
GT4S_INLINE void e_pmulw(EeCtx *c, int d, int s, int t, int mode /* 0 mult, 1 madd, 2 msub */, int uns)
{
    for (int k = 0; k < 2; k++) {
        uint64_t *hi = k ? &c->hi1 : &c->hi, *lo = k ? &c->lo1 : &c->lo;
        uint64_t acc = ((uint64_t)(uint32_t)*hi << 32) | (uint32_t)*lo;
        uint64_t p = uns ? (uint64_t)c->gpr[s].w[2 * k] * c->gpr[t].w[2 * k]
                         : (uint64_t)((int64_t)c->gpr[s].sw[2 * k] * (int64_t)c->gpr[t].sw[2 * k]);
        uint64_t r = mode == 0 ? p : mode == 1 ? acc + p : acc - p;
        *lo = SX((uint32_t)r);
        *hi = SX((uint32_t)(r >> 32));
        if (d) c->gpr[d].d[k] = r;
    }
}
#define E_PMULTW(d, s, t)   e_pmulw(c, d, s, t, 0, 0)
#define E_PMADDW(d, s, t)   e_pmulw(c, d, s, t, 1, 0)
#define E_PMSUBW(d, s, t)   e_pmulw(c, d, s, t, 2, 0)
#define E_PMULTUW(d, s, t)  e_pmulw(c, d, s, t, 0, 1)
#define E_PMADDUW(d, s, t)  e_pmulw(c, d, s, t, 1, 1)
/* pdivw / pdivuw: words 0 and 2 */
GT4S_INLINE void e_pdivw(EeCtx *c, int s, int t, int uns)
{
    for (int k = 0; k < 2; k++) {
        uint64_t *hi = k ? &c->hi1 : &c->hi, *lo = k ? &c->lo1 : &c->lo;
        if (uns) e_divu(hi, lo, c->gpr[s].w[2 * k], c->gpr[t].w[2 * k]);
        else e_div(hi, lo, c->gpr[s].sw[2 * k], c->gpr[t].sw[2 * k]);
    }
}
#define E_PDIVW(s, t)   e_pdivw(c, s, t, 0)
#define E_PDIVUW(s, t)  e_pdivw(c, s, t, 1)
/* pmulth/pmaddh/pmsubh: eight 16x16 products; even lanes to LO, odd to HI, rd gets LO0, HI0, LO2, HI2 words */
GT4S_INLINE void e_pmulh(EeCtx *c, int d, int s, int t, int mode /* 0 mult, 1 madd, 2 msub */)
{
    uint32_t hi[4], lo[4];
    e_hl_get(c, hi, lo);
    for (int k = 0; k < 4; k++) {
        int32_t pl = (int32_t)c->gpr[s].sh[2 * k] * (int32_t)c->gpr[t].sh[2 * k];
        int32_t ph = (int32_t)c->gpr[s].sh[2 * k + 1] * (int32_t)c->gpr[t].sh[2 * k + 1];
        lo[k] = mode == 0 ? (uint32_t)pl : mode == 1 ? lo[k] + (uint32_t)pl : lo[k] - (uint32_t)pl;
        hi[k] = mode == 0 ? (uint32_t)ph : mode == 1 ? hi[k] + (uint32_t)ph : hi[k] - (uint32_t)ph;
    }
    e_hl_put(c, hi, lo);
    if (d) { c->gpr[d].w[0] = lo[0]; c->gpr[d].w[1] = hi[0]; c->gpr[d].w[2] = lo[2]; c->gpr[d].w[3] = hi[2]; }
}
#define E_PMULTH(d, s, t)   e_pmulh(c, d, s, t, 0)
#define E_PMADDH(d, s, t)   e_pmulh(c, d, s, t, 1)
#define E_PMSUBH(d, s, t)   e_pmulh(c, d, s, t, 2)
/* pmfhl.{lw,uw,slw,lh,sh} (fmt = sa field), pmthl.lw */
GT4S_INLINE int16_t e_sat16(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }
GT4S_INLINE void e_pmfhl(EeCtx *c, int d, int fmt)
{
    uint32_t hi[4], lo[4];
    ee_q r;
    e_hl_get(c, hi, lo);
    switch (fmt) {
    case 0: r.w[0] = lo[0]; r.w[1] = hi[0]; r.w[2] = lo[2]; r.w[3] = hi[2]; break;
    case 1: r.w[0] = lo[1]; r.w[1] = hi[1]; r.w[2] = lo[3]; r.w[3] = hi[3]; break;
    case 2:
        for (int k = 0; k < 2; k++) {
            int64_t v = (int64_t)(((uint64_t)hi[2 * k] << 32) | lo[2 * k]);
            r.sd[k] = v > 0x7FFFFFFFll ? 0x7FFFFFFFll : v < -0x80000000ll ? -0x80000000ll : (int64_t)(int32_t)lo[2 * k];
        }
        break;
    case 3: /* lh: the low halves of the eight words */
        r.h[0] = (uint16_t)lo[0]; r.h[1] = (uint16_t)lo[1]; r.h[2] = (uint16_t)hi[0]; r.h[3] = (uint16_t)hi[1];
        r.h[4] = (uint16_t)lo[2]; r.h[5] = (uint16_t)lo[3]; r.h[6] = (uint16_t)hi[2]; r.h[7] = (uint16_t)hi[3];
        break;
    default: /* 4: sh, saturating */
        r.sh[0] = e_sat16((int32_t)lo[0]); r.sh[1] = e_sat16((int32_t)lo[1]); r.sh[2] = e_sat16((int32_t)hi[0]); r.sh[3] = e_sat16((int32_t)hi[1]);
        r.sh[4] = e_sat16((int32_t)lo[2]); r.sh[5] = e_sat16((int32_t)lo[3]); r.sh[6] = e_sat16((int32_t)hi[2]); r.sh[7] = e_sat16((int32_t)hi[3]);
        break;
    }
    if (d) c->gpr[d] = r;
}
GT4S_INLINE void e_pmthl(EeCtx *c, int s)
{
    uint32_t hi[4], lo[4];
    e_hl_get(c, hi, lo);
    lo[0] = c->gpr[s].w[0]; hi[0] = c->gpr[s].w[1]; lo[2] = c->gpr[s].w[2]; hi[2] = c->gpr[s].w[3];
    e_hl_put(c, hi, lo);
}
#define E_PMFHL(d, fmt)  e_pmfhl(c, d, fmt)
#define E_PMTHL(s)       e_pmthl(c, s)
#define E_PMFHI(rd_)  do { c->gpr[rd_].d[0] = c->hi; c->gpr[rd_].d[1] = c->hi1; } while (0)
#define E_PMFLO(rd_)  do { c->gpr[rd_].d[0] = c->lo; c->gpr[rd_].d[1] = c->lo1; } while (0)
#define E_PMTHI(s)  do { c->hi = c->gpr[s].d[0]; c->hi1 = c->gpr[s].d[1]; } while (0)
#define E_PMTLO(s)  do { c->lo = c->gpr[s].d[0]; c->lo1 = c->gpr[s].d[1]; } while (0)

/* ---------------------------------------------------------------------------------------------- COP0 / misc */

#define E_MFC0(t, idx)   (GP(t) = SX(gt4s_mfc0(c, idx)))
#define E_MTC0(t, idx)   gt4s_mtc0(c, idx, G32(t))

/* ---------------------------------------------------------------------------------------------- VU0 macro mode */

/* VU0 data memory (4 KB at 0x11004000) for vlqi/vsqi/vilwr...: vi values are quadword indices */
#define VU0_MEM(idx)  ((uint32_t *)E_PTR(0x11004000u + (((uint32_t)(idx) & 0xFFu) << 4)))

#define VU_EACH(dest, STMT) do { \
    if ((dest) & 8) { enum { k = 0 }; STMT; } \
    if ((dest) & 4) { enum { k = 1 }; STMT; } \
    if ((dest) & 2) { enum { k = 2 }; STMT; } \
    if ((dest) & 1) { enum { k = 3 }; STMT; } } while (0)
/* write float lanes selected by dest into *D from EXPR (which uses the lane index `k`) */
/* All lanes are computed into a temporary first: the destination may be a source (vmulx vf1, vf2, vf1x;
   vopmsub vf1, vf2, vf1) and the expression reads the sources' lanes after the first lane is written. */
#define E_VU(dest, D, EXPR)   do { vu_vec vt__ = *(D); VU_EACH(dest, vt__.f[k] = (EXPR)); *(D) = vt__; } while (0)
/* write integer lanes (vftoi, vmfir) */
#define E_VUI(dest, D, EXPR)  do { vu_vec vt__ = *(D); VU_EACH(dest, vt__.s[k] = (EXPR)); *(D) = vt__; } while (0)

/* vmax/vmini order the bit patterns as sign-magnitude numbers (the VU has no NaN) */
GT4S_INLINE int32_t vu_key(float a) { int32_t i; __builtin_memcpy(&i, &a, 4); return i >= 0 ? i : -(i & 0x7FFFFFFF); }
GT4S_INLINE float vu_max(float a, float b) { return vu_key(a) > vu_key(b) ? a : b; }
GT4S_INLINE float vu_min(float a, float b) { return vu_key(a) < vu_key(b) ? a : b; }
GT4S_INLINE int32_t vu_cvtw(float a) { return a >= 2147483648.0f ? 0x7FFFFFFF : a <= -2147483648.0f ? (int32_t)0x80000000u : (int32_t)a; }
GT4S_INLINE float vu_f(int32_t i) { float f; __builtin_memcpy(&f, &i, 4); return f; }
/* vdiv/vsqrt/vrsqrt: x/0 gives the largest finite float with the right sign */
GT4S_INLINE float vu_div(float a, float b)
{
    uint32_t ab, bb;
    __builtin_memcpy(&ab, &a, 4); __builtin_memcpy(&bb, &b, 4);
    if (!(bb & 0x7F800000u)) { uint32_t r = ((ab ^ bb) & 0x80000000u) | 0x7F7FFFFFu; float f; __builtin_memcpy(&f, &r, 4); return f; }
    return a / b;
}
GT4S_INLINE float vu_sqrt(float a) { return __builtin_sqrtf(__builtin_fabsf(a)); }   /* fabs: sqrt(-0.0) is +0 */

#define E_VQSET(x)      (c->vq = (x))
#define E_QMFC2(t, fs)  (c->gpr[t] = *(ee_q *)&c->vf[fs])
#define E_QMTC2(t, fd)  (*(ee_q *)&c->vf[fd] = c->gpr[t])
#define E_VNOP()        ((void)0)
#define E_VMOVE(dest, ft, fs)  E_VU(dest, &c->vf[ft], c->vf[fs].f[k])
#define E_VMR32(dest, ft, fs)  do { vu_vec t_ = c->vf[fs]; E_VU(dest, &c->vf[ft], t_.f[(k + 1) & 3]); } while (0)

/* cfc2/ctc2: vi0..15 are 16 bit; the others are the control registers (status, MAC, clip, R, I, Q, CMSAR..) */
GT4S_INLINE uint32_t gt4s_cfc2(const EeCtx *c, uint32_t idx)
{
    uint32_t v;
    switch (idx) {
    case 20: return c->vr;
    case 21: __builtin_memcpy(&v, &c->vi_i, 4); return v;
    case 22: __builtin_memcpy(&v, &c->vq, 4); return v;
    default: return c->vi[idx & 31];
    }
}
GT4S_INLINE void gt4s_ctc2(EeCtx *c, uint32_t idx, uint32_t v)
{
    switch (idx) {
    case 0: return;
    case 18: c->vi[18] = v & 0xFFFFFFu; return;
    case 20: c->vr = v; return;
    case 21: __builtin_memcpy(&c->vi_i, &v, 4); return;
    case 22: __builtin_memcpy(&c->vq, &v, 4); return;
    default: c->vi[idx & 31] = idx < 16 ? (v & 0xFFFFu) : v; return;
    }
}
#define E_CFC2(t, idx)  (GP(t) = SX(gt4s_cfc2(c, idx)))
#define E_CTC2(t, idx)  gt4s_ctc2(c, idx, G32(t))

/* vclipw.xyz fs, ft.w: six judgement bits into the clip flag (vi18), older ones shifted up */
#define E_VCLIPW(fs, ft) do { float w_ = __builtin_fabsf(c->vf[ft].f[3]); \
    uint32_t b_ = (c->vf[fs].f[0] > w_) | ((c->vf[fs].f[0] < -w_) << 1) | ((c->vf[fs].f[1] > w_) << 2) | \
        ((c->vf[fs].f[1] < -w_) << 3) | ((c->vf[fs].f[2] > w_) << 4) | ((c->vf[fs].f[2] < -w_) << 5); \
    c->vi[18] = ((c->vi[18] << 6) | b_) & 0xFFFFFFu; } while (0)

/* vrnext/vrget/vrinit/vrxor: R is 23 bits of mantissa under the exponent of 1.0 */
#define E_VRNEXT(dest, ft) do { c->vr = ((((c->vr << 1) | (((c->vr >> 4) ^ (c->vr >> 22)) & 1)) & 0x7FFFFFu) | 0x3F800000u); \
    E_VU(dest, &c->vf[ft], vu_f((int32_t)c->vr)); } while (0)
#define E_VRGET(dest, ft)  E_VU(dest, &c->vf[ft], vu_f((int32_t)c->vr))
#define E_VRINIT(fs, fsf)  (c->vr = 0x3F800000u | (c->vf[fs].u[fsf] & 0x7FFFFFu))
#define E_VRXOR(fs, fsf)   (c->vr = 0x3F800000u | ((c->vr ^ c->vf[fs].u[fsf]) & 0x7FFFFFu))

/* integer unit */
#define E_VIADD(d, s, t)    (c->vi[d] = (c->vi[s] + c->vi[t]) & 0xFFFFu)
#define E_VISUB(d, s, t)    (c->vi[d] = (c->vi[s] - c->vi[t]) & 0xFFFFu)
#define E_VIADDI(t, s, imm) (c->vi[t] = (c->vi[s] + (uint32_t)(int32_t)(imm)) & 0xFFFFu)
#define E_VIAND(d, s, t)    (c->vi[d] = c->vi[s] & c->vi[t])
#define E_VIOR(d, s, t)     (c->vi[d] = c->vi[s] | c->vi[t])
#define E_VMTIR(t, fs, fsf) (c->vi[t] = c->vf[fs].u[fsf] & 0xFFFFu)
#define E_VMFIR(dest, ft, s) E_VUI(dest, &c->vf[ft], (int32_t)(int16_t)c->vi[s])
#define E_VILWR(dest, t, s, lane) (c->vi[t] = VU0_MEM(c->vi[s])[lane] & 0xFFFFu)
#define E_VISWR(dest, t, s, lane) (VU0_MEM(c->vi[s])[lane] = c->vi[t])
/* the pointer register vi0 is constant 0: an increment of it is dropped; a load into vf0 is dropped by the translator (dest 0) */
#define E_VLQI(dest, ft, s) do { const uint32_t *m_ = VU0_MEM(c->vi[s]); E_VUI(dest, &c->vf[ft], (int32_t)m_[k]); if (s) c->vi[s] = (c->vi[s] + 1) & 0xFFFFu; } while (0)
#define E_VLQD(dest, ft, s) do { if (s) c->vi[s] = (c->vi[s] - 1) & 0xFFFFu; { const uint32_t *m_ = VU0_MEM(c->vi[s]); E_VUI(dest, &c->vf[ft], (int32_t)m_[k]); } } while (0)
#define E_VSQI(dest, fs, t) do { uint32_t *m_ = VU0_MEM(c->vi[t]); VU_EACH(dest, m_[k] = c->vf[fs].u[k]); if (t) c->vi[t] = (c->vi[t] + 1) & 0xFFFFu; } while (0)
#define E_VSQD(dest, fs, t) do { if (t) c->vi[t] = (c->vi[t] - 1) & 0xFFFFu; { uint32_t *m_ = VU0_MEM(c->vi[t]); VU_EACH(dest, m_[k] = c->vf[fs].u[k]); } } while (0)

#ifdef __cplusplus
}
#endif
#endif /* GT4S_EE_CTX_H */
